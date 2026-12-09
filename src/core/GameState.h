#pragma once

#include <cstdint>

#include "core/DogCatalog.h"
#include "core/OwnerCatalog.h"
#include "math/MathTypes.h"

namespace paw {

enum class GameMode {
    Escape, // Modo Fuga: jogador controla o cachorro, IA controla a tutora
    Rescue  // Modo Resgate: jogador controla a tutora, IA controla o cachorro
};

enum class CharacterType {
    Dog,
    Owner
};

enum class GameState {
    Menu,
    IntroCutscene,
    Playing,
    Paused,
    GameOver,
    Victory
};

enum class MenuScreen {
    Main,
    ModeSelect,
    CharacterSelect,
    DogSelect = CharacterSelect,
    Instructions,
    Skills,
    Records,
    Achievements
};

enum class OnboardingStep : int {
    None = 0,
    MoveLanes = 1,
    Jump = 2,
    DuckOrSlide = 3,
    ModeAbility = 4,
    Completed = 5
};

enum class PowerUpType : int {
    ProtectiveCollar = 0,
    SuperJumpBoots = 1,
    SuperScent = 2,
    FavoriteToy = 3
};

enum class DynamicPropType : int {
    LeafPile = 0,
    MudPuddle = 1,
    WaterSprinkler = 2,
    RollingBall = 3,
    TimedGate = 4
};

enum class SegmentRouteProfile : int {
    Safe = 0,
    Elevated = 1,
    Risky = 2
};

enum class WorldEventType : int {
    None = 0,
    CookieFestival = 1,
    MovingDay = 2
};

enum class CameraMode {
    ThirdPerson,
    SideChase,
    HighOverview
};

enum class ObstacleType {
    LowJumpable,
    HighBlocking,
    OverheadDuckable,
    NarrowPassage,
    WalkableVehicle,
    HighWall
};

enum class ObstacleVisualStyle {
    Cone,
    SmallCrate,
    LowFence,
    ParkedCar,
    LargeTrashBin,
    HighBarrier,
    OverheadBarrier,
    GardenBench,
    DogGatePassage,
    ParkedTruck,
    ParkedVan,
    LoadingTrailer,
    ConstructionPlatform,
    BrickWall,
    HighWoodFence,
    ConstructionHoarding,
    CardboardBox,
    InteractiveTrashBin
};

enum class JumpOrigin {
    None,
    Normal,
    SuperJump,
    Trampoline
};

enum class SurfaceType {
    Ground,
    FlatPlatform,
    Ramp
};

enum class ContactType {
    None,
    Support,
    Landing,
    TrampolineLaunch,
    FrontalCollision,
    RearCollision,
    LateralCollision,
    UndersideCollision,
    RampBodyCollision,
    ConventionalObstacle
};

enum class VerticalPatternType {
    Conventional,
    IsolatedTruck,
    TruckWithRamp,
    ConsecutiveVehicles,
    AdjacentPlatforms,
    MultiHeightProgression,
    MixedVertical,
    DebugVerticalCourse,
    TrampolineIntro,
    TrampolineRewardArc,
    TrampolineToTruck,
    TrampolineWallToPlatform,
    TrampolineRouteChoice,
    TrampolineElevated,
    DebugTrampolineCourse
};

enum class CollisionSeverity {
    None,
    Minor,
    Major
};

enum class GameOverReason {
    None,
    MajorCollision,
    RepeatedMinorCollision,
    OwnerCapture,
    DogEscaped
};

enum class OwnerState {
    Chase,
    Avoid,
    Approach,
    Recover,
    Capture
};

enum class DogState {
    Running,
    Avoiding,
    Escaping,
    Attracted,
    Caught
};

struct RenderDebugOptions {
    bool lightingEnabled;
    bool smoothShading;
    bool debugOverlay;
    bool fogEnabled;

    RenderDebugOptions()
        : lightingEnabled(true),
          smoothShading(true),
          debugOverlay(false),
          fogEnabled(true) {}
};

// Snapshot compativel de entidade (usado pelos testes legados e diagnostico)
struct ProxyEntityState {
    Vec3 position;
    float speed;
    float animPhase;
    int lane;

