#pragma once

#include <cstdint>
#include <string>

#include "core/DogCatalog.h"
#include "core/OwnerCatalog.h"
#include "core/FixedTimestep.h"
#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/GameplayEvents.h"
#include "core/HighScore.h"
#include "core/Progression.h"
#include "core/SoundEvents.h"
#include "gameplay/Camera.h"
#include "gameplay/Collision.h"
#include "gameplay/ComboSystem.h"
#include "gameplay/DogAI.h"
#include "gameplay/OwnerAI.h"
#include "gameplay/ParticleSystem.h"
#include "gameplay/Player.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {

class Game {
public:
    explicit Game(
        const std::string& highScorePath = config::kHighScoreFilePath,
        const std::string& rescueRecordPath = "",
        const std::string& achievementsPath = ""
    );

    // Inicializa no estado Menu (padrao: Modo Fuga pre-selecionado para compatibilidade)
    void init(std::uint32_t seed = config::kDefaultWorldSeed);

    // Selecao e controle de modos (independentes do estado global da aplicacao)
    void setGameMode(GameMode mode);
    void startGame();
    void startGame(GameMode mode);
    void startGameWithSeed(std::uint32_t seed);
    void startGameWithSeed(GameMode mode, std::uint32_t seed);
    void startGameWithIntro();
    void startGameWithIntro(GameMode mode);
    void startGameWithSeedAndIntro(GameMode mode, std::uint32_t seed);
    void skipIntroCutscene();
    void reset();
    void resetWithSeed(std::uint32_t seed);
    void returnToMenu();
    void shutdown();

    // Navegacao do menu principal, paginas, modos e selecao de personagens.
    void menuMoveSelection(int delta);
    void menuMoveVertical(int delta);
    void menuMoveHorizontal(int delta);
    bool setMenuSelectedOption(int option);
    bool setModeSelectedOption(int option);
    void openMenuScreen(MenuScreen screen);
    void confirmModeSelection();
    void startSelectedMode();
    void confirmDogSelection(bool playIntro = false);
    void menuGoBack();
    void requestExitConfirmation();
    void cancelExitConfirmation();
    bool confirmExitConfirmation();
    bool exitConfirmationOpen() const { return exitConfirmationOpen_; }
    void toggleMenuInstructions();
    void closeSubMenu();
    bool setInstructionsTab(int tab);
    int instructionsTab() const { return instructionsTab_; }
    void setQuickPlayModeAndOpenSelect(GameMode mode);
    MenuScreen menuScreen() const { return menuScreen_; }
    int menuSelectedOption() const { return menuSelectedOption_; }
    int modeSelectedOption() const { return modeSelectedOption_; }
    bool showMenuInstructions() const { return menuScreen_ == MenuScreen::Instructions; }

    // Catalogo e selecao cosmetica do cachorro (compartilhada entre Fuga e Resgate)
    const DogCatalog& dogCatalog() const { return dogCatalog_; }
    DogCatalog& mutableDogCatalogForTest() { return dogCatalog_; }
    DogBreed selectedDogBreed() const;
    const DogAppearance& selectedDogAppearance() const;
    bool selectDogBreed(DogBreed breed);
    DogBreed cycleSelectedDog(int delta);

    // Catalogo e selecao cosmetica do avatar da tutora (compartilhada entre Fuga e Resgate)
    const OwnerCatalog& ownerCatalog() const { return ownerCatalog_; }
    OwnerCatalog& mutableOwnerCatalogForTest() { return ownerCatalog_; }
    OwnerAvatar selectedOwnerAvatar() const;
    const OwnerAppearance& selectedOwnerAppearance() const;
    bool selectOwnerAvatar(OwnerAvatar avatar);
    OwnerAvatar cycleSelectedOwner(int delta);
    int characterSelectFocus() const { return characterSelectFocus_; }
    bool setCharacterSelectFocus(int focus);

    // Avanca o game loop com delta bruto medido do quadro, aplicando passo fixo.
    // Retorna quantos passos fixos foram executados.
    int advanceFrame(float rawFrameDt);

    // Executa exatamente um passo fixo deterministico (ativo somente em Playing).
    void fixedUpdate(float dt);

    // Comandos de controle do jogador (ativos somente em GameState::Playing)
    bool movePlayerLeft();
    bool movePlayerRight();
    bool jumpPlayer();
    bool duckOrFastFallPlayer();
    bool activateMischiefMode();  // Modo Fuga (E)
    bool offerTreat();            // Modo Resgate (E)
    bool useFavoriteToy();        // Modo Resgate (T)
    bool callDogByName();         // Modo Resgate (Q)
    bool attemptManualCapture();  // Modo Resgate (F)

