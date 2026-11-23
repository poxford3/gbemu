// audio controller for the emulator,
// separate from the APU which handles the Gameboy's audio

#include <SDL2/SDL.h>
#include "utils/types.hpp"

class AudioPlayer {
    public:

        AudioPlayer() = default;
        ~AudioPlayer() = default;

        bool init(int rate = 44100, int targetMs = 60);
        int sampleRate() const { return have.freq; }
        float toFloat(int v) { return (v / 7.5f) - 1.0f; } // 7.5 = 15/2 with 15 being max amplitude of channel

        // F must return a float between -1:1
        template<class F>
        void update(F&& nextSample);


    private:
        SDL_AudioDeviceID dev = 0;
        SDL_AudioSpec have{};
        uint targetBytes = 0;
        std::vector<sWord> buf;

};