    ProxyEntityState()
        : position(0.0f, 0.0f, 0.0f),
          speed(0.0f),
          animPhase(0.0f),
          lane(0) {}
};

// Estados visuais desacoplados do controlador (Player vs IA), garantindo que
// cada personagem use sempre sua representacao grafica propria nos dois modos.
struct DogRenderState {
    DogBreed breed;
    Vec3 primaryColor;
    Vec3 secondaryColor;
    Vec3 accentColor;
    Vec3 collarColor;
    Vec3 modelScale;
    Vec3 modelRotationDeg;

    Vec3 position;
    float supportShadowY;
    float slopeDegrees;
    float verticalVelocity;
    float leanDegrees;
    float yawDegrees;
    float headYawDegrees;
    float animPhase;
    float tailPhase;
    bool grounded;
    bool ducking;
    float slideBlend;
    float slideElapsed;
    bool recovering;
    float penaltyTimer;
    bool vulnerable;
    float vulnerabilityTimer;
    float recoveryFeedbackTimer;
    bool mischiefActive;
    bool attracted;
    float attractedTimer;
    bool escaping;
    bool caught;
    bool heldByOwner;
    float heldYawDegrees;
    float heldRollDegrees;
    bool dizzyActive;
    float dizzyPhase;
    float stunnedRollDegrees;
    bool boostedJump;
    float timeSinceLaunch;
    float landingImpactTimer;
    bool leashVisible;
    Vec3 leashCollarWorld;
    float introPitchDegrees;
    bool protectiveCollarActive;
    float protectiveCollarTimer;
    bool superJumpActive;
    float superJumpTimer;
    bool superScentActive;
    float superScentTimer;
    float shieldBreakTimer;
    bool favoriteToyAttracted;
    bool calledHesitating;

    DogRenderState()
        : breed(DogBreed::Poodle),
          primaryColor(0.95f, 0.90f, 0.80f),
          secondaryColor(0.86f, 0.77f, 0.64f),
          accentColor(0.98f, 0.95f, 0.89f),
          collarColor(0.14f, 0.78f, 0.80f),
          modelScale(1.0f, 1.0f, 1.0f),
          modelRotationDeg(0.0f, 0.0f, 0.0f),
          position(0.0f, 0.0f, 0.0f),
          supportShadowY(0.0f),
          slopeDegrees(0.0f),
          verticalVelocity(0.0f),
          leanDegrees(0.0f),
          yawDegrees(0.0f),
          headYawDegrees(0.0f),
          animPhase(0.0f),
          tailPhase(0.0f),
          grounded(true),
          ducking(false),
          slideBlend(0.0f),
          slideElapsed(0.0f),
          recovering(false),
          penaltyTimer(0.0f),
          vulnerable(false),
          vulnerabilityTimer(0.0f),
          recoveryFeedbackTimer(0.0f),
          mischiefActive(false),
          attracted(false),
          attractedTimer(0.0f),
          escaping(false),
          caught(false),
          heldByOwner(false),
          heldYawDegrees(0.0f),
          heldRollDegrees(0.0f),
          dizzyActive(false),
          dizzyPhase(0.0f),
          stunnedRollDegrees(0.0f),
          boostedJump(false),
          timeSinceLaunch(0.0f),
          landingImpactTimer(0.0f),
          leashVisible(false),
          leashCollarWorld(0.0f, 0.0f, 0.0f),
          introPitchDegrees(0.0f),
          protectiveCollarActive(false),
          protectiveCollarTimer(0.0f),
          superJumpActive(false),
          superJumpTimer(0.0f),
          superScentActive(false),
          superScentTimer(0.0f),
          shieldBreakTimer(0.0f),
          favoriteToyAttracted(false),
          calledHesitating(false) {}
};

struct OwnerRenderState {
    OwnerAvatar avatar;
    OwnerHairStyle hairStyle;
    Vec3 skinColor;
    Vec3 hairColor;
    Vec3 topColor;
    Vec3 pantsColor;
    Vec3 shoeColor;

