// audio controller for the emulator,
// separate from the APU which handles the Gameboy's audio

#include <SDL2/SDL.h>
#include "utils/types.hpp"


class RingBuffer {
    public:
        explicit RingBuffer(size_t capacityPow2) // must be a multiple of 2
            : data(capacityPow2), mask(capacityPow2 - 1) {}


        size_t size() const {
            return head.load(std::memory_order_acquire) - tail.load(std::memory_order_acquire);
        }

        // producer (comes from gameboy)
        // returns what was written
        size_t write(const float *src, size_t n) {
            size_t h = head.load(std::memory_order_relaxed);
            size_t t = tail.load(std::memory_order_acquire);
            n = std::min(n, data.size() - (h - t)); // don't overwrite unread data
            for (size_t i = 0; i < n; i++)
                data[(h + i) & mask] = src[i];

            head.store(h + n, std::memory_order_release);
            return n;
        }

        // consumer (audio size)
        // returns what was read
        size_t read(float *dst, size_t n) {
            size_t t = tail.load(std::memory_order_relaxed);
            size_t h = head.load(std::memory_order_acquire);
            n = std::min(n, (h - t));
            for (size_t i = 0; i < n; ++i)
                dst[i] = data[(t + i) & mask];
            
            tail.store(t + n, std::memory_order_release);
            return n;
        }

    private:
        std::vector<float> data;
        size_t mask;
        std::atomic<size_t> head{0}, tail{0};
};


class AudioPlayer {
    public:
        bool init(int rate = 44100) {
            SDL_AudioSpec want{};
            want.freq     = rate;
            want.format   = AUDIO_S16SYS;
            want.channels = 2;
            want.samples  = 512;                 // frames per callback: 512/44100 = ~11.6 ms
            want.callback = &AudioPlayer::audioCallback;
            want.userdata = this;

            dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
            if (!dev) { SDL_Log("open failed: %s", SDL_GetError()); return false; }

            scratch.resize(have.samples);        // preallocate: no allocation in the callback
            SDL_PauseAudioDevice(dev, 0);
            return true;
        }

        ~AudioPlayer() { if (dev) SDL_CloseAudioDevice(dev); }   // stops the callback first

        // Called from the emulator thread. Replaces your old queue().
        void queue(const std::vector<float>& mono, int vol) {
            volume = vol; // set volume of output
            size_t written = ring.write(mono.data(), mono.size());
            if (written < mono.size()) overruns++;   // ring was full; extras dropped
        }

        size_t buffered() const { return ring.size(); }
        int sampleRate() const { return have.freq; }

        std::atomic<int> underruns{0}, overruns{0};  // read these from the main thread to debug

    private:
        static void audioCallback(void* userdata, Uint8* stream, int len) {
            auto* self = static_cast<AudioPlayer*>(userdata);
            auto* out  = reinterpret_cast<int16_t*>(stream);
            int frames = len / (int)(sizeof(int16_t) * 2);
            frames = std::min<int>(frames, (int)self->scratch.size());

            size_t got = self->ring.read(self->scratch.data(), frames);

            for (size_t i = 0; i < got; ++i) {
                float s = std::clamp(self->scratch[i], -1.0f, 1.0f);
                float gain = .1 * (static_cast<float>(self->volume) / 100.f);
                int16_t v = static_cast<int16_t>(s * 32767.0f) * gain;
                out[i * 2] = out[i * 2 + 1] = v;
                self->lastSample = v;
            }

            if ((int)got < frames) {                 // emulator didn't keep up
                self->underruns++;
                for (int i = (int)got; i < frames; ++i)
                    // out[i * 2] = out[i * 2 + 1] = self->lastSample;   // hold last value (quieter than a pop)
                    out[i * 2] = out[i * 2 + 1] = 0;
            }
        }

        SDL_AudioDeviceID dev = 0;
        SDL_AudioSpec have{};
        RingBuffer ring{8192};                       // ~186 ms of mono samples at 44.1k
        std::vector<float> scratch;
        int16_t lastSample = 0;
        int volume = 0;
};
