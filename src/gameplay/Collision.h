#pragma once

#include <cstdint>
#include <vector>

#include "core/GameState.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {

struct ObstacleCollisionEvent {
    std::uint64_t obstacleId;
    ObstacleType type;
    CollisionSeverity severity;
    AABB obstacleBounds;
    float timeOfImpact;

    ObstacleCollisionEvent()
        : obstacleId(0),
          type(ObstacleType::LowJumpable),
          severity(CollisionSeverity::Minor),
          obstacleBounds(),
          timeOfImpact(0.0f) {}
};

struct CollisionFrameResult {
    std::vector<ObstacleCollisionEvent> enteredObstacles;
    std::vector<std::uint64_t> exitedObstacleIds;
    int activeOverlapCount;
    int biscuitsCollected;
    bool ceilingBlocked;

    CollisionFrameResult()
        : enteredObstacles(),
          exitedObstacleIds(),
          activeOverlapCount(0),
          biscuitsCollected(0),
          ceilingBlocked(false) {}

    void clear() {
        enteredObstacles.clear();
        exitedObstacleIds.clear();
        activeOverlapCount = 0;
        biscuitsCollected = 0;
        ceilingBlocked = false;
    }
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

    // Avalia todas as colisoes do passo fixo: entrada/saida de obstaculos (evitando
    // penalidades duplicadas no mesmo obstaculo), coleta unica de biscoitos e teto.
    void evaluatePlayerStep(
        const AABB& prevPlayerBounds,
        const AABB& currPlayerBounds,
        const AABB& standingPlayerBounds,
        World& world,
        CollisionFrameResult& outResult,
        CharacterType character = CharacterType::Dog,
        float duckHeight = config::kPlayerDuckHeight
    );

    const std::vector<std::uint64_t>& activeObstacleIds() const { return activeObstacleIds_; }

private:
    bool containsId(const std::vector<std::uint64_t>& list, std::uint64_t id) const;

    std::vector<std::uint64_t> activeObstacleIds_;
    std::vector<std::uint64_t> currentOverlaps_;
};

} // namespace paw