    Vec3 position;
    float supportShadowY;
    float slopeDegrees;
    float verticalVelocity;
    float leanDegrees;
    float yawDegrees;
    float headYawDegrees;
    float animPhase;
    bool grounded;
    bool sliding;
    float slideBlend;
    float slideElapsed;
    bool recovering;
    float recoverTimer;
    bool vulnerable;
    float vulnerabilityTimer;
    float recoveryFeedbackTimer;
    bool approaching;
    bool capturing;
    bool celebrating;
    bool pickupAnimActive;
    float pickupCrouchY;
    float pickupBendDegrees;
    float pickupArmPitch;
    float pickupArmHug;
    float pickupSwayDegrees;
    bool defeatAnimActive;
    bool defeatSeated;
    float defeatSitBlend;
    float defeatBendDegrees;
    float defeatArmPitch;
    float defeatArmSpread;
    float defeatElbowFlex;
    float defeatHeadYaw;
    float defeatHeadPitch;
    bool dizzyActive;
    float dizzyPhase;
    bool boostedJump;
    float timeSinceLaunch;
    float landingImpactTimer;
    bool introWalkAnimActive;
    bool leashVisible;
    Vec3 leashHandWorld;
    float introBendDegrees;
    float introRightArmPitch;
    float introRightArmSpread;
    float introRightElbowFlex;
    float introLeftArmPitch;
    float introLeftArmSpread;
    float introLeftElbowFlex;
    float introHeadYaw;
    float introHeadPitch;

    OwnerRenderState()
        : avatar(OwnerAvatar::Clara),
          hairStyle(OwnerHairStyle::HighBun),
          skinColor(0.96f, 0.80f, 0.68f),
          hairColor(0.30f, 0.18f, 0.12f),
          topColor(0.90f, 0.46f, 0.38f),
          pantsColor(0.24f, 0.38f, 0.62f),
          shoeColor(0.95f, 0.94f, 0.90f),
          position(0.0f, 0.0f, 0.0f),
          supportShadowY(0.0f),
          slopeDegrees(0.0f),
          verticalVelocity(0.0f),
          leanDegrees(0.0f),
          yawDegrees(0.0f),
          headYawDegrees(0.0f),
          animPhase(0.0f),
          grounded(true),
          sliding(false),
          slideBlend(0.0f),
          slideElapsed(0.0f),
          recovering(false),
          recoverTimer(0.0f),
          vulnerable(false),
          vulnerabilityTimer(0.0f),
          recoveryFeedbackTimer(0.0f),
          approaching(false),
          capturing(false),
          celebrating(false),
          pickupAnimActive(false),
          pickupCrouchY(0.0f),
          pickupBendDegrees(0.0f),
          pickupArmPitch(0.0f),
          pickupArmHug(0.0f),
          pickupSwayDegrees(0.0f),
          defeatAnimActive(false),
          defeatSeated(false),
          defeatSitBlend(0.0f),
          defeatBendDegrees(0.0f),
          defeatArmPitch(0.0f),
          defeatArmSpread(0.0f),
          defeatElbowFlex(0.0f),
          defeatHeadYaw(0.0f),
          defeatHeadPitch(0.0f),
          dizzyActive(false),
          dizzyPhase(0.0f),
          boostedJump(false),
          timeSinceLaunch(0.0f),
          landingImpactTimer(0.0f),
          introWalkAnimActive(false),
          leashVisible(false),
          leashHandWorld(0.0f, 0.0f, 0.0f),
          introBendDegrees(-6.0f),
          introRightArmPitch(0.0f),
          introRightArmSpread(0.0f),
          introRightElbowFlex(14.0f),
          introLeftArmPitch(0.0f),
          introLeftArmSpread(0.0f),
          introLeftElbowFlex(14.0f),
          introHeadYaw(0.0f),
          introHeadPitch(0.0f) {}
};

struct IntroStimulusRenderState {
    bool visible;
    Vec3 position;
    float yawDegrees;
    float wingPhase;

    IntroStimulusRenderState()
        : visible(false),
          position(0.0f, 0.0f, 0.0f),
          yawDegrees(0.0f),
          wingPhase(0.0f) {}
};

struct HudMissionSummary {
    char title[48];
    char description[80];
    int progress;
    int target;
    bool completed;

    HudMissionSummary() : progress(0), target(1), completed(false) {
        title[0] = '\0';
        description[0] = '\0';
    }
};

struct HudAchievementSummary {
    char title[40];
    char description[80];
    int progress;
    int target;
    bool unlocked;

