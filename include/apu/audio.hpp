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

        // F must return a float between -1:1
        template<class F>
        void update(F&& nextSample);
        void queue(const std::vector<float>& mono, int volume);


    private:
        SDL_AudioDeviceID dev = 0;
        SDL_AudioSpec have{};
        uint targetBytes = 0;
        std::vector<sWord> buf;

};