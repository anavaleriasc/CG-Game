#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace paw {

enum class SoundId : int {
    UiNavigate = 0,
    UiConfirm = 1,
    UiBack = 2,
    RunStart = 3,
    LaneSwitch = 4,
    Jump = 5,
    SuperJump = 6,
    Trampoline = 7,
    DuckSlide = 8,
    CookieCollect = 9,
    PowerUpCollect = 10,
    MischiefActivate = 11,
    ObstacleHit = 12,
    ShieldBreak = 13,
    ObstacleDestroy = 14,
    DogBark = 15,
    AchievementUnlock = 16,
    Victory = 17,
    GameOver = 18,
    ShieldCollect = 19,
    Count = 20
};

inline const char* soundIdName(SoundId id) {
    switch (id) {
        case SoundId::UiNavigate:        return "UiNavigate";
        case SoundId::UiConfirm:         return "UiConfirm";
        case SoundId::UiBack:            return "UiBack";
        case SoundId::RunStart:          return "RunStart";
        case SoundId::LaneSwitch:        return "LaneSwitch";
        case SoundId::Jump:              return "Jump";
        case SoundId::SuperJump:         return "SuperJump";
        case SoundId::Trampoline:        return "Trampoline";
        case SoundId::DuckSlide:         return "DuckSlide";
        case SoundId::CookieCollect:     return "CookieCollect";
        case SoundId::PowerUpCollect:    return "PowerUpCollect";
        case SoundId::ShieldCollect:     return "ShieldCollect";
        case SoundId::MischiefActivate:  return "MischiefActivate";
        case SoundId::ObstacleHit:       return "ObstacleHit";
        case SoundId::ShieldBreak:       return "ShieldBreak";
        case SoundId::ObstacleDestroy:   return "ObstacleDestroy";
        case SoundId::DogBark:           return "DogBark";
        case SoundId::AchievementUnlock: return "AchievementUnlock";
        case SoundId::Victory:           return "Victory";
        case SoundId::GameOver:          return "GameOver";
        default:                         return "Unknown";
    }
}

inline const char* defaultSoundAssetPath(SoundId id) {
    switch (id) {
        case SoundId::UiNavigate:        return "assets/audio/sfx_ui_navigate.wav";
        case SoundId::UiConfirm:         return "assets/audio/sfx_ui_confirm.wav";
        case SoundId::UiBack:            return "assets/audio/sfx_ui_back.wav";
        case SoundId::RunStart:          return "assets/audio/sfx_run_start.wav";
        case SoundId::LaneSwitch:        return "assets/audio/sfx_lane_switch.wav";
        case SoundId::Jump:              return "assets/audio/mixkit-quick-jump-arcade-game-239.wav";
        case SoundId::SuperJump:         return "assets/audio/sfx_super_jump.wav";
        case SoundId::Trampoline:        return "assets/audio/sfx_trampoline.wav";
        case SoundId::DuckSlide:         return "assets/audio/sfx_duck_slide.wav";
        case SoundId::CookieCollect:     return "assets/audio/mixkit-winning-a-coin-video-game-2069.wav";
        case SoundId::PowerUpCollect:    return "assets/audio/mixkit-video-game-health-recharge-2837.wav";
        case SoundId::MischiefActivate:  return "assets/audio/mixkit-player-boost-recharging-2040.wav";
        case SoundId::ObstacleHit:       return "assets/audio/mixkit-small-hit-in-a-game-2072.wav";
        case SoundId::ShieldBreak:       return "assets/audio/sfx_shield_break.wav";
        case SoundId::ShieldCollect:     return "assets/audio/wow_sound_effect.wav";
        case SoundId::ObstacleDestroy:   return "assets/audio/sfx_obstacle_destroy.wav";
        case SoundId::DogBark:           return "assets/audio/dragon-studio-dog-bark-382732.wav";
        case SoundId::AchievementUnlock: return "assets/audio/sfx_achievement.wav";
        case SoundId::Victory:           return "assets/audio/mixkit-winning-an-extra-bonus-2060.wav";
        case SoundId::GameOver:          return "assets/audio/mixkit-player-losing-or-failing-2042.wav";
        default:                         return "";
    }
}

class SoundEventQueue {
public:
    static constexpr std::size_t kMaxPendingEvents = 64u;

    SoundEventQueue() : pending_(), totalEmitted_() {
        pending_.reserve(kMaxPendingEvents);
        totalEmitted_.fill(0);
    }

    void push(SoundId id) {
        const int idx = static_cast<int>(id);
        if (idx < 0 || idx >= static_cast<int>(SoundId::Count)) {
            return;
        }
        ++totalEmitted_[static_cast<std::size_t>(idx)];
        if (pending_.size() < kMaxPendingEvents) {
            pending_.push_back(id);
        }
    }

    const std::vector<SoundId>& pending() const { return pending_; }

    void clearPending() { pending_.clear(); }

    void resetCounts() {
        pending_.clear();
        totalEmitted_.fill(0);
    }

    int emittedCount(SoundId id) const {
        const int idx = static_cast<int>(id);
        if (idx < 0 || idx >= static_cast<int>(SoundId::Count)) {
            return 0;
        }
        return totalEmitted_[static_cast<std::size_t>(idx)];
    }

    int totalEmitted() const {
        int sum = 0;
        for (std::size_t i = 0; i < totalEmitted_.size(); ++i) {
            sum += totalEmitted_[i];
        }
        return sum;
    }

private:
    std::vector<SoundId> pending_;
    std::array<int, static_cast<std::size_t>(SoundId::Count)> totalEmitted_;
};

} // namespace paw

