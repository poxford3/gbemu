// all heavily inspired by 
// https://nightshade256.github.io/2021/03/27/gb-sound-emulation.html
#include "utils/types.hpp"

class Mmu;

#ifndef CHANNEL_HPP
#define CHANNEL_HPP

class Channel {

    public:

        const int GAMEBOY_FREQUENCY = 1'048'576;
        const Word PERIOD_BOUNDS = 2048;
        static const Word MAX_LENGTH_TIMER;
        int amplitude = 0;

        virtual void tick() = 0;
        virtual void reset() = 0;
        virtual void tickLength(Mmu &memory) = 0;
        virtual void setEnabled(bool enabled, Mmu &memory) = 0;
        virtual void trigger(Mmu &memory) = 0;
        virtual void writeByte(Mmu &memory, Word address, Byte value) = 0;

        Channel() {}; // set dutyBit to 0 on instantiation
        virtual ~Channel() = default;

        Byte NRx1;
        Byte NRx2;
        Byte NRx3;
        Byte NRx4;

        bool channelEnabled;
        Word lengthTimer;
        bool left, right;
        bool DACenabled;
};

#endif


#ifndef CHANNEL1_HPP
#define CHANNEL1_HPP

class Channel1 : public Channel {

    public:

        Channel1();
        void tick();
        void reset();
        void tickLength(Mmu &memory);
        void tickSweep(Mmu &memory);
        void tickEnvelopeVolume();
        void setEnabled(bool enabled, Mmu &memory);
        void writeByte(Mmu &memory, Word address, Byte value);

        void debug();

    private:
        static const Word MAX_LENGTH_TIMER = 64;
        bool lengthEnable;
        bool isEnvelopeIncreasing;
        Word envelopePeriodTimer;
        int envelopeCurrentVolume;
        bool envelopeUpdating;
        // envelope sweep pace
        Byte stepPeriodPace; // amount that the envelope changes per cycle (?)
        Byte initialVolume;
        Word period;
        int periodTimer;
        Byte NR10;

        // sweep
        Byte sweepPeriod;
        bool sweepDecreasing;
        Byte sweepShift;

        int sweepTimer;
        bool sweepEnabled;
        Word shadowFrequency;

        Byte dutyBit;
        Byte selectedDutyCycle;
        std::array<Byte, 4> dutyTable = {
            0b00000001, // 12.5%
            0b00000011, // 25%
            0b00001111, // 50%
            0b11111100, // 75%
        };


        void trigger(Mmu &memory);
        Word calculateSweepFreq(Mmu &memory);
};

#endif


#ifndef CHANNEL2_HPP
#define CHANNEL2_HPP

class Channel2 : public Channel {

    public:

        Channel2();
        void tick();
        void reset();
        void tickLength(Mmu &memory);
        void tickEnvelopeVolume();
        void setEnabled(bool enabled, Mmu &memory);
        void writeByte(Mmu &memory, Word address, Byte value);

        void debug();

    private:
        static const Word MAX_LENGTH_TIMER = 64;
        bool lengthEnable;
        bool isEnvelopeIncreasing;
        Word envelopePeriodTimer;
        int envelopeCurrentVolume;
        bool envelopeUpdating;
        // envelope sweep pace
        Byte stepPeriodPace; // amount that the envelope changes per cycle (?)
        Byte initialVolume;
        Word period;
        int periodTimer;

        Byte dutyBit;
        Byte selectedDutyCycle;
        std::array<Byte, 4> dutyTable = {
            0b00000001, // 12.5%
            0b00000011, // 25%
            0b00001111, // 50%
            0b11111100, // 75%
        };


        void trigger(Mmu &memory);
};

#endif


#ifndef CHANNEL3_HPP
#define CHANNEL3_HPP

class Channel3 : public Channel {
    public:
        Channel3();
        void tick();
        void reset();
        void tickLength(Mmu &memory);
        void setEnabled(bool enabled, Mmu &memory);
        void trigger(Mmu &memory);
        void writeByte(Mmu &memory, Word address, Byte value);
    private:
        static const Word MAX_LENGTH_TIMER = 256;
        Byte initialVolume;
        Byte period;
        Byte periodTimer;
        bool lengthEnable;
        float outputLevel;
        Byte waveIdx; // wave index
        bool lowNibble; // which half of a byte are we reading
        std::array<Byte, 16> waveRam; // 0xFF30 - 0xFF3F;
        Byte NR30;
};

#endif


#ifndef CHANNEL4_HPP
#define CHANNEL4_HPP

class Channel4 : public Channel {
    public:
        Channel4();
        void tick();
        void reset();
        void tickLength(Mmu &memory);
        void tickEnvelopeVolume();
        void setEnabled(bool enabled, Mmu &memory);
        void trigger(Mmu &memory);
        void writeByte(Mmu &memory, Word address, Byte value);
    private:
        static const Word MAX_LENGTH_TIMER = 64;
        Byte period;
        int periodTimer;
        Word lengthTimer;
        Word envelopePeriodTimer;
        bool lengthEnable;
        bool isEnvelopeIncreasing;
        bool envelopeUpdating;
        Byte stepPeriodPace; // amount that the envelope changes per cycle (?)
        Byte initialVolume;
        int envelopeCurrentVolume;

        Word LFSR;
        bool widthMode;
        Byte divisorShift;
        Byte divisor;
};

#endif