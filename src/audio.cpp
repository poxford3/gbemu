#include "apu/audio.hpp"
#include <iostream>

// AudioPlayer::AudioPlayer() {}

// AudioPlayer::~AudioPlayer() {}


bool AudioPlayer::init(int rate, int targetMs) {
    SDL_AudioSpec want{};
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = nullptr; // using push mode instead of pull

    dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (!dev) {
        SDL_Log("Audio open failed %s\n", SDL_GetError());
        return false;
    }

    targetBytes = have.freq * targetMs / 1000 * have.channels * sizeof(sWord);
    std::cout << "target bytes " << targetBytes << "\n" << std::endl;
    SDL_PauseAudioDevice(dev, 0);
    return true;
}

/*
    reserved for testing
*/
template <class F>
void AudioPlayer::update(F&& nextSample) {
    const int chunkFrames = have.freq / 100; // 10ms / chunk
    while (SDL_GetQueuedAudioSize(dev) < targetBytes) {
        buf.resize(chunkFrames * 2);
        for (int i = 0; i < chunkFrames; i++) {
            float s = std::clamp(nextSample(), -1.f, 1.f); // keep bounds, no overflow
            sWord v = static_cast<sWord>(s * 32767.f); // convert S to int16
            buf[i * 2]      = v;
            buf[i * 2 + 1]  = v;
        }
        // printf("SDL_GetQueuedAudioSize: %i\n", SDL_GetQueuedAudioSize(dev));
        SDL_QueueAudio(dev, buf.data(), buf.size() * sizeof(sWord));
    }
}


void AudioPlayer::queue(const std::vector<float>& mono, int volume) {
    buf.resize(mono.size() * 2);
    // if (mono.size() > 0) std::cout << mono.size() << std::endl;
    for (size_t i = 0; i < mono.size(); i++) {
        // if (i <= 10) std::cout << mono[i] << ", ";
        // float gain = .005 * volume;
        sWord v = static_cast<sWord>(std::clamp(mono[i], -1.f, 1.f) * 32767.f );
        buf[i*2] = buf[i*2 + 1] = v;
    }
    // std::cout << "\n";
    // printf("buf size %zu\n", buf.size());
    if (SDL_GetQueuedAudioSize(dev) < targetBytes * 2) {
        SDL_QueueAudio(dev, buf.data(), buf.size() * sizeof(sWord));
    }
}