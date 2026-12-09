// Native Windows audio check; requires an output device (not a headless test).
#include "audio/AudioManager.h"
#include <cstdio>

int main() {
    paw::AudioManager audio;
    if (!audio.init() || audio.backend() != paw::AudioBackend::WinMM) return 1;
    if (!audio.play(paw::SoundId::CookieCollect)) return 2;
    if (!audio.play(paw::SoundId::CookieCollect)) return 3;
    const int overlapping = audio.activeCoinVoiceCount();
    std::printf("Concurrent coin voices: %d\n", overlapping);
    if (overlapping != 2) return 4;
    audio.setVolume(audio.volume());
    if (audio.activeCoinVoiceCount() != 2) return 5;
    if (!audio.play(paw::SoundId::PowerUpCollect)) return 6;
    if (audio.activeCoinVoiceCount() != 2) return 7;
    audio.setMuted(true);
    if (audio.activeCoinVoiceCount() != 0) return 8;
    audio.setMuted(false);
    if (!audio.play(paw::SoundId::CookieCollect)) return 9;
    audio.shutdown();
    if (audio.activeCoinVoiceCount() != 0) return 10;
    std::puts("PASS: overlap, unchanged volume, power-up coexistence, mute, reuse, shutdown");
    return 0;
}