    // Onboarding guiado com ritmo lento na primeira explicacao
    void enableOnboardingForRun(bool forceRestart = true);
    void requestTutorialReplay();
    void skipOnboarding();
    bool isOnboardingActive() const { return onboardingActive_; }
    OnboardingStep onboardingStep() const { return onboardingStep_; }
    float onboardingSpeedScale() const { return onboardingSpeedScale_; }

    // Controles de estado, camera e depuracao
    void setState(GameState state);
    void togglePause();
    CameraMode cycleCameraMode();
    void setCameraMode(CameraMode mode);
    void toggleLighting();
    void toggleShadingMode();
    void toggleDebugOverlay();
    void toggleVerticalDebugCourse();
    void setVerticalDebugCourseEnabled(bool enabled);
    bool isVerticalDebugCourseEnabled() const { return world_.verticalDebugCourseEnabled(); }
    void toggleTrampolineDebugCourse();
    void setTrampolineDebugCourseEnabled(bool enabled);
    bool isTrampolineDebugCourseEnabled() const { return world_.trampolineDebugCourseEnabled(); }
    void onViewportResized(int width, int height);
    void onWindowMinimized();

    // Controle de volume e mudo (0% .. 100%, independente do loop de gameplay)
    float audioVolume() const { return audioVolume_; }
    int audioVolumePercent() const;
    bool isAudioMuted() const { return audioMuted_; }
    void setAudioVolume(float volume);
    float stepAudioVolumeDown(float step = 0.10f);
    float stepAudioVolumeUp(float step = 0.10f);
    void setAudioMuted(bool muted);
    bool toggleAudioMute();

    // Consultas somente leitura para Renderer, HUD e testes
    GameMode gameMode() const { return gameMode_; }
    CharacterType controlledCharacter() const;
    GameState state() const { return state_; }
    GameOverReason gameOverReason() const { return gameOverReason_; }
    bool isNewRecord() const { return isNewRecord_; }

    const Player& player() const { return player_; }
    const OwnerAI& owner() const { return owner_; }
    const DogAI& dogAI() const { return dogAI_; }
    const World& world() const { return world_; }
    World& mutableWorldForTest() { return world_; }
    Player& mutablePlayerForTest() { return player_; }
    OwnerAI& mutableOwnerForTest() { return owner_; }
    DogAI& mutableDogAIForTest() { return dogAI_; }
    const Camera& camera() const { return camera_; }
    const FixedTimestep& timestep() const { return timestep_; }
    const CollisionFrameResult& lastCollisionResult() const { return lastCollisionResult_; }
    const ComboSystem& comboSystem() const { return combo_; }
    const GameplayEventLog& eventLog() const { return eventLog_; }
    const SoundEventQueue& soundEvents() const { return soundEvents_; }
    SoundEventQueue& mutableSoundEvents() { return soundEvents_; }
    void clearPendingSoundEvents() { soundEvents_.clearPending(); }
    const ParticleSystem& particleSystem() const { return particles_; }
    const ProgressionSystem& progression() const { return progression_; }
    ProgressionSystem& mutableProgressionForTest() { return progression_; }
    bool isDogWithinCallRange() const;
    ProxyEntityState playerProxy() const { return player_.proxySnapshot(); }
    ProxyEntityState ownerProxy() const;
    const RenderDebugOptions& renderOptions() const { return renderOptions_; }

    // Relacoes espaciais (> 0 quando o cachorro esta a frente da tutora nos dois modos)
    float chaseDistance() const;
    float lateralDistance() const;
    bool canCaptureDogNow(bool* outBlockedByObstacle = nullptr) const;
    bool isDogWithinTreatRange() const;

    float distanceTraveled() const { return distanceTraveled_; }
    float matchElapsedTime() const { return matchElapsedTime_; }
    int biscuitsCollected() const { return biscuitsCollected_; }
    int treatsCollectedTotal() const { return treatsCollectedTotal_; }
    int treatsUsedTotal() const { return treatsUsedTotal_; }
    int score() const;
    int highScore() const { return highScore_.bestScore(); }
    bool hasRescueRecord() const { return rescueRecord_.hasRecord(); }
    float rescueBestTime() const { return rescueRecord_.bestTimeSeconds(); }
    float difficultyFactor() const;
    float progressiveBaseSpeed() const;
    int totalCollisions() const { return totalCollisions_; }
    float biscuitAnimTime() const { return biscuitAnimTime_; }
    float gameOverAnimTime() const { return gameOverAnimTime_; }
    float introAnimTime() const { return introAnimTime_; }
    bool isIntroCutsceneActive() const { return state_ == GameState::IntroCutscene; }
    IntroStimulusRenderState introStimulusRenderState() const;
    bool isCapturePickupCutsceneActive() const {
        return (state_ == GameState::GameOver && gameMode_ == GameMode::Escape) ||
               (state_ == GameState::Victory && gameMode_ == GameMode::Rescue);
    }
    bool isRescueGameOverCutsceneActive() const {
        return state_ == GameState::GameOver && gameMode_ == GameMode::Rescue;
    }
    bool isEndCutsceneActive() const {
        return isCapturePickupCutsceneActive() || isRescueGameOverCutsceneActive();
    }
    bool isGameOverCaptureCutsceneActive() const {
        return isCapturePickupCutsceneActive();
    }

