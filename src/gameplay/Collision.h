#pragma once

#include <cstdint>
#include <vector>

#include "core/GameState.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {

struct ObstacleCollisionEvent {
    std::uint64_t obstacleId;
    ObstacleType type;
    ObstacleVisualStyle visualStyle;
    int lane;
    bool destructible;
    bool hasHiddenBiscuit;
    bool fromDynamicProp;
    CollisionSeverity severity;
    ContactType contactType;
    AABB obstacleBounds;
    float timeOfImpact;

    ObstacleCollisionEvent()
        : obstacleId(0),
          type(ObstacleType::LowJumpable),
          visualStyle(ObstacleVisualStyle::Cone),
          lane(0),
          destructible(false),
          hasHiddenBiscuit(false),
          fromDynamicProp(false),
          severity(CollisionSeverity::Minor),
          contactType(ContactType::ConventionalObstacle),
          obstacleBounds(),
          timeOfImpact(0.0f) {}
};

struct CollectedPowerUpEvent {
    std::uint64_t id;
    PowerUpType type;
    Vec3 position;

    CollectedPowerUpEvent()
        : id(0u), type(PowerUpType::ProtectiveCollar), position(0.0f, 0.0f, 0.0f) {}
};

struct CollisionFrameResult {
    std::vector<ObstacleCollisionEvent> enteredObstacles;
    std::vector<std::uint64_t> exitedObstacleIds;
    std::vector<CollectedPowerUpEvent> collectedPowerUps;
    int activeOverlapCount;
    int biscuitsCollected;
    bool ceilingBlocked;
    bool hitUnderside;
    float undersideCeilingY;
    bool hitLateralBounce;
    int lateralBounceLane;
    int lateralBounceDirection;
    float lateralBounceWallX;
    ContactType lastContactType;
    bool hitMudPuddle;
    Vec3 mudPuddlePos;
    bool hitWaterSprinkler;
    Vec3 waterSprinklerPos;
    int leafPilesScattered;
    int leafHiddenBiscuits;
    Vec3 lastLeafPilePos;

    CollisionFrameResult()
        : enteredObstacles(),
          exitedObstacleIds(),
          collectedPowerUps(),
          activeOverlapCount(0),
          biscuitsCollected(0),
          ceilingBlocked(false),
          hitUnderside(false),
          undersideCeilingY(0.0f),
          hitLateralBounce(false),
          lateralBounceLane(0),
          lateralBounceDirection(0),
          lateralBounceWallX(0.0f),
          lastContactType(ContactType::None),
          hitMudPuddle(false),
          mudPuddlePos(0.0f, 0.0f, 0.0f),
          hitWaterSprinkler(false),
          waterSprinklerPos(0.0f, 0.0f, 0.0f),
          leafPilesScattered(0),
          leafHiddenBiscuits(0),
          lastLeafPilePos(0.0f, 0.0f, 0.0f) {}

    void clear() {
        enteredObstacles.clear();
        exitedObstacleIds.clear();
        collectedPowerUps.clear();
        activeOverlapCount = 0;
        biscuitsCollected = 0;
        ceilingBlocked = false;
        hitUnderside = false;
        undersideCeilingY = 0.0f;
        hitLateralBounce = false;
        lateralBounceLane = 0;
        lateralBounceDirection = 0;
        lateralBounceWallX = 0.0f;
        lastContactType = ContactType::None;
        hitMudPuddle = false;
        mudPuddlePos = Vec3(0.0f, 0.0f, 0.0f);
        hitWaterSprinkler = false;
        waterSprinklerPos = Vec3(0.0f, 0.0f, 0.0f);
        leafPilesScattered = 0;
        leafHiddenBiscuits = 0;
        lastLeafPilePos = Vec3(0.0f, 0.0f, 0.0f);
    }
};

enum class TrampolineEntitySlot {
    Player,
    OwnerAI,
    DogAI
};

struct TrampolineLaunchEvent {
    bool launched;
    std::uint64_t trampolineId;
    float launchSurfaceY;
    float boostVelocity;
    Vec3 padCenter;

    TrampolineLaunchEvent()
        : launched(false),
          trampolineId(0),
          launchSurfaceY(0.0f),
          boostVelocity(0.0f),
          padCenter(0.0f, 0.0f, 0.0f) {}
};

// Testes geometricos puros em 3D (X, Y, Z) independentes de OpenGL
bool testAABBOverlap3D(const AABB& a, const AABB& b);

// Teste conservador Swept AABB 3D (movel contra estatico) para prevenir tunneling
// em velocidades elevadas preservando precisao em desvios laterais e saltos.
bool testSweptAABB3D(
    const AABB& prevMoving,
    const AABB& currMoving,
    const AABB& staticBox,
    float* outTimeOfImpact = nullptr
);

// Teste de intersecao de segmento 3D contra AABB (usado para verificar obstrucao
// fisica entre tutora e cachorro na tentativa manual de captura).
bool testSegmentAABB3D(const Vec3& p0, const Vec3& p1, const AABB& box);

class CollisionSystem {
public:
    CollisionSystem();

    void reset();

    // Verifica se alguma geometria suspensa impede o personagem de retornar a altura normal.
    bool isCeilingBlocked(
        const AABB& standingBounds,
        const World& world,
        float duckHeight = config::kPlayerDuckHeight
    ) const;

    // Verifica se algum obstaculo solido bloqueia o alcance fisico de captura entre tutora e cachorro.
    bool hasSolidObstacleBetween(
        const Vec3& ownerPos,
        const Vec3& dogPos,
        const World& world
    ) const;

    // Avalia contato fisico valido com a superficie ativa de trampolins (corrida, aterrissagem
    // ou descida), com trava independente por entidade e bloqueio atraves de obstaculos solidos.
    static bool evaluateTrampolineContact(
        const Vec3& prevPos,
        const Vec3& currPos,
        float verticalVelocity,
        float halfWidth,
        float halfLength,
        float entityHeight,
        TrampolineEntitySlot slot,
        World& world,
        TrampolineLaunchEvent& outEvent
    );

    // Avalia todas as colisoes do passo fixo: entrada/saida de obstaculos (evitando
    // penalidades duplicadas no mesmo obstaculo), coleta unica de biscoitos e teto.
    void evaluatePlayerStep(
        const AABB& prevPlayerBounds,
        const AABB& currPlayerBounds,
        const AABB& standingPlayerBounds,
        World& world,
        CollisionFrameResult& outResult,
        CharacterType character = CharacterType::Dog,
        float duckHeight = config::kPlayerDuckHeight,
        const SurfaceContact& verticalContact = SurfaceContact()
    );

    const std::vector<std::uint64_t>& activeObstacleIds() const { return activeObstacleIds_; }

private:
    bool containsId(const std::vector<std::uint64_t>& list, std::uint64_t id) const;

    std::vector<std::uint64_t> activeObstacleIds_;
    std::vector<std::uint64_t> currentOverlaps_;
};

} // namespace paw
