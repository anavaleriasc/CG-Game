#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>

#include "core/SoundEvents.h"

namespace paw {

enum class AudioBackend {
    Null,
    PipeWire,
    PulseAudio,
    Alsa,
    AfPlay,
    WinMM
};

struct WavHeaderInfo {
    bool valid;
    std::uint16_t audioFormat;
    std::uint16_t channels;
    std::uint32_t sampleRate;
    std::uint16_t bitsPerSample;
    std::uint32_t dataOffset;
    std::uint32_t dataSize;

    WavHeaderInfo()
        : valid(false),
          audioFormat(0u),
          channels(0u),
          sampleRate(0u),
          bitsPerSample(0u),
          dataOffset(0u),
          dataSize(0u) {}
};

class AudioManager {
public:
    static constexpr std::size_t kSoundCount = static_cast<std::size_t>(SoundId::Count);
    static constexpr std::size_t kMaxVoices = 6u;
    static constexpr std::size_t kMaxCoinVoices = 32u;
    static constexpr float kDefaultVolume = 0.80f;
    static constexpr float kVolumeStep = 0.10f;

    AudioManager();
    ~AudioManager();

    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    bool init(bool headlessMode = false);
    void shutdown();
    void update(float dt);

    bool play(SoundId id);
    void consumeAndPlay(SoundEventQueue& queue);

    void setMuted(bool muted);
    bool isMuted() const { return muted_; }
    bool toggleMute();

    void setVolume(float volume);
    float volume() const { return volume_; }
    int volumePercent() const;
    float adjustVolume(float delta);
    float stepVolumeDown(float step = kVolumeStep);
    float stepVolumeUp(float step = kVolumeStep);

    static bool scaleWavPcm16Buffer(
        const std::vector<std::uint8_t>& rawWav,
        const WavHeaderInfo& info,
        float gain,
        std::vector<std::uint8_t>& outScaledWav
    );

    AudioBackend backend() const { return backend_; }
    const char* backendName() const;
    bool isInitialized() const { return initialized_; }

    int loadedAssetCount() const { return loadedAssetCount_; }
    int playedCount() const { return playedCount_; }
    int activeCoinVoiceCount() const;
    int suppressedByCooldownCount() const { return suppressedByCooldownCount_; }
    int suppressedByMuteCount() const { return suppressedByMuteCount_; }

    static float cooldownSeconds(SoundId id);
    static bool inspectWavFile(const char* path, WavHeaderInfo* outInfo = nullptr);

private:
    void reapFinishedVoices(bool waitForAll);
    bool dispatchBackend(std::size_t idx);
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
    void rebuildScaledWindowsBuffers();
    struct WindowsCoinVoices;
    std::unique_ptr<WindowsCoinVoices> coinVoices_;
    void initializeCoinVoices();
    void closeCoinVoices();
    bool playCoinVoice();
#endif

    bool initialized_;
    AudioBackend backend_;
    bool muted_;
    float volume_;
    float elapsedTime_;
    int loadedAssetCount_;
    int playedCount_;
    int suppressedByCooldownCount_;
    int suppressedByMuteCount_;

    std::array<bool, kSoundCount> assetAvailable_;
    std::array<std::string, kSoundCount> assetPaths_;
    std::array<float, kSoundCount> lastPlayTime_;
    std::array<WavHeaderInfo, kSoundCount> wavInfos_;

#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
    std::array<std::vector<std::uint8_t>, kSoundCount> rawWavs_;
    std::array<std::vector<std::uint8_t>, kSoundCount> scaledWavs_;
#elif !defined(PEGA_TOTO_HEADLESS_AUDIO)
    std::string playerExecutable_;
    std::array<int, kMaxVoices> activePids_;
#endif
};

} // namespace paw

