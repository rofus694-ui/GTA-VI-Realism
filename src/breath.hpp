#pragma once
#include <mmsystem.h>
#include <cmath>
#include <cstring>
#pragma comment(lib, "winmm.lib")

namespace realism::breath {
// A short, locally synthesized double gasp. No audio files or streaming.
struct Wave {
    static constexpr int rate = 22050, count = rate * 3 / 5;
    char riff[4]{'R','I','F','F'};
    uint32_t length = 36 + 2 * count;
    char header[8]{'W','A','V','E','f','m','t',' '};
    uint32_t fmtSize = 16;
    uint16_t pcm = 1, channels = 1;
    uint32_t frequency = rate, bytes = 2 * rate;
    uint16_t align = 2, bits = 16;
    char data[4]{'d','a','t','a'};
    uint32_t size = 2 * count;
    int16_t samples[count]{};

    Wave() {
        uint32_t seed = 89172;
        double low = 0, high = 0, phase = 0, flutter = 0;
        for (int i = 0; i < count; ++i) {
            double t = double(i) / rate;
            seed = 1664525u * seed + 1013904223u;
            double air = double(seed >> 16) / 32768 - 1;
            low += .47 * (air - low);
            high += .11 * (low - high);
            flutter += .004 * (air - flutter);
            double u = t < .23 ? t / .23 : (t - .23) / .37;
            double pulse = std::sin(3.14159265 * u);
            double amplitude = pulse * pulse * (.72 + .25 * std::sin(162*t + 9*flutter));
            phase += 6.2831853 * (128 - 48 * u + 108 * flutter) / rate;
            double voice = std::sin(phase) + .58*std::sin(3*phase) + .34*std::sin(5*phase);
            samples[i] = static_cast<int16_t>(amplitude * (10400*(low - high) + 2300*voice));
        }
    }
};
static_assert(sizeof(Wave) == 44 + Wave::count * 2);
inline Time playingUntil = 0;
inline void gasp() {
    static const Wave wave{};
    if (GetTickCount64() < playingUntil) return;
    if (PlaySoundA(reinterpret_cast<LPCSTR>(&wave), nullptr,
                   SND_MEMORY | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP))
        playingUntil = GetTickCount64() + 650;
}
inline void stop() {
    if (GetTickCount64() < playingUntil) PlaySoundA(nullptr, nullptr, 0);
    playingUntil = 0;
}
}
