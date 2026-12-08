#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace paw {

enum class GameplayEventType : int {
    CookieCollected = 0,
    ObstacleCleared = 1,
    ObstacleCollision = 2,
    RampEntered = 3,
    PlatformEntered = 4,
    PlatformJumpCompleted = 5,
    TrampolineActivated = 6,
    WallCleared = 7,
    NarrowPassageCleared = 8,
    PowerUpCollected = 9,
    PowerUpActivated = 10,
    PowerUpExpired = 11,
    MischiefActivated = 12,
    ObjectDestroyed = 13,
    TreatUsed = 14,
    FavoriteToyUsed = 15,
    DogCalled = 16,
    DogDistracted = 17,
    DogCaptured = 18,
    DistanceMilestone = 19,
    RunFinished = 20,
    Count = 21
};

struct GameplayEvent {
    GameplayEventType type;
    std::uint64_t entityId;
    int intParam;
    float floatParam;

    GameplayEvent()
        : type(GameplayEventType::CookieCollected),
          entityId(0u),
          intParam(0),
          floatParam(0.0f) {}

    GameplayEvent(GameplayEventType t, std::uint64_t id = 0u, int iParam = 0, float fParam = 0.0f)
        : type(t),
          entityId(id),
          intParam(iParam),
          floatParam(fParam) {}
};

class GameplayEventLog {
public:
    GameplayEventLog() : frameEvents_(), runCounts_() {
        frameEvents_.reserve(64);
        runCounts_.fill(0);
    }

    void resetRun() {
        frameEvents_.clear();
        runCounts_.fill(0);
    }

    void beginFrame() {
        frameEvents_.clear();
    }

    void emit(GameplayEventType type, std::uint64_t entityId = 0u, int intParam = 0, float floatParam = 0.0f) {
        const int idx = static_cast<int>(type);
        if (idx >= 0 && idx < static_cast<int>(GameplayEventType::Count)) {
            ++runCounts_[static_cast<std::size_t>(idx)];
        }
        frameEvents_.push_back(GameplayEvent(type, entityId, intParam, floatParam));
    }

    const std::vector<GameplayEvent>& frameEvents() const { return frameEvents_; }

    int countForRun(GameplayEventType type) const {
        const int idx = static_cast<int>(type);
        if (idx < 0 || idx >= static_cast<int>(GameplayEventType::Count)) {
            return 0;
        }
        return runCounts_[static_cast<std::size_t>(idx)];
    }

private:
    std::vector<GameplayEvent> frameEvents_;
    std::array<int, static_cast<std::size_t>(GameplayEventType::Count)> runCounts_;
};

inline const char* gameplayEventName(GameplayEventType type) {
    switch (type) {
        case GameplayEventType::CookieCollected:       return "CookieCollected";
        case GameplayEventType::ObstacleCleared:       return "ObstacleCleared";
        case GameplayEventType::ObstacleCollision:     return "ObstacleCollision";
        case GameplayEventType::RampEntered:           return "RampEntered";
        case GameplayEventType::PlatformEntered:       return "PlatformEntered";
        case GameplayEventType::PlatformJumpCompleted: return "PlatformJumpCompleted";
        case GameplayEventType::TrampolineActivated:   return "TrampolineActivated";
        case GameplayEventType::WallCleared:           return "WallCleared";
        case GameplayEventType::NarrowPassageCleared:  return "NarrowPassageCleared";
        case GameplayEventType::PowerUpCollected:      return "PowerUpCollected";
        case GameplayEventType::PowerUpActivated:      return "PowerUpActivated";
        case GameplayEventType::PowerUpExpired:        return "PowerUpExpired";
        case GameplayEventType::MischiefActivated:     return "MischiefActivated";
        case GameplayEventType::ObjectDestroyed:       return "ObjectDestroyed";
        case GameplayEventType::TreatUsed:             return "TreatUsed";
        case GameplayEventType::FavoriteToyUsed:       return "FavoriteToyUsed";
        case GameplayEventType::DogCalled:             return "DogCalled";
        case GameplayEventType::DogDistracted:         return "DogDistracted";
        case GameplayEventType::DogCaptured:           return "DogCaptured";
        case GameplayEventType::DistanceMilestone:     return "DistanceMilestone";
        case GameplayEventType::RunFinished:           return "RunFinished";
        default:                                       return "Unknown";
    }
}

} // namespace paw

