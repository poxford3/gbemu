#include "apu/apu.hpp"
#include "apu/channel.hpp"
#include "mmu.hpp"
#include "utils/types.hpp"
#include "utils/bit.hpp"
#include "thread"


#pragma region Channel1

Channel1::Channel1() : Channel(), sweepTimer{0}, dutyBit{0} {}


void Channel1::reset() {}


void Channel1::writeByte(Mmu &memory, Word address, Byte value) {
    Byte _NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    bool masterAudioEnable = getBit(_NR52, 7); // 7th bit is master audio enable

    switch (address) {
        case (Mmu::NR10): {
            sweepPeriod = (value >> 4) & 0x7; // bits 6-4
            sweepDecreasing = getBit(value, 3); // bit 3
            sweepShift = value & 0x7; // bits 2-0
            NR10 = value;
            break;
        }
        case (Mmu::NR11): {
            if (masterAudioEnable) NRx1 = value;
            lengthTimer = MAX_LENGTH_TIMER - (value & 0x3F); // bottom 6 bits
            selectedDutyCycle = (value >> 6) & 0x3; // top 2 bits
            break;
        } 
        case (Mmu::NR12): {
            bool oldIsEnvelopeIncreasing = isEnvelopeIncreasing;
            Byte oldStepPeriodPace = stepPeriodPace;

            // initialize values from registers
            initialVolume = (value >> 4) & 0xF; // bits 7-4
            isEnvelopeIncreasing = getBit(value, 3);
            stepPeriodPace = value & 0x7; // bottom 3 bits
            DACenabled = (value & 0xF8) != 0;

            if (!DACenabled || lengthTimer == 0) setEnabled(false, memory);

            if (channelEnabled) {
                // https://gbdev.gg8.se/wiki/articles/Gameboy_sound_hardware#:~:text=through%20most%20songs.-,%22Zombie%22%20mode,-%3A%20the%20volume%20can
                if (oldStepPeriodPace == 0 && envelopeUpdating) { // add in was channel updating from zombie mode docs
                    envelopeCurrentVolume++;
                } else {
                    envelopeCurrentVolume += 2;
                }
                if (oldIsEnvelopeIncreasing != isEnvelopeIncreasing)
                    envelopeCurrentVolume = 16 - envelopeCurrentVolume;
                envelopeCurrentVolume &= 0xF;
            }

            NRx2 = value;
            break;
        }
        case (Mmu::NR13): {
            // leave top 3 bits (7 = 111) and add in bottom 8
            period = (period & 0x700) | value;
            NRx3 = value;
            break;
        }
        case (Mmu::NR14): {
            lengthEnable = getBit(value, 6);
            // set top 3 bits of period using bottom 3 of NRx4
            period = (period & 0xFF) | ((value & 0x7) << 8);

            if (getBit(value, 7)) trigger(memory);

            NRx4 = value;
            break;
        }
        default: {
            printf("address out of range 0x%04x with a value of 0x%02x\n", address, value);
            break;
        }
    }
}


void Channel1::tick() {
    if (channelEnabled) {
        periodTimer--;
        if (periodTimer <= 0) {
            // runs every M cycle
            periodTimer = (PERIOD_BOUNDS - period);
            // dutyBit = (dutyBit + 1) % 8;
            ++dutyBit %= 8; // add 1 then mod 8
        }

        // to avoid clipping, set amp to 0 if period too high
        if (period >= 2046) {
            amplitude = 0;
        } else {
            amplitude = getBit(dutyTable[selectedDutyCycle], dutyBit);
            amplitude *= envelopeCurrentVolume;
        }
    } else if (DACenabled) {
        amplitude = 0xF;
    } else {
        amplitude = 0x0;
    }
}


void Channel1::trigger(Mmu &memory) {
    if (DACenabled) setEnabled(true, memory);

    if (lengthTimer == 0) {
        lengthTimer = MAX_LENGTH_TIMER;
    }

    shadowFrequency = period;
    sweepTimer = sweepPeriod == 0 ? 8 : sweepPeriod;
    sweepEnabled = (sweepPeriod != 0 || sweepShift != 0);


    // each M cycle (cycle provided to components from CPU): period timer decremented by 4
    periodTimer = (PERIOD_BOUNDS - period) * 4;
    envelopePeriodTimer = stepPeriodPace;
    envelopeCurrentVolume = initialVolume;
    dutyBit = 0;
    envelopeUpdating = true;
}


