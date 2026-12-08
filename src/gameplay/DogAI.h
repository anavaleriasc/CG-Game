#pragma once

#include <array>
#include <cstdint>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/LaneNavigation.h"
#include "gameplay/Player.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {

class DogAI {
public:
    DogAI();

    void reset(float initialOwnerZ = 0.0f);

    // Atualiza percepcao, FSM (RUNNING, AVOIDING, ESCAPING, ATTRACTED, CAUGHT),
    // fisica independente e recuperacao propria de colisoes do cachorro no Modo Resgate.
    void update(
        float dt,
        const Player& ownerPlayer,
        World& world,
        float difficultyFactor,
        float onboardingSpeedScale = 1.0f,
        bool onboardingSoftCap = false
    );

    // Ativa o estado ATTRACTED apos utilizacao valida de um petisco pela tutora.
    // Retorna false se ja estiver atraido ou capturado (impede acumulacao simultanea).
    bool applyTreatAttraction(float durationSeconds = config::kRescueTreatAttractDuration);

    // Ativa atracao mais forte/longa do Brinquedo Favorito [T] (nao acumula multiplicativamente com petisco).
    bool applyFavoriteToyAttraction(
        float durationSeconds = config::kRescueToyAttractDuration,
        int ownerLane = 0
    );

    // Aplica breve hesitacao quando chamado pelo nome [Q], mantendo desvio de obstaculos.
    bool applyNameCallHesitation(float durationSeconds = config::kRescueCallHesitateDuration);

    // Acionado exclusivamente quando a captura manual da tutora e validada.
    void markCaught();

    // Utilitario para testes controlados posicionarem o cachorro em cenarios especificos.
    void setPositionAndSpeedForTest(const Vec3& pos, float speed);

    // Consultas somente leitura
    const Vec3& position() const { return position_; }
    const Vec3& previousPosition() const { return previousPosition_; }
    float longitudinalSpeed() const { return longitudinalSpeed_; }
    float verticalVelocity() const { return verticalVelocity_; }
    bool isGrounded() const { return grounded_; }
    bool isBoostedJumping() const { return !grounded_ && boostedJump_; }
    const SurfaceContact& surfaceContact() const { return surfaceContact_; }
    std::uint64_t supportSurfaceId() const { return surfaceContact_.surfaceId; }
    SurfaceType supportSurfaceType() const { return surfaceContact_.surfaceType; }
    float supportHeight() const { return surfaceContact_.supportHeight; }
    float supportSlopeDegrees() const { return surfaceContact_.slopeAngleRadians * kRadToDeg; }
    int currentLane() const { return currentLane_; }
    int targetLane() const { return targetLane_; }
    DogState state() const { return state_; }

    bool isAttracted() const { return attractedTimer_ > 0.0f || favoriteToyTimer_ > 0.0f; }
    float attractedTimeRemaining() const {
        return (favoriteToyTimer_ > attractedTimer_) ? favoriteToyTimer_ : attractedTimer_;
    }
    bool isFavoriteToyAttracted() const { return favoriteToyTimer_ > 0.0f; }
    bool isCalledHesitating() const { return callHesitateTimer_ > 0.0f; }
    float callHesitateTimeRemaining() const { return callHesitateTimer_; }
    bool isEscapingBurstActive() const { return escapeTimer_ > 0.0f; }
    float escapeTimeRemaining() const { return escapeTimer_; }
    float escapeCooldownRemaining() const { return escapeCooldownTimer_; }
    bool isRecoveringFromCollision() const { return collisionRecoverTimer_ > 0.0f; }
    float collisionRecoverTimeRemaining() const { return collisionRecoverTimer_; }

    float perceptionHorizon() const { return lastPerceptionHorizon_; }
    float lateralVelocity() const { return lateralVelocity_; }
    float leanDegrees() const { return leanDegrees_; }
    float yawDegrees() const { return yawDegrees_; }
    float headYawDegrees() const { return headYawDegrees_; }
    float animPhase() const { return animPhase_; }
    float tailPhase() const { return tailPhase_; }

    bool hasDetectedObstacle() const { return hasDetectedObstacle_; }
    std::uint64_t detectedObstacleId() const { return detectedObstacleId_; }
    ObstacleType detectedObstacleType() const { return detectedObstacleType_; }
    float detectedObstacleDistance() const { return detectedObstacleDistance_; }

    int collisionCount() const { return collisionCount_; }
    int laneChangeCount() const { return laneChangeCount_; }
    int narrowPassageUses() const { return narrowPassageUses_; }

    AABB bounds() const;
    ProxyEntityState proxySnapshot() const;

private:
    float computePerceptionHorizon() const;
    int selectBestLane(
        const std::array<nav::LaneObstacleAssessment, 3>& assessments,
        int ownerLane,
        bool preferNarrowGate,
        bool evadeOwnerLane,
        bool emergencyAvoid
    ) const;
    float computeDesiredSpeed(
        float difficultyFactor,
        float chaseDistance,
        float ownerSpeed,
        float onboardingSpeedScale
    ) const;

    void beginLaneTransition(int newTargetLane, float durationSeconds = config::kDogLaneSwitchDuration);
    void updateLateralMovement(float dt, bool allowOrganicWeave);
    void updateVerticalPhysics(float dt, const World& world);
    bool checkOwnObstacleCollision(const AABB& prevBounds, const AABB& currBounds, World& world);

    Vec3 position_;
    Vec3 previousPosition_;
    float longitudinalSpeed_;
    float verticalVelocity_;
    bool grounded_;
    bool boostedJump_;
    SurfaceContact surfaceContact_;

    int currentLane_;
    int targetLane_;
    float laneStartX_;
    float laneTargetX_;
    float laneTransitionElapsed_;
    float laneTransitionDuration_;
    float lateralVelocity_;
    float leanDegrees_;
    float yawDegrees_;
    float headYawDegrees_;
    float organicPhase_;
    float organicWeaveBlend_;

    DogState state_;
    float attractedTimer_;
    float favoriteToyTimer_;
    int toyPreferredLane_;
    float callHesitateTimer_;
    float escapeTimer_;
    float escapeCooldownTimer_;
    float collisionRecoverTimer_;
    float reactionTimer_;
    float laneCommitTimer_;
    float lastPerceptionHorizon_;
    float animPhase_;
    float tailPhase_;

    bool hasDetectedObstacle_;
    std::uint64_t detectedObstacleId_;
    ObstacleType detectedObstacleType_;
    float detectedObstacleDistance_;

    int collisionCount_;
    int laneChangeCount_;
    int narrowPassageUses_;
};

} // namespace paw
