#include "apu/apu.hpp"
#include "apu/channel.hpp"
#include "mmu.hpp"
#include "utils/types.hpp"
#include "utils/bit.hpp"
#include "thread"

Channel::Channel() : dutyBit{0} {}; // set dutyBit to 0 on instantiation


// Channel 1
#pragma region
/*
float Channel1::newSweepFrequency(Byte &sweepShift) {
    float newFrequency = shadowFrequency / (1 << sweepShift); // new freq = shadowFrequency / (2^sweepShift)
    if (isSweepDecreasing) {
        newFrequency -= shadowFrequency;
    } else {
        newFrequency += shadowFrequency;
    }

    if (newFrequency > 2047) {
        channelEnabled = false;
    }

    return newFrequency;
}


float Channel1::sweep() {
    Byte sweepShift = NR10 & 0x7; // bottom 3 bits
    if (sweepTimer > 0) sweepTimer -= 1;

    if (sweepTimer == 0) {
        if (sweepPeriod > 0) {
            sweepTimer = sweepPeriod;
        } else {
            sweepTimer = 0;
        }

        if (sweepEnabled && sweepPeriod > 0) {
            float newFrequency = newSweepFrequency(sweepShift);

            if (newFrequency <= 2047 && sweepShift > 0) {
                frequency = newFrequency;
                shadowFrequency = newFrequency;

                // for overflow check
                newSweepFrequency(sweepShift);
            }
        }
    }
}

*/


#pragma endregion


// Channel 2
#pragma region

Channel2::Channel2() : Channel() {}


void Channel2::reset() {

}


void Channel2::writeByte(Mmu &memory, Word address, Byte value) {
    Byte _NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    bool masterAudioEnable = getBit(_NR52, 7); // 7th bit is master audio enable
    bool channelOn = getBit(_NR52, Apu::Ch2On);

    switch (address) {
        case (Mmu::NR21): {
            if (masterAudioEnable) NRx1 = value;
            lengthTimer = 64 - (value & 0x3F); // bottom 6 bits
            selectedDutyCycle = (value >> 6) & 0x3; // top 2 bits
            break;
        } 
        case (Mmu::NR22): {
            bool oldIsEnvelopeIncreasing = getBit(NRx1, 3);
            Byte oldStepPeriodPace = NRx1 & 0x7;

            bool isEnvelopeIncreasing = getBit(value, 3);
            stepPeriodPace = value & 0x7; // bottom 3 bits

            if (channelOn) {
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
        case (Mmu::NR23): NRx3 = value; break;
        case (Mmu::NR24): {
            if (getBit(value, 7)) trigger(memory);

        }
    }
}


void Channel2::tick(Mmu &memory) {

    channelEnabled = getBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch2On);

    NRx1 = memory.getIoRegister(Mmu::NR21);
    NRx2 = memory.getIoRegister(Mmu::NR22);
    NRx3 = memory.getIoRegister(Mmu::NR23);
    NRx4 = memory.getIoRegister(Mmu::NR24);

    // lengthTimer = 64 - (NRx1 & 0x3F); // bottom 6 bits (256 - x in the case of channel 3, all others are 64 - x)
    if (!DACenabled || lengthTimer == 0) {
        // channel disabled until next trigger event in the case of an empty length timer
        setEnabled(false, memory);
    }

    // initialize values from registers
    initialVolume = (NRx2 >> 4) & 0xF; // bits 7-4
    isEnvelopeIncreasing = getBit(NRx2, 3);
    

    setPeriod();


    if (channelEnabled) {
        periodTimer--;
        if (periodTimer <= 0) {
            periodTimer = (PERIOD_BOUNDS - period) * 4;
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
        lengthTimer = 64;
    }

    // each M cycle (cycle provided to components from CPU): period timer decremented by 4
    periodTimer = (PERIOD_BOUNDS - period) * 4;
    envelopePeriodTimer = stepPeriodPace;
    envelopeCurrentVolume = initialVolume;
    dutyBit = 0;
    envelopeUpdating = false;
}


void Channel2::tickEnvelopeVolume(Mmu &memory) {
    // printf("ch2 tick env vol\n");
    if (!channelEnabled) return;

    if (period != 0) {
        if (periodTimer > 0) {
            periodTimer--;
        }

        if (periodTimer == 0) {
            periodTimer = period;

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
    if (lengthTimer <= 0) return;
    lengthTimer--;
    if (lengthTimer <= 0) setEnabled(false, memory);
}


void Channel2::setEnabled(bool enabled, Mmu &memory) {
    if (enabled) {
        channelEnabled = enabled;
        // setIoRegister of NR52, setting the ChannelOn bit
        memory.setIoRegister(Mmu::NR52, setBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch2On));
    } else {
        channelEnabled = enabled;
        memory.setIoRegister(Mmu::NR52, resetBit(memory.getIoRegister(Mmu::NR52), Apu::NR52::Ch2On));
    }
}


void Channel2::setDacEnabled() {
    DACenabled = (NRx2 & 0xF8) != 0; // if any of the bits 3-7 are on, dac enabled
}


void Channel2::setPeriod() {
    // takes top 3 bits from NRx4 and makes an 11 bit period with NRx3
    period = ((NRx4 & 0x7) << 8) | NRx3;
}


void Channel2::debug(Mmu &memory) {
    printf("Channel2 - Regs: %02X %02X %02X %02X\n", NRx1, NRx2, NRx3, NRx4);
    // printf("Channel2 - Length Timer: %d\n", memory.ch2LengthTimer);
    printf("Channel2 - Duty and Duty Bit: %02x, %d\n", dutyTable[selectedDutyCycle], dutyBit);
    printf("Channel2 - Amplitude: %i\n", amplitude);
    printf("Channel2 - Period: %d\n", period);
    // printf("Channel2 - envelopePeriodTimer: %d\n", envelopePeriodTimer);
    // printf("Channel2 - Envelope Current Volume: %d\n", memory.ch2EnvelopeCurrentVolume);
    printf("\n");
}

#pragma endregion