    HudAchievementSummary() : progress(0), target(1), unlocked(false) {
        title[0] = '\0';
        description[0] = '\0';
    }
};

struct DebugHudSnapshot {
    GameMode gameMode;
    CharacterType controlledCharacter;
    GameState gameState;
    GameOverReason gameOverReason;
    bool isNewRecord;
    float gameOverAnimTime;
    bool gameOverCaptureCutsceneActive;
    float introAnimTime;
    bool introCutsceneActive;
    MenuScreen menuScreen;
    bool exitConfirmationOpen;
    bool characterSelectFromMain;
    bool showMenuInstructions;
    int menuSelectedOption;     // 0 = Jogar; 1-5 = paginas internas; 6 = Sair
    int modeSelectedOption;     // 0 = Modo Fuga, 1 = Modo Resgate
    int instructionsTab;        // 0 = Controles/Pista, 1 = Fuga/Power-ups, 2 = Resgate/Habilidades

    // Onboarding guiado
    bool onboardingActive;
    OnboardingStep onboardingStep;
    float onboardingSpeedScale;
    bool onboardingAlreadyCompletedForMode;

    // Power-ups, Combos, Eventos e Missoes/Conquistas
    bool protectiveCollarActive;
    float protectiveCollarRemaining;
    bool superJumpActive;
    float superJumpRemaining;
    bool superScentActive;
    float superScentRemaining;
    float mudSlowRemaining;
    float sprinklerSlowRemaining;
    float shieldClearRemaining;
    float shieldSmokeIntensity;

    int comboCount;
    int comboMultiplier;
    int maxComboCount;
    int maxComboMultiplier;
    float comboTimeRemaining;
    float comboBannerTimer;
    char comboBannerText[48];

    int favoriteToyInventory;
    int favoriteToyMaxInventory;
    float favoriteToyCooldownRemaining;
    float callDogCooldownRemaining;
    bool dogWithinCallRange;
    bool dogCalledHesitating;
    float dogCalledTimer;

    WorldEventType activeWorldEvent;
    float worldEventTimeRemaining;
    float worldEventBannerTimer;
    char worldEventBannerText[64];

    int activeMissionCount;
    HudMissionSummary missions[3];
    int completedMissionsInRun;
    float missionToastTimer;
    char missionToastText[96];

    int achievementCount;
    int unlockedAchievementCount;
    HudAchievementSummary achievements[8];

    // Metadados do cachorro selecionado no catalogo (estritamente cosmetico)
    DogBreed selectedDogBreed;
    DogGender selectedDogGender;
    int selectedDogIndex;       // Indice 0-based nas racas selecionaveis
    int selectableDogCount;
    char selectedDogName[48];
    char selectedDogBreedName[32];
    char selectedDogDescription[128];
    char selectedDogModelPath[96];

    // Metadados do avatar da tutora selecionado no catalogo (estritamente cosmetico)
    OwnerAvatar selectedOwnerAvatar;
    int selectedOwnerIndex;
    int selectableOwnerCount;
    char selectedOwnerName[48];
    char selectedOwnerStyle[48];
    char selectedOwnerDescription[128];
    int characterSelectFocus;   // 0 = Cachorro, 1 = Tutora

    RenderDebugOptions renderOptions;
    CameraMode cameraMode;
    float fps;

    // Estado da entidade controlada pelo jogador (Cachorro em Escape, Tutora em Rescue)
    Vec3 playerPosition;
    float playerSpeed;
    float playerVerticalVelocity;
    int playerLane;
    int playerTargetLane;
    bool playerGrounded;
    bool playerDucking;
    bool playerRecovering;
    float penaltyTimeRemaining;
    bool playerVulnerable;
    float vulnerabilityTimeRemaining;
    float recoveryFeedbackTimer;

    // Estado vertical de sustentacao e contato do jogador (Fases 3.3 e 3.4)
    std::uint64_t playerSurfaceId;
    SurfaceType playerSurfaceType;
    float playerSupportHeight;
    float playerRampSlopeDegrees;
    ContactType playerLastContact;
    JumpOrigin playerJumpOrigin;
    float playerLaunchHeight;
    float playerPredictedApexY;
    float playerAppliedBoostImpulse;
    float playerTimeSinceLaunch;
    std::uint64_t playerLastTrampolineId;
    bool hasNearestWall;
    float nearestWallDistance;

    // Estado vertical da outra entidade (IA ativa)
    float aiHeight;
    float aiVerticalVelocity;
    bool aiGrounded;
    SurfaceType aiSurfaceType;
    float verticalSeparation;

