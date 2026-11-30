#include <iostream>
// #include "mmu.hpp"
#include "channel.hpp"
// #include "utils/types.hpp"
// #include "utils/bit.hpp"

#ifndef APU_HPP
#define APU_HPP

class Apu {
    public:
        Apu(): frameSeqCounter{0}, audioQueue{{}} {}
        ~Apu();
        void reset();
        void updateSound(Mmu &memory, uint &cycles);
        void writeByte(Mmu &memory, Word address, Byte value);

        std::vector<float> audioQueue;
        std::vector<float> takeSamples();

        enum APUCounters {
            FS                  = 0, // 512 Hz
            LENGTH_CTRL         = 1, // 256 Hz
            SWEEP               = 2, // 128 Hz
            VOLUME_ENVELOPE     = 3  // 64 Hz 
        };

        enum NR52 {
            Ch1On = 0,
            Ch2On = 1,
            Ch3On = 2,
            Ch4On = 3,
            AudioOn = 7
        };
    private:
        Word audioCycles; // tracks cycles hit by the APU (not every cycle comes in and is ran)

        int currentVolume;
        // Channel1 channel1;
        Channel2 channel2;
        // Channel3 channel3;
        // Channel4 channel4;
        bool isCgb2xSpeed = false;
        bool prevDivCounter;
        static constexpr double M_CYCLE_HZ = 1048576.0;  // 4194304 / 4
        static constexpr double SAMPLE_RATE = 44100.0;
        static constexpr double CYCLES_PER_SAMPLE = M_CYCLE_HZ / SAMPLE_RATE; // ~23.78
        double sampleTimer = 0.0;   // member of Apu

        Byte frameSeqCounter;

        void tickTrameSequencer(Mmu &memory);
        void tickLength(Mmu &memory);
        void tickSweep(Mmu &memory);
        void tickEnvelopeVolume(Mmu &memory);
        float toFloat(int v) { return (v / 7.5f) - 1.0f; } // 7.5 = 15/2 with 15 being max amplitude of channel
        void mixer();

};

#endif // APU_HPP