void Channel1::tickEnvelopeVolume() {
    if (!channelEnabled || stepPeriodPace) return;

    if (period != 0) {
        if (periodTimer > 0) {
            periodTimer--;
        }

        if (periodTimer == 0) {
            periodTimer = stepPeriodPace;

            if (((envelopeCurrentVolume < 0xF) && isEnvelopeIncreasing) || 
                (envelopeCurrentVolume > 0x0) && !isEnvelopeIncreasing) {
                    envelopeCurrentVolume += (isEnvelopeIncreasing ? 1 : -1);
            } else {
                envelopeUpdating = false;
            }
        }
    }
}


void Channel1::tickLength(Mmu &memory) {
    if (lengthTimer <= 0 || !lengthEnable) return;
    lengthTimer--;
    if (lengthTimer <= 0) setEnabled(false, memory);
}


void Channel1::tickSweep(Mmu &memory) {
    if (sweepTimer > 0) {
        sweepTimer -= 1;
    }

    Word newFrequency;

    if (sweepTimer == 0) {
        if (sweepPeriod > 0) {
            sweepTimer = sweepPeriod;
        } else {
            sweepTimer = 8;
        }

        if (sweepEnabled && sweepPeriod > 0) {
            newFrequency = calculateSweepFreq(memory);

            if (newFrequency < PERIOD_BOUNDS && sweepShift > 0) {
                period = newFrequency;
                shadowFrequency = newFrequency;

                calculateSweepFreq(memory);
            }
        }
    }
}


Word Channel1::calculateSweepFreq(Mmu &memory) {
    Word newFrequency = shadowFrequency >> sweepShift;

    if (sweepDecreasing) {
        newFrequency = shadowFrequency - newFrequency;
    } else {
        newFrequency += shadowFrequency;
    }

    if (newFrequency >= PERIOD_BOUNDS) setEnabled(false, memory);

    return newFrequency;
}


void Channel1::setEnabled(bool enabled, Mmu &memory) {
    channelEnabled = enabled;
    if (enabled) {
        // setIoRegister of NR52, setting the ChannelOn bit
        memory.setIoRegister(Mmu::NR52, setBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch1On));
    } else {
        memory.setIoRegister(Mmu::NR52, resetBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch1On));
    }
}


void Channel1::debug() {
    printf("Channel1 - Regs: %02X %02X %02X %02X\n", NRx1, NRx2, NRx3, NRx4);
    printf("Channel1 - Duty and Duty Bit: %02x, %d\n", dutyTable[selectedDutyCycle], dutyBit);
    printf("Channel1 - Amplitude: %i\n", amplitude);
    printf("Channel1 - Period: %d\n", period);
    printf("\n");
}


#pragma endregion


#pragma region Channel2

Channel2::Channel2() : Channel(), dutyBit{0} {}


void Channel2::reset() {

}


void Channel2::writeByte(Mmu &memory, Word address, Byte value) {
    Byte _NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    bool masterAudioEnable = getBit(_NR52, 7); // 7th bit is master audio enable
    bool channelOn = getBit(_NR52, Apu::Ch2On);

    switch (address) {
        case (Mmu::NR21): {
            if (masterAudioEnable) NRx1 = value;
            lengthTimer = MAX_LENGTH_TIMER - (value & 0x3F); // bottom 6 bits
            selectedDutyCycle = (value >> 6) & 0x3; // top 2 bits
            break;
        } 
        case (Mmu::NR22): {
            bool oldIsEnvelopeIncreasing = isEnvelopeIncreasing;
            Byte oldStepPeriodPace = stepPeriodPace;

            // initialize values from registers
            initialVolume = (value >> 4) & 0xF; // bits 7-4
            isEnvelopeIncreasing = getBit(value, 3);
            stepPeriodPace = value & 0x7; // bottom 3 bits
            DACenabled = (value & 0xF8) != 0;

            if (!DACenabled || lengthTimer == 0) setEnabled(false, memory);

            if (channelEnabled) {
                // https://gbdev.gg8.se/wiki/articles/Gameboy_sound_hardware#:~:text=through%20most%20songs.-,%22Zombie%22%20mode,-%3A%20the%20volume%20can
                if (oldStepPeriodPace == 0 && envelopeUpdating) { // add in was channel updating from zombie mode docs
                    envelopeCurrentVolume++;
                } else {
                    envelopeCurrentVolume += 2;
                }
                if (oldIsEnvelopeIncreasing != isEnvelopeIncreasing)
                    envelopeCurrentVolume = 16 - envelopeCurrentVolume;
                envelopeCurrentVolume &= 0xF;
            }

            NRx2 = value;
            break;
        }
        case (Mmu::NR23): {
            // leave top 3 bits (7 = 111) and add in bottom 8
            period = (period & 0x700) | value;
            NRx3 = value;
            break;
        }
        case (Mmu::NR24): {
            lengthEnable = getBit(value, 6);
            // set top 3 bits of period using bottom 3 of NRx4
            period = (period & 0xFF) | ((value & 0x7) << 8);

            if (getBit(value, 7)) trigger(memory);

            NRx4 = value;
            break;
        }
        default: {
            printf("address out of range 0x%04x with a value of 0x%02x\n", address, value);
            break;
        }
    }
}


