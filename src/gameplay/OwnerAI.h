#pragma once

#include <array>
#include <cstdint>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/Player.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {

struct OwnerLaneAssessment {
    bool blocked;
    float clearanceDistance;
    std::uint64_t nearestObstacleId;
    ObstacleType nearestObstacleType;
    bool hasAccessibleRamp;
    float rampDistance;
    float rampEndHeight;
    bool hasSameHeightPlatform;
    bool impliesDropOff;

    OwnerLaneAssessment()
        : blocked(false),
          clearanceDistance(1000.0f),
          nearestObstacleId(0),
          nearestObstacleType(ObstacleType::LowJumpable),
          hasAccessibleRamp(false),
          rampDistance(1000.0f),
          rampEndHeight(0.0f),
          hasSameHeightPlatform(false),
          impliesDropOff(false) {}
};

class OwnerAI {
public:
    OwnerAI();

    void reset(float initialPlayerZ = 0.0f);

    // Atualiza percepcao, transicoes da FSM, movimento fisico independente,
    // colisoes da propria tutora contra o World e verificacao espacial de captura.
    // Retorna true se a tutora efetuou CAPTURE neste passo.
    bool update(
        float dt,
        const Player& player,
        World& world,
        float progressiveBaseSpeed,
        bool onboardingSoftCap = false
    );

    // Utilitario para testes unitarios posicionarem a tutora em cenarios especificos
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
    OwnerState state() const { return state_; }

    float recoverTimeRemaining() const { return recoverTimer_; }
    float perceptionHorizon() const { return lastPerceptionHorizon_; }
    float leanDegrees() const { return leanDegrees_; }
    float animPhase() const { return animPhase_; }
    float captureLungeProgress() const { return captureLungeProgress_; }

    bool hasDetectedObstacle() const { return hasDetectedObstacle_; }
    std::uint64_t detectedObstacleId() const { return detectedObstacleId_; }
    ObstacleType detectedObstacleType() const { return detectedObstacleType_; }
    float detectedObstacleDistance() const { return detectedObstacleDistance_; }

    int collisionCount() const { return collisionCount_; }
    int laneChangeCount() const { return laneChangeCount_; }

    AABB bounds() const;
    bool isWithinCaptureEnvelope(const Player& player) const;
    ProxyEntityState proxySnapshot() const;

private:
    float computePerceptionHorizon() const;
    void evaluateLanes(
        const World& world,
        float horizon,
        std::array<OwnerLaneAssessment, 3>& outAssessments
    ) const;
    int selectBestSafeLane(
        const std::array<OwnerLaneAssessment, 3>& assessments,
        int playerTargetLane,
        float playerY,
        bool emergencyAvoid
    ) const;
    float computeDesiredSpeed(
        OwnerState activeState,
        const Player& player,
        float progressiveBaseSpeed,
        float chaseDistance
    ) const;

    void beginLaneTransition(int newTargetLane);
    void updateLateralMovement(float dt);
    void updateVerticalPhysics(float dt, const World& world);
    bool checkOwnObstacleCollision(const AABB& prevBounds, const AABB& currBounds, World& world);
    bool checkCaptureCondition(const Player& player, float prevOwnerZ, const World* world = nullptr) const;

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

    OwnerState state_;
    float recoverTimer_;
    float reactionTimer_;
    float laneCommitTimer_;
    float lastPerceptionHorizon_;
    float animPhase_;
    float captureLungeProgress_;

    bool hasDetectedObstacle_;
    std::uint64_t detectedObstacleId_;
    ObstacleType detectedObstacleType_;
    float detectedObstacleDistance_;

    int collisionCount_;
    int laneChangeCount_;
};

} // namespace paw
