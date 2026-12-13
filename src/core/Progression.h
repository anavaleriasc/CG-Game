#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/GameplayEvents.h"

namespace paw {

enum class MissionKind : int {
    CollectBiscuits = 0,
    TravelDistance = 1,
    ActivateMischief = 2,
    ReachCombo2x = 3,
    CollectPowerUp = 4,
    DestroyObjects = 5,
    OfferTreats = 6,
    CallDogByName = 7,
    UseFavoriteToy = 8,
    FastRescue = 9
};

struct RunMission {
    MissionKind kind;
    char title[48];
    char description[80];
    int progress;
    int target;
    bool completed;

    RunMission()
        : kind(MissionKind::CollectBiscuits),
          progress(0),
          target(1),
          completed(false) {
        title[0] = '\0';
        description[0] = '\0';
    }
};

enum class AchievementId : int {
    FirstSteps = 0,       // Primeiros passos (completar 1 partida)
    CookieLover = 1,      // Amante de biscoitos (coletar 50 biscoitos acumulados)
    LimitlessMischief = 2,// Travessura sem limites (destruir 10 objetos em Travessura)
    ComboMaster = 3,      // Combo de elite (alcancar multiplicador 3x ou maior)
    BestFriend = 4,       // Grande amizade (concluir resgate no Modo Resgate)
    FamiliarVoice = 5,    // Voz familiar (usar Chamado pelo nome [Q] 3 vezes)
    Collector = 6,        // Colecao especial (coletar 10 power-ups/itens especiais)
    MissionAccomplished = 7, // Objetivo cumprido (concluir 3 missoes de partida)
    Count = 8
};

struct AchievementEntry {
    AchievementId id;
    char title[40];
    char description[80];
    int progress;
    int target;
    bool unlocked;

    AchievementEntry()
        : id(AchievementId::FirstSteps),
          progress(0),
          target(1),
          unlocked(false) {
        title[0] = '\0';
        description[0] = '\0';
    }
};

struct RunProgressSummary {
    int totalBiscuitsRun;
    int distanceMetersRun;
    int maxComboMultiplierRun;
    int destroyedObjectsRun;
    int powerUpsCollectedRun;
    int treatsUsedRun;
    int dogCallsRun;
    int favoriteToysUsedRun;
    float elapsedSeconds;
    bool wonRescue;
    bool runEnded;

    RunProgressSummary()
        : totalBiscuitsRun(0),
          distanceMetersRun(0),
          maxComboMultiplierRun(1),
          destroyedObjectsRun(0),
          powerUpsCollectedRun(0),
          treatsUsedRun(0),
          dogCallsRun(0),
          favoriteToysUsedRun(0),
          elapsedSeconds(0.0f),
          wonRescue(false),
          runEnded(false) {}
};

class ProgressionSystem {
public:
    static constexpr int kMaxActiveMissions = 3;
    static constexpr int kAchievementCount = static_cast<int>(AchievementId::Count);

    explicit ProgressionSystem(const std::string& filePath = config::kAchievementsFilePath);

    bool load();
    bool save();

    void startRun(GameMode mode, std::uint32_t seed);
    void processEvents(const std::vector<GameplayEvent>& events, const RunProgressSummary& summary);
    void finalizeRun(const RunProgressSummary& summary);

    bool hasCompletedOnboarding(GameMode mode) const;
    void markOnboardingCompleted(GameMode mode);
    void resetOnboardingCompleted();

    const std::array<RunMission, kMaxActiveMissions>& activeMissions() const { return missions_; }
    int activeMissionCount() const { return missionCount_; }
    int completedMissionsInRun() const;

    const std::array<AchievementEntry, kAchievementCount>& achievements() const { return achievements_; }
    int unlockedAchievementCount() const;

    float missionToastTimer() const { return missionToastTimer_; }
    const char* missionToastText() const { return missionToastText_; }
    void updateToastTimer(float dt);

    bool isDirty() const { return dirty_; }
    const std::string& filePath() const { return filePath_; }

private:
    void initAchievementDefaults();
    bool addAchievementProgress(AchievementId id, int delta);
    bool setAchievementProgressMax(AchievementId id, int value);
    void setToast(const char* prefix, const char* title);

    std::string filePath_;
    bool dirty_;
    bool onboardingEscapeDone_;
    bool onboardingRescueDone_;

    std::array<RunMission, kMaxActiveMissions> missions_;
    int missionCount_;

    std::array<AchievementEntry, kAchievementCount> achievements_;

    float missionToastTimer_;
    char missionToastText_[96];
};

} // namespace paw