void Channel2::tick() {
    if (channelEnabled) {
        periodTimer--;
        if (periodTimer <= 0) {
            // runs every M cycle
            periodTimer = (PERIOD_BOUNDS - period);
            // dutyBit = (dutyBit + 1) % 8;
            ++dutyBit %= 8; // add 1 then mod 8
        }

        // to avoid clipping, set amp to 0 if period too high
        if (period >= 2046) {
            amplitude = 0;
        } else {
            amplitude = getBit(dutyTable[selectedDutyCycle], dutyBit);
            amplitude *= envelopeCurrentVolume;
        }
    } else if (DACenabled) {
        amplitude = 0xF;
    } else {
        amplitude = 0x0;
    }

    // debug(memory);
    // std::thread dbg(&Channel2::debug, this, std::ref(memory));
    // dbg.detach();
    // if (dbg.joinable()) {
    //     dbg.join();
    // }
}


void Channel2::trigger(Mmu &memory) {
    // printf("ch2 trigger\n");
    if (DACenabled) setEnabled(true, memory);

    if (lengthTimer == 0) {
        lengthTimer = MAX_LENGTH_TIMER;
    }

    // each M cycle (cycle provided to components from CPU): period timer decremented by 4
    periodTimer = (PERIOD_BOUNDS - period) * 4;
    envelopePeriodTimer = stepPeriodPace;
    envelopeCurrentVolume = initialVolume;
    dutyBit = 0;
    envelopeUpdating = true;
}


void Channel2::tickEnvelopeVolume() {
    // printf("ch2 tick env vol\n");
    if (!channelEnabled || stepPeriodPace) return;

    if (period != 0) {
        if (periodTimer > 0) {
            periodTimer--;
        }

        if (periodTimer == 0) {
            periodTimer = stepPeriodPace;

            if (((envelopeCurrentVolume < 0xF) && isEnvelopeIncreasing) || 
                (envelopeCurrentVolume > 0x0) && !isEnvelopeIncreasing) {
                    envelopeCurrentVolume += (isEnvelopeIncreasing ? 1 : -1);
            } else {
                envelopeUpdating = false;
            }
        }
    }
}


void Channel2::tickLength(Mmu &memory) {
    if (lengthTimer <= 0 || !lengthEnable) return;
    lengthTimer--;
    if (lengthTimer <= 0) setEnabled(false, memory);
}


void Channel2::setEnabled(bool enabled, Mmu &memory) {
    channelEnabled = enabled;
    // setIoRegister of NR52, setting the ChannelOn bit
    if (enabled) {
        memory.setIoRegister(Mmu::NR52, setBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch2On));
    } else {
        memory.setIoRegister(Mmu::NR52, resetBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch2On));
    }
}


void Channel2::debug() {
    printf("Channel2 - Regs: %02X %02X %02X %02X\n", NRx1, NRx2, NRx3, NRx4);
    printf("Channel2 - Duty and Duty Bit: %02x, %d\n", dutyTable[selectedDutyCycle], dutyBit);
    printf("Channel2 - Amplitude: %i\n", amplitude);
    printf("Channel2 - Period: %d\n", period);
    printf("\n");
}

#pragma endregion


#pragma region Channel3

