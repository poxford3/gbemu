#include "apu/apu.hpp"
#include "mmu.hpp"

Apu::~Apu() {}


void Apu::reset() {
    audioCycles = 0;
    channel2.reset();
    channel1.reset();
}


void Apu::writeByte(Mmu &memory, Word address, Byte value) {
    if (address >= Mmu::NR10 && address <= Mmu::NR14) {
        channel1.writeByte(memory, address, value);
    } else if (address >= Mmu::NR21 && address <= Mmu::NR24) {
        channel2.writeByte(memory, address, value);
    } else if ((address >= Mmu::NR30 && address <= Mmu::NR34) ||
        (address >= 0xFF30 && address <= 0xFF3F))
    {
        // check if in registers or wave ram
        // if (address <= 0xFF3F && address >= 0xFF30) printf("wave ram %04x %002x\n", address, value);
        channel3.writeByte(memory, address, value);
    } else if (address >= Mmu::NR41 && address <= Mmu::NR44) {
        channel4.writeByte(memory, address, value);
    }
}


void Apu::tickLength(Mmu &memory) {
    channel1.tickLength(memory);
    channel2.tickLength(memory);
    channel3.tickLength(memory);
    channel4.tickLength(memory);
}


void Apu::tickEnvelopeVolume() {
    channel1.tickEnvelopeVolume();
    channel2.tickEnvelopeVolume();
    channel4.tickEnvelopeVolume();
}


void Apu::tickSweep(Mmu &memory) {
    channel1.tickSweep(memory);
}


void Apu::tickTrameSequencer(Mmu &memory) {
    Byte div = memory.getIoRegister(Mmu::DIV);
    bool divCounter = isCgb2xSpeed ? getBit(div, 5) : getBit(div, 4);

    if (prevDivCounter && !divCounter) { // falling edge 1->0
        if (frameSeqCounter % 2 == 0) tickLength(memory);
        if (frameSeqCounter % 4 == 2) tickSweep(memory);
        if (frameSeqCounter == 7)     tickEnvelopeVolume();
        frameSeqCounter++;
        frameSeqCounter &= 0x7;
    }
    prevDivCounter = divCounter;
}


void Apu::updateSound(Mmu &memory, uint &cycles) {
    Byte NR52 = memory.getIoRegister(Mmu::NR52); // Audio Master Control
    Byte NR51 = memory.getIoRegister(Mmu::NR51); // Sound Panning
    Byte NR50 = memory.getIoRegister(Mmu::NR50); // Master Volume and VIN panning

    bool audioOn = getBit(NR52, AudioOn);

    if (audioOn) {
        for (uint i = 0; i < cycles; i++) {
            tickTrameSequencer(memory);
            channel1.tick();
            channel2.tick();
            channel3.tick();
            channel4.tick();          // one M-cycle per call

            sampleTimer += 1.0;
            if (sampleTimer >= CYCLES_PER_SAMPLE) {
                sampleTimer -= CYCLES_PER_SAMPLE;
                mixer();
            }
        }
    }
}

void Apu::mixer() {
    // float combo = (
    //     toFloat(channel1.amplitude) +
    //     toFloat(channel2.amplitude) +
    //     toFloat(channel3.amplitude) +
    //     toFloat(channel4.amplitude)
    // ) / 4.f;
    float combo = toFloat(channel1.amplitude);
    // float combo = toFloat(channel2.amplitude);
    // float combo = toFloat(channel3.amplitude);
    // float combo = toFloat(channel4.amplitude);
    audioQueue.push_back(combo);
}


std::vector<float> Apu::takeSamples() {
    std::vector<float> out;
    out.swap(audioQueue);
    return out;
}