    // Estados visuais e AABBs desacoplados do controlador (para Renderer e depuracao F3)
    DogRenderState dogRenderState() const;
    OwnerRenderState ownerRenderState() const;
    AABB dogBounds() const;
    AABB ownerBounds() const;
    AABB playerProxyBounds() const { return player_.bounds(); }
    AABB ownerProxyBounds() const { return ownerBounds(); }
    DebugHudSnapshot hudSnapshot() const;

private:
    void resetMatchEntities(std::uint32_t seed);
    void fixedUpdateEscape(float dt);
    void fixedUpdateRescue(float dt);
    void updateSuperScentPull(float dt);
    void updateObstacleClearancesAndCombo(
        const Vec3& prevPos,
        const Vec3& currPos,
        bool wasGrounded,
        std::uint64_t prevSurfaceId,
        SurfaceType prevSurfaceType
    );
    void updateWorldEvents(float dt);
    void updateOnboarding(float dt);
    void advanceOnboardingOnAction(OnboardingStep requiredStep);
    void syncProgressionFrame();
    RunProgressSummary buildRunProgressSummary(bool runEnded, bool wonRescue) const;
    void triggerGameOver(GameOverReason reason);
    void triggerVictory();
    void setRescueFeedback(const char* text);
    void saveDirtyRecords();

    GameMode gameMode_;
    GameState state_;
    GameOverReason gameOverReason_;
    bool isNewRecord_;
    int highScoreAtRunStart_;
    bool hadRescueRecordAtRunStart_;
    float rescueBestTimeAtRunStart_;

    MenuScreen menuScreen_;
    int menuSelectedOption_;
    int lastMainSecondaryOption_;
    int modeSelectedOption_;
    int instructionsTab_;
    bool characterSelectFromMain_;
    bool exitConfirmationOpen_;

    DogCatalog dogCatalog_;
    DogBreed selectedDogBreed_;
    OwnerCatalog ownerCatalog_;
    OwnerAvatar selectedOwnerAvatar_;
    int characterSelectFocus_;

    FixedTimestep timestep_;
    Player player_;
    OwnerAI owner_;
    DogAI dogAI_;
    World world_;
    CollisionSystem collision_;
    CollisionFrameResult lastCollisionResult_;
    ComboSystem combo_;
    GameplayEventLog eventLog_;
    SoundEventQueue soundEvents_;
    ParticleSystem particles_;
    ProgressionSystem progression_;
    Camera camera_;
    HighScore highScore_;
    RescueRecord rescueRecord_;
    RenderDebugOptions renderOptions_;

    std::uint32_t worldSeed_;
    float distanceTraveled_;
    float matchElapsedTime_;
    int biscuitsCollected_;
    int treatsCollectedTotal_;
    int treatsUsedTotal_;
    int favoriteToysUsedTotal_;
    int dogCallsTotal_;
    int powerUpsCollectedTotal_;
    int destroyedObjectsTotal_;
    int nextMilestoneMeters_;
    int totalCollisions_;
    float biscuitAnimTime_;
    float gameOverAnimTime_;
    float introAnimTime_;
    bool introAttentionBarkTriggered_;
    bool introChaseBarkTriggered_;
    float audioVolume_;
    bool audioMuted_;
    float smoothedFps_;
    float rescueFeedbackTimer_;
    std::string rescueFeedbackMessage_;

    // Estado de onboarding guiado
    bool onboardingActive_;
    bool tutorialReplayRequested_;
    OnboardingStep onboardingStep_;
    float onboardingSpeedScale_;
    float onboardingRampTimer_;
    float onboardingStepTimer_;

    // Rastreamento de desvio em trajetoria e eventos de mundo
    int laneBeforeRecentSwitch_;
    float recentLaneSwitchZ_;
    bool hasRecentLaneSwitch_;
    bool wasSuperJumpAir_;
    std::uint64_t lastGroundedElevatedSurfaceId_;
    WorldEventType activeWorldEvent_;
    float worldEventTimer_;
    float worldEventBannerTimer_;
    float shieldSmokeTimer_;
    char worldEventBannerText_[64];
    float nextWorldEventDistance_;
    int worldEventCycleCount_;
};

} // namespace paw