Channel3::Channel3() : Channel(), waveIdx{0}, lowNibble{true} {
    std::fill(waveRam.begin(), waveRam.end(), 0);
}


void Channel3::reset() {}


void Channel3::tick() {
    if (channelEnabled) {

        periodTimer--;
        if (periodTimer == 0) {
            periodTimer = (PERIOD_BOUNDS - period) * 4;
        }
        // 2 notes are contained within each byte of wave ram
        // scale the output by the output level
        // printf("waveRam[idx]: 0x%02x\n", waveRam[waveIdx]);
        amplitude = ((waveRam[waveIdx] >> (lowNibble ? 0 : 4)) & 0xF) * outputLevel;

        if (!lowNibble) waveIdx++; // every other beat increment the notes
        waveIdx &= 0xF; // max of 16
        lowNibble = !lowNibble;
    }
}


void Channel3::tickLength(Mmu &memory) {
    if (lengthTimer <= 0 || !lengthEnable) return;
    lengthTimer--;
    if (lengthTimer <= 0) setEnabled(false, memory);
}


void Channel3::setEnabled(bool enabled, Mmu &memory) {
    channelEnabled = enabled;
    // setIoRegister of NR52, setting the ChannelOn bit
    if (enabled) {
        memory.setIoRegister(Mmu::NR52, setBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch3On));
    } else {
        memory.setIoRegister(Mmu::NR52, resetBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch3On));
    }
}


void Channel3::trigger(Mmu &memory) {
    setEnabled(true, memory);

    if (lengthTimer == 0) lengthTimer = MAX_LENGTH_TIMER;
    // set period by NR33 with NRx4 as top 3 bits
    // period = (NRx3) | ((NRx4 & 0x7) << 8);
    periodTimer = (PERIOD_BOUNDS - period) * 4;

    // amplitude *= outputLevel;
}


void Channel3::writeByte(Mmu &memory, Word address, Byte value) {
    // printf("ch3 write 0x%04x 0x%02x\n", address, value);
    // printf("waveram 0 1 2\n%02x %02x %02x\n", waveRam[0],waveRam[1],waveRam[2]);
    Byte _NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    bool masterAudioEnable = getBit(_NR52, 7); // 7th bit is master audio enable

    switch (address) {
        // wave ram 0xFF30 - 0xFF3F
        case 0xFF30 ... 0xFF3F: { waveRam[0xFF3F - address] = value; break; }
        case (Mmu::NR30): {
            DACenabled = getBit(value, 7);
            NR30 = value;
            break;
        }
        case (Mmu::NR31): {
            if (masterAudioEnable) NRx1 = value;
            lengthTimer = MAX_LENGTH_TIMER - value; // bottom 6 bits
            break;
        }
        case (Mmu::NR32): {
            NRx2 = value;
            Byte outputLevelBits = (value >> 5) & 0x3; // bits 6-5
            // printf("olb %02x\n", outputLevelBits);
            switch (outputLevelBits) {
                case (0x0): { outputLevel = 0; break; }
                case (0x1): { outputLevel = 1; break; }
                case (0x2): { outputLevel = .5; break; }
                case (0x3): { outputLevel = .25; break; }
            }
            break;
        }
        case (Mmu::NR33): {
            // leave top 3 bits (7 = 111) and add in bottom 8
            period = (period & 0x700) | value;
            NRx3 = value;
            break;
        }
        case (Mmu::NR34): {
            lengthEnable = getBit(value, 6);
            // set top 3 bits of period using bottom 3 of NRx4
            period = (period & 0xFF) | ((value & 0x7) << 8);

            if (getBit(value, 7)) trigger(memory);

            NRx4 = value;
            break;
        }
        default: {
            printf("address out of range 0x%04x with a value of 0x%02x\n", address, value);
            break;
        }
    }
}

#pragma endregion


#pragma region Channel4

Channel4::Channel4(): LFSR{0} {}


void Channel4::tick() {

    // channelEnabled = getBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch4On);

    if (channelEnabled) {
        periodTimer--;
        if (periodTimer == 0) {
            periodTimer = (divisor > 0 ? (divisor  << 4) : 8) << divisorShift;

            bool xorResult = (LFSR & 0x1) ^ ((LFSR & 0x2) >> 1); // xor bits 0 and 1
            LFSR = (LFSR >> 1) | (xorResult << 14);

            // if width mode, set bit 6 to xorResult
            if (widthMode) xorResult ? setBit(LFSR, 6) : resetBit(LFSR, 6);
        }

        // amplitude is inverse of bit 1 LFSR * envCurrVol
        amplitude = (!getBit(LFSR,1) * envelopeCurrentVolume);
    }
}


