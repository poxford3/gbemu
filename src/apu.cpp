#include "apu/apu.hpp"
#include "mmu.hpp"

Apu::~Apu() {}


void Apu::reset() {
    audioCycles = 0;
    channel2.reset();
}


void Apu::writeByte(Mmu &memory, Word address, Byte value) {
    // if (address >= Mmu::NR10 && address <= Mmu::NR14) {
    //     channel1.writeByte(address, value);
    // }
    if (address >= Mmu::NR21 && address <= Mmu::NR24) {
        channel2.writeByte(memory, address, value);
    }
}


void Apu::tickLength(Mmu &memory) {
    // channel1.tickLength(memory);
    channel2.tickLength(memory);
    // channel3.tickLength(memory);
    // channel4.tickLength(memory);
}


void Apu::tickEnvelopeVolume(Mmu &memory) {
    // channel1.tickLength(memory);
    channel2.tickEnvelopeVolume(memory);
    // channel3.tickLength(memory);
    // channel4.tickLength(memory);
}


void Apu::tickSweep(Mmu &memory) {
    // channel1.tickSweep();
}


void Apu::tickTrameSequencer(Mmu &memory) {
    Byte div = memory.getIoRegister(Mmu::DIV);
    bool divCounter = isCgb2xSpeed ? getBit(div, 6) : getBit(div, 5);

    if (prevDivCounter && !divCounter) { // falling edge 1->0
        if (frameSeqCounter % 2 == 0) tickLength(memory);
        // if (frameSeqCounter % 4 == 0) tickSweep(memory);
        if (frameSeqCounter % 4 == 2) tickSweep(memory);
        if (frameSeqCounter == 7)     tickEnvelopeVolume(memory);
        // if (frameSeqCounter % 8 == 0) tickEnvelopeVolume(memory);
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
    // potentially remove below
    bool channel1On = getBit(NR52, Ch1On);
    bool channel2On = getBit(NR52, Ch2On);
    bool channel3On = getBit(NR52, Ch3On);
    bool channel4On = getBit(NR52, Ch4On);

    if (audioOn) {
        // audioCycles += cycles;
        // if (audioCycles % 2048 == 0) {
        //     tickTrameSequencer(memory); // every 8192 T-cycles (2048 M-cycles) the FS is ticked
        // }
        // channel2.tick(memory);
        // mixer();
        for (uint i = 0; i < cycles; i++) {
            tickTrameSequencer(memory);
            channel2.tick(memory);          // one M-cycle per call

            sampleTimer += 1.0;
            if (sampleTimer >= CYCLES_PER_SAMPLE) {
                sampleTimer -= CYCLES_PER_SAMPLE;
                mixer();
        }
    }
    }
}

// this needs to be something that updates an internal list of values to a vector of amplitudes
void Apu::mixer() {
    // if (channel2.amplitude > 0)
    //     std::cout << "ch2 amp: " << channel2.amplitude << std::endl;

    // float combo = (channel1.amplitude +
    //         channel2.amplitude +
    //         channel3.amplitude +
    //         channel4.amplitude) / 4;
    float combo = toFloat(channel2.amplitude);
    audioQueue.push_back(combo);
}


std::vector<float> Apu::takeSamples() {
    std::vector<float> out;
    out.swap(audioQueue);
    return out;
}