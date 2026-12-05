#pragma once

#include <cstdint>

#include "core/DogCatalog.h"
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
    Playing,
    Paused,
    GameOver,
    Victory
};

enum class MenuScreen {
    Main,
    ModeSelect,
    DogSelect,
    Instructions,
    Records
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
    NarrowPassage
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
    DogGatePassage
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
    float verticalVelocity;
    float leanDegrees;
    float animPhase;
    float tailPhase;
    bool grounded;
    bool ducking;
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

    DogRenderState()
        : breed(DogBreed::Poodle),
          primaryColor(0.95f, 0.90f, 0.80f),
          secondaryColor(0.86f, 0.77f, 0.64f),
          accentColor(0.98f, 0.95f, 0.89f),
          collarColor(0.14f, 0.78f, 0.80f),
          modelScale(1.0f, 1.0f, 1.0f),
          modelRotationDeg(0.0f, 0.0f, 0.0f),
          position(0.0f, 0.0f, 0.0f),
          verticalVelocity(0.0f),
          leanDegrees(0.0f),
          animPhase(0.0f),
          tailPhase(0.0f),
          grounded(true),
          ducking(false),
          recovering(false),
          penaltyTimer(0.0f),
          vulnerable(false),
          vulnerabilityTimer(0.0f),
          recoveryFeedbackTimer(0.0f),
          mischiefActive(false),
          attracted(false),
          attractedTimer(0.0f),
          escaping(false),
          caught(false) {}
};

struct OwnerRenderState {
    Vec3 position;
    float verticalVelocity;
    float leanDegrees;
    float animPhase;
    bool grounded;
    bool sliding;
    bool recovering;
    float recoverTimer;
    bool vulnerable;
    float vulnerabilityTimer;
    float recoveryFeedbackTimer;
    bool approaching;
    bool capturing;
    bool celebrating;

    OwnerRenderState()
        : position(0.0f, 0.0f, 0.0f),
          verticalVelocity(0.0f),
          leanDegrees(0.0f),
          animPhase(0.0f),
          grounded(true),
          sliding(false),
          recovering(false),
          recoverTimer(0.0f),
          vulnerable(false),
          vulnerabilityTimer(0.0f),
          recoveryFeedbackTimer(0.0f),
          approaching(false),
          capturing(false),
          celebrating(false) {}
};

struct DebugHudSnapshot {
    GameMode gameMode;
    CharacterType controlledCharacter;
    GameState gameState;
    GameOverReason gameOverReason;
    bool isNewRecord;
    MenuScreen menuScreen;
    bool showMenuInstructions;
    int menuSelectedOption;     // 0 = Jogar, 1 = Instrucoes, 2 = Recordes, 3 = Sair
    int modeSelectedOption;     // 0 = Modo Fuga, 1 = Modo Resgate

    // Metadados do cachorro selecionado no catalogo (estritamente cosmetico)
    DogBreed selectedDogBreed;
    int selectedDogIndex;       // Indice 0-based nas racas selecionaveis
    int selectableDogCount;
    char selectedDogName[48];
    char selectedDogDescription[128];
    char selectedDogModelPath[96];

    RenderDebugOptions renderOptions;
    CameraMode cameraMode;
    float fps;

    // Estado da entidade controlada pelo jogador (Cachorro em Escape, Tutora em Rescue)
    Vec3 playerPosition;
    float playerSpeed;
    int playerLane;
    int playerTargetLane;
    bool playerGrounded;
    bool playerDucking;
    bool playerRecovering;
    float penaltyTimeRemaining;
    bool playerVulnerable;
    float vulnerabilityTimeRemaining;
    float recoveryFeedbackTimer;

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
    int totalCollisions;
    bool ownerOutsideActiveWorld;

    DebugHudSnapshot()
        : gameMode(GameMode::Escape),
          controlledCharacter(CharacterType::Dog),
          gameState(GameState::Menu),
          gameOverReason(GameOverReason::None),
          isNewRecord(false),
          menuScreen(MenuScreen::Main),
          showMenuInstructions(false),
          menuSelectedOption(0),
          modeSelectedOption(0),
          selectedDogBreed(DogBreed::Poodle),
          selectedDogIndex(0),
          selectableDogCount(1),
          renderOptions(),
          cameraMode(CameraMode::ThirdPerson),
          fps(0.0f),
          playerPosition(0.0f, 0.0f, 0.0f),
          playerSpeed(0.0f),
          playerLane(0),
          playerTargetLane(0),
          playerGrounded(true),
          playerDucking(false),
          playerRecovering(false),
          penaltyTimeRemaining(0.0f),
          playerVulnerable(false),
          vulnerabilityTimeRemaining(0.0f),
          recoveryFeedbackTimer(0.0f),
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
          totalCollisions(0),
          ownerOutsideActiveWorld(false) {
        selectedDogName[0] = '\0';
        selectedDogDescription[0] = '\0';
        selectedDogModelPath[0] = '\0';
        rescueFeedbackMessage[0] = '\0';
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
        case GameState::Menu:     return "Menu";
        case GameState::Playing:  return "Playing";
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
        default:                             return "UNKNOWN";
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
        case GameOverReason::OwnerCapture:           return "Capturado pela tutora";
        case GameOverReason::DogEscaped:             return "O cachorro escapou!";
        default:                                     return "Desconhecido";
    }
}

inline CollisionSeverity classifyObstacleSeverity(
    ObstacleType type,
    CharacterType character = CharacterType::Dog
) {
    switch (type) {
        case ObstacleType::HighBlocking:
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
