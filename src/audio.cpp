// #include "apu/audio.hpp"
// #include <iostream>


// bool AudioPlayer::init(int rate, int targetMs) {
//     SDL_AudioSpec want{};
//     want.freq = rate;
//     want.format = AUDIO_S16SYS;
//     want.channels = 2;
//     want.samples = 1024;
//     // want.callback = nullptr; // using push mode instead of pull
//     want.callback = &AudioPlayer::callback; // using pull mode instead of push
//     want.userdata = this;

//     dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
//     if (!dev) {
//         SDL_Log("Audio open failed %s\n", SDL_GetError());
//         return false;
//     }

//     targetBytes = have.freq * targetMs / 1000 * have.channels * sizeof(sWord);
//     // std::cout << "target bytes " << targetBytes << "\n" << std::endl;
//     SDL_PauseAudioDevice(dev, 0);
//     return true;
// }


// void AudioPlayer::queue(const std::vector<float>& mono, int volume) {
//     // std::cout << "mono size " << mono.size() << std::endl;
//     // make the buffer fit size of vector
//     buf.resize(mono.size() * 2);
//     for (size_t i = 0; i < mono.size(); i++) {
//         // control overall volume (saves ears)
//         float gain = .1 * (static_cast<float>(volume) / 100.f);

//         // set value passed into buffer, clamp it to -1->1 for bounding
//         // then multiply by 32767 (2^16 => AUDIO_S16SYS) & gain for vol control
//         sWord v = static_cast<sWord>(std::clamp(mono[i], -1.f, 1.f) * 32767.f * gain);

//         // both channels same value for now
//         buf[i*2] = buf[i*2 + 1] = v;
//     }
//     // printf("buf size %zu\n", buf.size());
//     if (SDL_GetQueuedAudioSize(dev) < targetBytes * 2) {
//         SDL_QueueAudio(dev, buf.data(), buf.size() * sizeof(sWord));
//     }
// }


// void AudioPlayer::callback(void *userdata, Byte *stream, int len) {

//     int frames = len / 4; // 4 bytes per 16 bit sample
// }