    // Estado da OwnerAI (Modo Fuga)
    Vec3 ownerPosition;
    float ownerSpeed;
    int ownerLane;
    int ownerTargetLane;
    OwnerState ownerState;
    float ownerRecoverTimer;
    bool ownerHasDetectedObstacle;
    ObstacleType ownerDetectedObstacleType;
    float ownerDetectedObstacleDistance;

    // Estado da DogAI (Modo Resgate)
    Vec3 dogAiPosition;
    float dogAiSpeed;
    int dogAiLane;
    int dogAiTargetLane;
    DogState dogAiState;
    float dogAiEscapeTimer;
    float dogAiEscapeCooldown;
    float dogAiAttractedTimer;
    float dogAiRecoverTimer;
    bool dogAiHasDetectedObstacle;
    ObstacleType dogAiDetectedObstacleType;
    float dogAiDetectedObstacleDistance;

    // Relacoes espaciais (sempre: distancia longitudinal > 0 quando cachorro esta a frente da tutora)
    float chaseDistance;
    float lateralDistance;
    bool ownerDangerClose;

    // Modo Fuga: pontuacao, energia e Modo Travessura
    float distanceTraveled;
    int biscuitsCollected;
    int score;
    int highScore;
    float energy;
    float maxEnergy;
    bool mischiefReady;
    bool mischiefActive;
    float mischiefTimeRemaining;
    float difficultyFactor;

    // Modo Resgate: tempo, petiscos, captura, perigo de fuga e recorde de melhor tempo
    float matchElapsedTime;
    int treatInventory;
    int treatMaxInventory;
    int treatsCollectedTotal;
    int treatsUsedTotal;
    float treatCooldownRemaining;
    bool dogWithinTreatRange;
    bool dogAttracted;
    bool canCaptureDog;
    bool captureBlockedByObstacle;
    bool dogEscapeDanger;
    float maxEscapeDistance;
    bool hasRescueRecord;
    float rescueBestTime;
    float rescueFeedbackTimer;
    char rescueFeedbackMessage[96];

    // Mundo e diagnostico
    int activeSegments;
    int recycledSegments;
    int activeObstacles;
    int activeBiscuits;
    int activePlatforms;
    int activeRamps;
    int activeTrampolines;
    int activeHighWalls;
    VerticalPatternType activeVerticalPattern;
    bool verticalDebugCourseEnabled;
    bool trampolineDebugCourseEnabled;
    int totalCollisions;
    bool ownerOutsideActiveWorld;

    // Controle de audio (sincronizado com AudioManager para exibicao na UI)
    bool audioMuted;
    int audioVolumePercent;