void Channel4::reset() {}


void Channel4::tickLength(Mmu &memory) {
    if (lengthTimer <= 0 || !lengthEnable) return;
    lengthTimer--;
    if (lengthTimer <= 0) setEnabled(false, memory);
}


void Channel4::tickEnvelopeVolume() {
    if (!channelEnabled || stepPeriodPace) return;

    if (period != 0) {
        if (periodTimer > 0) {
            periodTimer--;
        }

        if (periodTimer == 0) {
            periodTimer = stepPeriodPace;

            if (((envelopeCurrentVolume < 0xF) && isEnvelopeIncreasing) || 
                (envelopeCurrentVolume > 0x0) && !isEnvelopeIncreasing) {
                    envelopeCurrentVolume += (isEnvelopeIncreasing ? 1 : -1);
            } else {
                envelopeUpdating = false;
            }
        }
    }
    // printf("env cur vol %i\n", envelopeCurrentVolume);
}


void Channel4::setEnabled(bool enabled, Mmu &memory) {
    channelEnabled = enabled;
    // setIoRegister of NR52, setting the ChannelOn bit
    if (enabled) {
        memory.setIoRegister(Mmu::NR52, setBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch4On));
    } else {
        memory.setIoRegister(Mmu::NR52, resetBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch4On));
    }
}


void Channel4::trigger(Mmu &memory) {
    setEnabled(true, memory);
    if (lengthTimer == 0) lengthTimer = MAX_LENGTH_TIMER;
    envelopePeriodTimer = 0;
    envelopeCurrentVolume = initialVolume;
    LFSR = 0;
}


void Channel4::writeByte(Mmu &memory, Word address, Byte value) {
    Byte _NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    bool masterAudioEnable = getBit(_NR52, 7); // 7th bit is master audio enable

    switch (address) {
        case (Mmu::NR41): {
            if (masterAudioEnable) NRx2 = value;
            // higher the provided length timer, shorter time before channel is disabled
            lengthTimer = MAX_LENGTH_TIMER - value; // bottom 6 bits
            break;
        }
        case (Mmu::NR42): {
            bool oldIsEnvelopeIncreasing = isEnvelopeIncreasing;
            Byte oldStepPeriodPace = stepPeriodPace;

            // initialize values from registers
            initialVolume = (value >> 4) & 0xF; // bits 7-4
            isEnvelopeIncreasing = getBit(value, 3);
            stepPeriodPace = value & 0x7; // bottom 3 bits
            DACenabled = (value & 0xF8) != 0;

            if (!DACenabled || lengthTimer == 0) setEnabled(false, memory);

            if (channelEnabled) {
                // https://gbdev.gg8.se/wiki/articles/Gameboy_sound_hardware#:~:text=through%20most%20songs.-,%22Zombie%22%20mode,-%3A%20the%20volume%20can
                if (oldStepPeriodPace == 0 && envelopeUpdating) { // add in was channel updating from zombie mode docs
                    envelopeCurrentVolume++;
                } else {
                    envelopeCurrentVolume += 2;
                }
                if (oldIsEnvelopeIncreasing != isEnvelopeIncreasing)
                    envelopeCurrentVolume = 16 - envelopeCurrentVolume;
                envelopeCurrentVolume &= 0xF;
            }
            printf("write nr42 %02x\n", value);

            NRx2 = value;
            break;
        }
        case (Mmu::NR43): {
            NRx3 = value;
            divisorShift = (value >> 4) & 0xF; // top 4 bits
            widthMode = getBit(value, 3);
            divisor = value & 0x7; // bottom 3 bits
            period = divisor << divisorShift;

            break;
        }
        case (Mmu::NR44): {
            lengthEnable = getBit(value, 6);
            if (getBit(value, 7)) trigger(memory);

            NRx4 = value;
            break;
        }
        default: {
            printf("address out of range 0x%04x with a value of 0x%02x\n", address, value);
            break;
        }
    }
}

#pragma endregion