    DebugHudSnapshot()
        : gameMode(GameMode::Escape),
          controlledCharacter(CharacterType::Dog),
          gameState(GameState::Menu),
          gameOverReason(GameOverReason::None),
          isNewRecord(false),
          gameOverAnimTime(0.0f),
          gameOverCaptureCutsceneActive(false),
          introAnimTime(0.0f),
          introCutsceneActive(false),
          menuScreen(MenuScreen::Main),
          exitConfirmationOpen(false),
          characterSelectFromMain(false),
          showMenuInstructions(false),
          menuSelectedOption(0),
          modeSelectedOption(0),
          instructionsTab(0),
          onboardingActive(false),
          onboardingStep(OnboardingStep::None),
          onboardingSpeedScale(1.0f),
          onboardingAlreadyCompletedForMode(false),
          protectiveCollarActive(false),
          protectiveCollarRemaining(0.0f),
          superJumpActive(false),
          superJumpRemaining(0.0f),
          superScentActive(false),
          superScentRemaining(0.0f),
          mudSlowRemaining(0.0f),
          sprinklerSlowRemaining(0.0f),
          shieldClearRemaining(0.0f),
          shieldSmokeIntensity(0.0f),
          comboCount(0),
          comboMultiplier(1),
          maxComboCount(0),
          maxComboMultiplier(1),
          comboTimeRemaining(0.0f),
          comboBannerTimer(0.0f),
          favoriteToyInventory(0),
          favoriteToyMaxInventory(2),
          favoriteToyCooldownRemaining(0.0f),
          callDogCooldownRemaining(0.0f),
          dogWithinCallRange(false),
          dogCalledHesitating(false),
          dogCalledTimer(0.0f),
          activeWorldEvent(WorldEventType::None),
          worldEventTimeRemaining(0.0f),
          worldEventBannerTimer(0.0f),
          activeMissionCount(0),
          completedMissionsInRun(0),
          missionToastTimer(0.0f),
          achievementCount(8),
          unlockedAchievementCount(0),
          selectedDogBreed(DogBreed::Poodle),
          selectedDogGender(DogGender::Female),
          selectedDogIndex(0),
          selectableDogCount(1),
          selectedOwnerAvatar(OwnerAvatar::Clara),
          selectedOwnerIndex(0),
          selectableOwnerCount(4),
          characterSelectFocus(0),
          renderOptions(),
          cameraMode(CameraMode::ThirdPerson),
          fps(0.0f),
          playerPosition(0.0f, 0.0f, 0.0f),
          playerSpeed(0.0f),
          playerVerticalVelocity(0.0f),
          playerLane(0),
          playerTargetLane(0),
          playerGrounded(true),
          playerDucking(false),
          playerRecovering(false),
          penaltyTimeRemaining(0.0f),
          playerVulnerable(false),
          vulnerabilityTimeRemaining(0.0f),
          recoveryFeedbackTimer(0.0f),
          playerSurfaceId(0),
          playerSurfaceType(SurfaceType::Ground),
          playerSupportHeight(0.0f),
          playerRampSlopeDegrees(0.0f),
          playerLastContact(ContactType::Support),
          playerJumpOrigin(JumpOrigin::None),
          playerLaunchHeight(0.0f),
          playerPredictedApexY(0.0f),
          playerAppliedBoostImpulse(0.0f),
          playerTimeSinceLaunch(0.0f),
          playerLastTrampolineId(0),
          hasNearestWall(false),
          nearestWallDistance(0.0f),
          aiHeight(0.0f),
          aiVerticalVelocity(0.0f),
          aiGrounded(true),
          aiSurfaceType(SurfaceType::Ground),
          verticalSeparation(0.0f),
          ownerPosition(0.0f, 0.0f, 0.0f),
          ownerSpeed(0.0f),
          ownerLane(0),
          ownerTargetLane(0),
          ownerState(OwnerState::Chase),
          ownerRecoverTimer(0.0f),
          ownerHasDetectedObstacle(false),
          ownerDetectedObstacleType(ObstacleType::LowJumpable),
          ownerDetectedObstacleDistance(0.0f),
          dogAiPosition(0.0f, 0.0f, 0.0f),
          dogAiSpeed(0.0f),
          dogAiLane(0),
          dogAiTargetLane(0),
          dogAiState(DogState::Running),
          dogAiEscapeTimer(0.0f),
          dogAiEscapeCooldown(0.0f),
          dogAiAttractedTimer(0.0f),
          dogAiRecoverTimer(0.0f),
          dogAiHasDetectedObstacle(false),
          dogAiDetectedObstacleType(ObstacleType::LowJumpable),
          dogAiDetectedObstacleDistance(0.0f),
          chaseDistance(0.0f),
          lateralDistance(0.0f),
          ownerDangerClose(false),
          distanceTraveled(0.0f),
          biscuitsCollected(0),
          score(0),
          highScore(0),
          energy(0.0f),
          maxEnergy(100.0f),
          mischiefReady(false),
          mischiefActive(false),
          mischiefTimeRemaining(0.0f),
          difficultyFactor(0.0f),
          matchElapsedTime(0.0f),
          treatInventory(0),
          treatMaxInventory(5),
          treatsCollectedTotal(0),
          treatsUsedTotal(0),
          treatCooldownRemaining(0.0f),
          dogWithinTreatRange(false),
          dogAttracted(false),
          canCaptureDog(false),
          captureBlockedByObstacle(false),
          dogEscapeDanger(false),
          maxEscapeDistance(40.0f),
          hasRescueRecord(false),
          rescueBestTime(0.0f),
          rescueFeedbackTimer(0.0f),
          activeSegments(0),
          recycledSegments(0),
          activeObstacles(0),
          activeBiscuits(0),
          activePlatforms(0),
          activeRamps(0),
          activeTrampolines(0),
          activeHighWalls(0),
          activeVerticalPattern(VerticalPatternType::Conventional),
          verticalDebugCourseEnabled(false),
          trampolineDebugCourseEnabled(false),
          totalCollisions(0),
          ownerOutsideActiveWorld(false),
          audioMuted(false),
          audioVolumePercent(80) {
        selectedDogName[0] = '\0';
        selectedDogBreedName[0] = '\0';
        selectedDogDescription[0] = '\0';
        selectedDogModelPath[0] = '\0';
        selectedOwnerName[0] = '\0';
        selectedOwnerStyle[0] = '\0';
        selectedOwnerDescription[0] = '\0';
        rescueFeedbackMessage[0] = '\0';
        comboBannerText[0] = '\0';
        worldEventBannerText[0] = '\0';
        missionToastText[0] = '\0';
    }
};

inline const char* gameModeName(GameMode mode) {
    switch (mode) {
        case GameMode::Escape: return "Modo Fuga";
        case GameMode::Rescue: return "Modo Resgate";
        default:               return "Desconhecido";
    }
}

inline const char* characterTypeName(CharacterType type) {
    switch (type) {
        case CharacterType::Dog:   return "Cachorro";
        case CharacterType::Owner: return "Tutora";
        default:                   return "Desconhecido";
    }
}

inline const char* gameStateName(GameState state) {
    switch (state) {
        case GameState::Menu:          return "Menu";
        case GameState::IntroCutscene: return "IntroCutscene";
        case GameState::Playing:       return "Playing";
        case GameState::Paused:   return "Paused";
        case GameState::GameOver: return "GameOver";
        case GameState::Victory:  return "Victory";
        default:                  return "Unknown";
    }
}

inline const char* cameraModeName(CameraMode mode) {
    switch (mode) {
        case CameraMode::ThirdPerson:  return "3a Pessoa";
        case CameraMode::SideChase:    return "Lateral";
        case CameraMode::HighOverview: return "Longe (Alta)";
        default:                       return "Unknown";
    }
}

inline const char* obstacleTypeName(ObstacleType type) {
    switch (type) {
        case ObstacleType::LowJumpable:      return "LOW_JUMPABLE";
        case ObstacleType::HighBlocking:     return "HIGH_BLOCKING";
        case ObstacleType::OverheadDuckable: return "OVERHEAD_DUCKABLE";
        case ObstacleType::NarrowPassage:    return "NARROW_PASSAGE";
        case ObstacleType::WalkableVehicle:  return "WALKABLE_VEHICLE";
        case ObstacleType::HighWall:         return "HIGH_WALL";
        default:                             return "UNKNOWN";
    }
}

inline const char* jumpOriginName(JumpOrigin origin) {
    switch (origin) {
        case JumpOrigin::None:       return "NONE";
        case JumpOrigin::Normal:     return "NORMAL";
        case JumpOrigin::SuperJump:  return "SUPER_JUMP";
        case JumpOrigin::Trampoline: return "TRAMPOLINE";
        default:                     return "UNKNOWN";
    }
}

inline const char* verticalStateName(bool grounded, float verticalVelocity, JumpOrigin origin) {
    if (grounded) {
        return "Grounded";
    }
    if (origin == JumpOrigin::Trampoline) {
        return (verticalVelocity >= 0.0f) ? "BoostedJump" : "BoostedJump(Fall)";
    }
    if (origin == JumpOrigin::SuperJump) {
        return (verticalVelocity >= 0.0f) ? "SuperJump" : "SuperJump(Fall)";
    }
    if (origin == JumpOrigin::Normal && verticalVelocity >= 0.0f) {
        return "NormalJump";
    }
    return "Falling";
}

inline const char* surfaceTypeName(SurfaceType type) {
    switch (type) {
        case SurfaceType::Ground:       return "GROUND";
        case SurfaceType::FlatPlatform: return "FLAT_PLATFORM";
        case SurfaceType::Ramp:         return "RAMP";
        default:                        return "UNKNOWN";
    }
}

inline const char* contactTypeName(ContactType type) {
    switch (type) {
        case ContactType::None:                 return "NONE";
        case ContactType::Support:              return "SUPPORT";
        case ContactType::Landing:              return "LANDING";
        case ContactType::TrampolineLaunch:     return "TRAMPOLINE_LAUNCH";
        case ContactType::FrontalCollision:     return "FRONTAL_COLLISION";
        case ContactType::RearCollision:        return "REAR_COLLISION";
        case ContactType::LateralCollision:     return "LATERAL_COLLISION";
        case ContactType::UndersideCollision:   return "UNDERSIDE_COLLISION";
        case ContactType::RampBodyCollision:    return "RAMP_BODY_COLLISION";
        case ContactType::ConventionalObstacle: return "CONVENTIONAL_OBSTACLE";
        default:                                return "UNKNOWN";
    }
}

inline const char* verticalPatternName(VerticalPatternType pattern) {
    switch (pattern) {
        case VerticalPatternType::Conventional:             return "CONVENTIONAL";
        case VerticalPatternType::IsolatedTruck:            return "A:ISOLATED_TRUCK";
        case VerticalPatternType::TruckWithRamp:            return "B:TRUCK_WITH_RAMP";
        case VerticalPatternType::ConsecutiveVehicles:      return "C:CONSECUTIVE_VEHICLES";
        case VerticalPatternType::AdjacentPlatforms:        return "D:ADJACENT_PLATFORMS";
        case VerticalPatternType::MultiHeightProgression:   return "E:MULTI_HEIGHT";
        case VerticalPatternType::MixedVertical:            return "F:MIXED_VERTICAL";
        case VerticalPatternType::DebugVerticalCourse:      return "DEBUG_VERTICAL_COURSE";
        case VerticalPatternType::TrampolineIntro:          return "3.4A:TRAMP_INTRO";
        case VerticalPatternType::TrampolineRewardArc:      return "3.4B:TRAMP_ARC";
        case VerticalPatternType::TrampolineToTruck:        return "3.4C:TRAMP_TRUCK";
        case VerticalPatternType::TrampolineWallToPlatform: return "3.4D:TRAMP_WALL_PLAT";
        case VerticalPatternType::TrampolineRouteChoice:    return "3.4E:TRAMP_CHOICE";
        case VerticalPatternType::TrampolineElevated:       return "3.4F:TRAMP_ELEVATED";
        case VerticalPatternType::DebugTrampolineCourse:    return "DEBUG_TRAMPOLINE_COURSE";
        default:                                            return "UNKNOWN";
    }
}

inline const char* ownerStateName(OwnerState state) {
    switch (state) {
        case OwnerState::Chase:    return "CHASE";
        case OwnerState::Avoid:    return "AVOID";
        case OwnerState::Approach: return "APPROACH";
        case OwnerState::Recover:  return "RECOVER";
        case OwnerState::Capture:  return "CAPTURE";
        default:                   return "UNKNOWN";
    }
}

inline const char* dogStateName(DogState state) {
    switch (state) {
        case DogState::Running:   return "RUNNING";
        case DogState::Avoiding:  return "AVOIDING";
        case DogState::Escaping:  return "ESCAPING";
        case DogState::Attracted: return "ATTRACTED";
        case DogState::Caught:    return "CAUGHT";
        default:                  return "UNKNOWN";
    }
}

inline const char* gameOverReasonName(GameOverReason reason) {
    switch (reason) {
        case GameOverReason::None:                   return "Nenhum";
        case GameOverReason::MajorCollision:         return "Colisao grave com obstaculo";
        case GameOverReason::RepeatedMinorCollision: return "Segunda colisao leve na vulnerabilidade";
        case GameOverReason::OwnerCapture:           return "Captura pela tutora";
        case GameOverReason::DogEscaped:             return "Fuga alem do limite";
        default:                                     return "Desconhecido";
    }
}

inline CollisionSeverity classifyObstacleSeverity(
    ObstacleType type,
    CharacterType character = CharacterType::Dog
) {
    switch (type) {
        case ObstacleType::HighBlocking:
        case ObstacleType::WalkableVehicle:
        case ObstacleType::HighWall:
            return CollisionSeverity::Major;
        case ObstacleType::NarrowPassage:
            // Passagem exclusiva do cachorro: estruturalmente incompativel (grave) para a tutora;
            // para o cachorro, o vao inferior e livre e somente bater na viga superior e leve.
            return (character == CharacterType::Owner)
                ? CollisionSeverity::Major
                : CollisionSeverity::Minor;
        case ObstacleType::LowJumpable:
        case ObstacleType::OverheadDuckable:
        default:
            return CollisionSeverity::Minor;
    }
}

} // namespace paw
