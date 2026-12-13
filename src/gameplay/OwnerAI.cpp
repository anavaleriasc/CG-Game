#include "gameplay/OwnerAI.h"

#include <cmath>

#include "gameplay/Collision.h"
#include "gameplay/LaneNavigation.h"

namespace paw {

namespace {

int laneToArrayIndex(int lane) {
    return nav::laneToArrayIndex(lane);
}

int worldXToNearestLane(float x) {
    return nav::worldXToNearestLane(x);
}

float smoothstep01(float t) {
    return nav::smoothstep01(t);
}

float moveToward(float current, float target, float maxDelta) {
    return nav::moveToward(current, target, maxDelta);
}

} // namespace

OwnerAI::OwnerAI()
    : position_(0.0f, 0.0f, config::kInitialChaseDistance),
      previousPosition_(0.0f, 0.0f, config::kInitialChaseDistance),
      longitudinalSpeed_(config::kOwnerInitialSpeed),
      verticalVelocity_(0.0f),
      grounded_(true),
      boostedJump_(false),
      surfaceContact_(),
      currentLane_(0),
      targetLane_(0),
      laneStartX_(0.0f),
      laneTargetX_(0.0f),
      laneTransitionElapsed_(0.0f),
      laneTransitionDuration_(0.0f),
      lateralVelocity_(0.0f),
      leanDegrees_(0.0f),
      state_(OwnerState::Chase),
      recoverTimer_(0.0f),
      reactionTimer_(0.0f),
      laneCommitTimer_(0.0f),
      lastPerceptionHorizon_(config::kOwnerMinLookahead),
      animPhase_(0.0f),
      captureLungeProgress_(0.0f),
      hasDetectedObstacle_(false),
      detectedObstacleId_(0),
      detectedObstacleType_(ObstacleType::LowJumpable),
      detectedObstacleDistance_(0.0f),
      collisionCount_(0),
      laneChangeCount_(0) {}

void OwnerAI::reset(float initialPlayerZ) {
    const float startZ = initialPlayerZ + config::kInitialChaseDistance;
    position_ = Vec3(config::laneToWorldX(0), 0.0f, startZ);
    previousPosition_ = position_;
    longitudinalSpeed_ = config::kOwnerInitialSpeed;
    verticalVelocity_ = 0.0f;
    grounded_ = true;
    boostedJump_ = false;
    surfaceContact_ = SurfaceContact();

    currentLane_ = 0;
    targetLane_ = 0;
    laneStartX_ = position_.x;
    laneTargetX_ = position_.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    lateralVelocity_ = 0.0f;
    leanDegrees_ = 0.0f;

    state_ = OwnerState::Chase;
    recoverTimer_ = 0.0f;
    reactionTimer_ = 0.0f;
    laneCommitTimer_ = 0.0f;
    lastPerceptionHorizon_ = computePerceptionHorizon();
    animPhase_ = 0.0f;
    captureLungeProgress_ = 0.0f;

    hasDetectedObstacle_ = false;
    detectedObstacleId_ = 0;
    detectedObstacleType_ = ObstacleType::LowJumpable;
    detectedObstacleDistance_ = 0.0f;

    collisionCount_ = 0;
    laneChangeCount_ = 0;
}

void OwnerAI::setPositionAndSpeedForTest(const Vec3& pos, float speed) {
    position_ = Vec3(pos.x, pos.y, pos.z);
    previousPosition_ = position_;
    longitudinalSpeed_ = clamp(speed, 0.0f, config::kOwnerAbsoluteMaxSpeed);
    verticalVelocity_ = 0.0f;
    grounded_ = true;
    boostedJump_ = false;
    surfaceContact_ = SurfaceContact();
    surfaceContact_.supportHeight = pos.y;
    if (pos.y > kEpsilon) {
        surfaceContact_.surfaceType = SurfaceType::FlatPlatform;
    }
    const int nearest = worldXToNearestLane(pos.x);
    currentLane_ = nearest;
    targetLane_ = nearest;
    laneStartX_ = pos.x;
    laneTargetX_ = pos.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    lateralVelocity_ = 0.0f;
    leanDegrees_ = 0.0f;
}

// APRESENTACAO - A tutora possui uma maquina de estados: perseguir, desviar,
// aproximar, recuperar e capturar. Ela percebe obstaculos em um horizonte limitado
// e escolhe faixa/velocidade. Move-se e colide com fisica propria, sem manter
// uma distancia fixa artificial em relacao ao cachorro.
bool OwnerAI::update(
    float dt,
    const Player& player,
    World& world,
    float progressiveBaseSpeed,
    bool onboardingSoftCap
) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return false;
    }

    if (state_ == OwnerState::Capture) {
        captureLungeProgress_ = clamp(captureLungeProgress_ + dt * 3.0f, 0.0f, 1.0f);
        longitudinalSpeed_ = 0.0f;
        return true;
    }

    previousPosition_ = position_;
    const AABB prevBounds = bounds();

    // Atualiza temporizadores de reacao e histerese
    if (reactionTimer_ > 0.0f) {
        reactionTimer_ = (reactionTimer_ - dt > 0.0f) ? (reactionTimer_ - dt) : 0.0f;
    }
    if (laneCommitTimer_ > 0.0f) {
        laneCommitTimer_ = (laneCommitTimer_ - dt > 0.0f) ? (laneCommitTimer_ - dt) : 0.0f;
    }

    // 1. Percepcao geometrica 3D limitada ao horizonte atual (sem conhecimento onisciente)
    lastPerceptionHorizon_ = computePerceptionHorizon();
    std::array<OwnerLaneAssessment, 3> laneInfo;
    evaluateLanes(world, lastPerceptionHorizon_, laneInfo);

    const OwnerLaneAssessment& targetAssessment = laneInfo[static_cast<std::size_t>(laneToArrayIndex(targetLane_))];
    const OwnerLaneAssessment& currentAssessment = laneInfo[static_cast<std::size_t>(laneToArrayIndex(currentLane_))];

    if (targetAssessment.blocked) {
        hasDetectedObstacle_ = true;
        detectedObstacleId_ = targetAssessment.nearestObstacleId;
        detectedObstacleType_ = targetAssessment.nearestObstacleType;
        detectedObstacleDistance_ = targetAssessment.clearanceDistance;
    } else if (currentAssessment.blocked) {
        hasDetectedObstacle_ = true;
        detectedObstacleId_ = currentAssessment.nearestObstacleId;
        detectedObstacleType_ = currentAssessment.nearestObstacleType;
        detectedObstacleDistance_ = currentAssessment.clearanceDistance;
    } else {
        hasDetectedObstacle_ = false;
        detectedObstacleId_ = 0;
        detectedObstacleDistance_ = 0.0f;
    }

    // 2. Avaliacao da FSM seguindo prioridade explicita:
    //    CAPTURE > RECOVER > AVOID > APPROACH > CHASE
    const float chaseDist = position_.z - player.position().z;
    const bool playerVulnerableApproach = player.isVulnerable() && !player.isMischiefActive();
    const bool playerSlowed = player.isRecovering() ||
        (player.longitudinalSpeed() < progressiveBaseSpeed * 0.88f) ||
        playerVulnerableApproach;

    if (state_ == OwnerState::Recover) {
        recoverTimer_ -= dt;
        if (recoverTimer_ <= 0.0f) {
            recoverTimer_ = 0.0f;
            if (targetAssessment.blocked || currentAssessment.blocked) {
                state_ = OwnerState::Avoid;
            } else if (playerSlowed) {
                state_ = OwnerState::Approach;
            } else {
                state_ = OwnerState::Chase;
            }
        }
    }

    if (state_ != OwnerState::Recover) {
        const bool needEmergencyAvoid = targetAssessment.blocked;
        const bool inLateralTransition = (laneTransitionDuration_ > kEpsilon);

        if (needEmergencyAvoid) {
            state_ = OwnerState::Avoid;
            const int bestLane = selectBestSafeLane(laneInfo, player.targetLane(), player.position().y, true);
            if (bestLane != targetLane_) {
                beginLaneTransition(bestLane);
                laneCommitTimer_ = config::kOwnerLaneCommitDuration;
                reactionTimer_ = config::kOwnerReactionInterval;
            }
        } else if (state_ == OwnerState::Avoid) {
            // Permanece em AVOID ate concluir o desvio com seguranca
            if (!inLateralTransition && !currentAssessment.blocked) {
                state_ = playerSlowed ? OwnerState::Approach : OwnerState::Chase;
            }
        } else {
            // Nenhuma obstrucao na faixa alvo: decide entre APPROACH e CHASE
            if (playerSlowed) {
                state_ = OwnerState::Approach;
            } else {
                state_ = OwnerState::Chase;
            }

            // Alinha gradualmente a faixa do cachorro ou acessa rampa se o cachorro estiver elevado,
            // respeitando tempo de reacao, histerese anti-oscilacao e seguranca da faixa de destino.
            if (reactionTimer_ <= 0.0f && laneCommitTimer_ <= 0.0f && !inLateralTransition) {
                const bool playerHigher = (player.position().y > position_.y + 0.45f);
                int desiredLane = targetLane_;

                // Se o cachorro esta em plataforma elevada e ha rampa acessivel adjacente, sobe para perseguir
                if (playerHigher && !targetAssessment.hasAccessibleRamp) {
                    float bestRampDist = 1e9f;
                    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
                        if (std::abs(lane - currentLane_) != 1) {
                            continue;
                        }
                        const OwnerLaneAssessment& cand = laneInfo[static_cast<std::size_t>(laneToArrayIndex(lane))];
                        if (!cand.blocked && cand.hasAccessibleRamp && cand.rampDistance < bestRampDist) {
                            bestRampDist = cand.rampDistance;
                            desiredLane = lane;
                        }
                    }
                }

                if (desiredLane == targetLane_) {
                    const int playerLane = player.targetLane();
                    if (playerLane != targetLane_) {
                        const int stepDir = (playerLane > targetLane_) ? 1 : -1;
                        const int candidateLane = clamp(
                            targetLane_ + stepDir,
                            config::kMinLaneIndex,
                            config::kMaxLaneIndex
                        );
                        const OwnerLaneAssessment& candInfo =
                            laneInfo[static_cast<std::size_t>(laneToArrayIndex(candidateLane))];

                        if (!candInfo.blocked) {
                            desiredLane = candidateLane;
                        }
                    }
                }

                if (desiredLane != targetLane_) {
                    beginLaneTransition(desiredLane);
                    laneCommitTimer_ = config::kOwnerLaneCommitDuration;
                    reactionTimer_ = config::kOwnerReactionInterval;
                }
            }
        }
    }

    // 3. Integracao fisica continua de velocidade, movimento lateral e sustentacao vertical (rampas/plataformas)
    float desiredSpeed = computeDesiredSpeed(state_, player, progressiveBaseSpeed, chaseDist);
    if (onboardingSoftCap && chaseDist < config::kOnboardingMinOwnerGap) {
        const float softMax = player.longitudinalSpeed() * 0.85f;
        if (desiredSpeed > softMax) {
            desiredSpeed = softMax;
        }
    }
    const float accelLimit = (desiredSpeed >= longitudinalSpeed_)
        ? config::kOwnerMaxAccel
        : config::kOwnerMaxDecel;
    longitudinalSpeed_ = moveToward(longitudinalSpeed_, desiredSpeed, accelLimit * dt);
    longitudinalSpeed_ = clamp(longitudinalSpeed_, 0.0f, config::kOwnerAbsoluteMaxSpeed);

    position_.z -= longitudinalSpeed_ * dt;
    updateLateralMovement(dt);
    updateVerticalPhysics(dt, world);

    // Resposta fisica real caso a OwnerAI entre em contato valido com um trampolim (Secao 20)
    TrampolineLaunchEvent trampEv;
    if (CollisionSystem::evaluateTrampolineContact(
            previousPosition_,
            position_,
            verticalVelocity_,
            config::kOwnerHalfWidth,
            config::kOwnerHalfLength,
            config::kOwnerHeight,
            TrampolineEntitySlot::OwnerAI,
            world,
            trampEv)) {
        grounded_ = false;
        boostedJump_ = true;
        if (trampEv.launchSurfaceY > position_.y) {
            position_.y = trampEv.launchSurfaceY;
        }
        verticalVelocity_ = trampEv.boostVelocity;
        surfaceContact_.surfaceId = 0;
        surfaceContact_.ownerObstacleId = 0;
        surfaceContact_.grounded = false;
        surfaceContact_.contactType = ContactType::TrampolineLaunch;
    }

    const float animRate = (state_ == OwnerState::Recover) ? 0.55f :
                           (state_ == OwnerState::Approach) ? 1.05f : 0.90f;
    animPhase_ += dt * longitudinalSpeed_ * animRate;

    // 4. Colisao fisica real da propria tutora contra obstaculos do World -> RECOVER
    //    (Inclui NARROW_PASSAGE e paredes de veiculos; exclui o teto que a sustenta)
    if (checkOwnObstacleCollision(prevBounds, bounds(), world)) {
        state_ = OwnerState::Recover;
        recoverTimer_ = config::kOwnerRecoverDuration;
        const float slowedSpeed = progressiveBaseSpeed * config::kOwnerRecoverSpeedScale;
        if (longitudinalSpeed_ > slowedSpeed) {
            longitudinalSpeed_ = slowedSpeed;
        }
        ++collisionCount_;
    }

    // 5. Verificacao de captura fisica 3D (altura relativa + linha livre de obstaculos solidos)
    if (!onboardingSoftCap && state_ != OwnerState::Recover && checkCaptureCondition(player, previousPosition_.z, &world)) {
        state_ = OwnerState::Capture;
        longitudinalSpeed_ = 0.0f;
        captureLungeProgress_ = 0.35f;
        return true;
    }

    return false;
}

AABB OwnerAI::bounds() const {
    const Vec3 center(
        position_.x,
        position_.y + config::kOwnerHeight * 0.5f,
        position_.z
    );
    const Vec3 halfExtents(
        config::kOwnerHalfWidth,
        config::kOwnerHeight * 0.5f,
        config::kOwnerHalfLength
    );
    return AABB::fromCenterExtents(center, halfExtents);
}

bool OwnerAI::isWithinCaptureEnvelope(const Player& player) const {
    return checkCaptureCondition(player, position_.z);
}

ProxyEntityState OwnerAI::proxySnapshot() const {
    ProxyEntityState snap;
    snap.position = position_;
    snap.speed = longitudinalSpeed_;
    snap.animPhase = animPhase_;
    snap.lane = currentLane_;
    return snap;
}

float OwnerAI::computePerceptionHorizon() const {
    const float raw = config::kOwnerBaseLookahead + longitudinalSpeed_ * config::kOwnerLookaheadTimeScale;
    return clamp(raw, config::kOwnerMinLookahead, config::kOwnerMaxLookahead);
}

void OwnerAI::evaluateLanes(
    const World& world,
    float horizon,
    std::array<OwnerLaneAssessment, 3>& outAssessments
) const {
    std::array<nav::LaneObstacleAssessment, 3> shared;
    nav::evaluateLanesWithinHorizon(
        world,
        position_.z,
        config::kOwnerHalfWidth,
        config::kOwnerHalfLength,
        config::kOwnerHeight,
        horizon,
        shared,
        position_.y
    );
    for (int i = 0; i < 3; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        outAssessments[idx].blocked = shared[idx].blocked;
        outAssessments[idx].clearanceDistance = shared[idx].clearanceDistance;
        outAssessments[idx].nearestObstacleId = shared[idx].nearestObstacleId;
        outAssessments[idx].nearestObstacleType = shared[idx].nearestObstacleType;
        outAssessments[idx].hasAccessibleRamp = shared[idx].hasAccessibleRamp;
        outAssessments[idx].rampDistance = shared[idx].rampDistance;
        outAssessments[idx].rampEndHeight = shared[idx].rampEndHeight;
        outAssessments[idx].hasSameHeightPlatform = shared[idx].hasSameHeightPlatform;
        outAssessments[idx].impliesDropOff = shared[idx].impliesDropOff;
    }
}

int OwnerAI::selectBestSafeLane(
    const std::array<OwnerLaneAssessment, 3>& assessments,
    int playerTargetLane,
    float playerY,
    bool emergencyAvoid
) const {
    int bestLane = targetLane_;
    float bestScore = -1e9f;

    const float midCrossRequiredDist = longitudinalSpeed_ * config::kOwnerLaneSwitchDuration * 1.15f + 1.4f;
    const OwnerLaneAssessment& centerInfo = assessments[static_cast<std::size_t>(laneToArrayIndex(0))];
    const bool playerElevated = (playerY > position_.y + 0.45f);

    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        const OwnerLaneAssessment& info = assessments[static_cast<std::size_t>(laneToArrayIndex(lane))];
        const int laneDelta = std::abs(lane - currentLane_);

        float score = 0.0f;
        if (!info.blocked) {
            score += 100.0f;
            if (playerElevated && info.hasAccessibleRamp) {
                score += 18.0f;
            }
            if (position_.y > 0.35f && playerY > 0.35f && info.hasSameHeightPlatform) {
                score += 8.0f;
            }
        } else {
            // Se todas as faixas tiverem algum obstaculo no horizonte, prioriza maior folga
            score += info.clearanceDistance * 4.5f;
        }

        // Penaliza travessia de 2 faixas se a faixa central estiver obstruida a curta distancia
        if (laneDelta == 2 && centerInfo.blocked && centerInfo.clearanceDistance < midCrossRequiredDist) {
            score -= 65.0f;
        }

        // Prefere mudancas menores para reduzir tempo exposto em transicao
        score -= static_cast<float>(laneDelta) * 3.0f;

        // Desempate suave favorecendo a faixa do cachorro quando igualmente seguras
        score -= static_cast<float>(std::abs(lane - playerTargetLane)) * 1.2f;

        // Histerese anti-oscilacao quando a faixa alvo atual continua livre
        if (lane == targetLane_ && !info.blocked) {
            score += emergencyAvoid ? 1.0f : 4.0f;
        }

        if (score > bestScore) {
            bestScore = score;
            bestLane = lane;
        }
    }

    return bestLane;
}

float OwnerAI::computeDesiredSpeed(
    OwnerState activeState,
    const Player& player,
    float progressiveBaseSpeed,
    float chaseDistance
) const {
    const float base = clamp(progressiveBaseSpeed, config::kPlayerInitialSpeed, config::kPlayerMaxBaseSpeed);

    // Politica de velocidade em CHASE (base relativa a progressao + recuperacao gradual em longa distancia)
    float chaseSpeed = base * config::kOwnerComfortSpeedFactor;
    if (chaseDistance < config::kOwnerCloseChaseDistance) {
        chaseSpeed = base * config::kOwnerCloseSpeedFactor;
    } else if (chaseDistance > config::kOwnerComfortMaxDistance) {
        const float extraDist = chaseDistance - config::kOwnerComfortMaxDistance;
        const float catchupBonus = clamp(
            extraDist * config::kOwnerCatchupSlope,
            0.0f,
            config::kOwnerMaxCatchupBonusSpeed
        );
        chaseSpeed = base + catchupBonus;
    }

    float desired = chaseSpeed;
    switch (activeState) {
        case OwnerState::Chase:
            desired = chaseSpeed;
            break;
        case OwnerState::Approach: {
            // Apos uma colisao leve, a tutora acelera fisicamente (sem teletransporte) para entrar
            // no campo de visao logo atras do cachorro (~2.65m) durante a janela de vulnerabilidade,
            // mantendo pressao visual sem tornar a 1a colisao leve uma captura inevitavel.
            const float playerSpeed = player.longitudinalSpeed();
            if (chaseDistance <= config::kOwnerApproachLungeDistance && player.isRecovering()) {
                desired = base + config::kOwnerApproachSpeedBonus;
            } else if (chaseDistance > config::kOwnerApproachTargetDistance) {
                const float excess = chaseDistance - config::kOwnerApproachTargetDistance;
                const float closingRate = clamp(
                    0.95f + excess * 1.40f,
                    0.45f,
                    config::kOwnerMaxApproachClosingSpeed
                );
                desired = playerSpeed + closingRate;
                const float approachMax = base + 4.8f;
                if (desired > approachMax) {
                    desired = approachMax;
                }
            } else {
                const float holdDiff = chaseDistance - (config::kOwnerApproachTargetDistance - 0.15f);
                desired = playerSpeed + clamp(holdDiff * 1.4f, -1.2f, 0.45f);
            }
            break;
        }
        case OwnerState::Avoid:
            desired = chaseSpeed * config::kOwnerAvoidSpeedFactor;
            break;
        case OwnerState::Recover:
            desired = base * config::kOwnerRecoverSpeedScale;
            break;
        case OwnerState::Capture:
        default:
            desired = 0.0f;
            break;
    }

    return clamp(desired, 0.0f, config::kOwnerAbsoluteMaxSpeed);
}

void OwnerAI::beginLaneTransition(int newTargetLane) {
    const int clamped = clamp(newTargetLane, config::kMinLaneIndex, config::kMaxLaneIndex);
    if (clamped == targetLane_) {
        return;
    }

    targetLane_ = clamped;
    laneStartX_ = position_.x;
    laneTargetX_ = config::laneToWorldX(targetLane_);
    laneTransitionElapsed_ = 0.0f;

    const float dist = std::fabs(laneTargetX_ - laneStartX_);
    if (dist <= kEpsilon) {
        laneTransitionDuration_ = 0.0f;
        position_.x = laneTargetX_;
    } else {
        laneTransitionDuration_ = dist / config::kOwnerLaneSwitchSpeed;
    }
    ++laneChangeCount_;
}

void OwnerAI::updateLateralMovement(float dt) {
    const float prevX = position_.x;

    if (laneTransitionDuration_ > kEpsilon) {
        laneTransitionElapsed_ += dt;
        const float rawT = clamp(laneTransitionElapsed_ / laneTransitionDuration_, 0.0f, 1.0f);
        const float easedT = smoothstep01(rawT);
        position_.x = lerp(laneStartX_, laneTargetX_, easedT);

        if (rawT >= 1.0f) {
            position_.x = laneTargetX_;
            laneTransitionDuration_ = 0.0f;
            laneTransitionElapsed_ = 0.0f;
        }
    } else {
        position_.x = laneTargetX_;
    }

    const float minX = config::laneToWorldX(config::kMinLaneIndex);
    const float maxX = config::laneToWorldX(config::kMaxLaneIndex);
    position_.x = clamp(position_.x, minX, maxX);

    lateralVelocity_ = (position_.x - prevX) / dt;
    currentLane_ = worldXToNearestLane(position_.x);

    const float targetLean = clamp(
        -(lateralVelocity_ / config::kOwnerLaneSwitchSpeed) * config::kOwnerMaxLeanDegrees,
        -config::kOwnerMaxLeanDegrees,
        config::kOwnerMaxLeanDegrees
    );
    leanDegrees_ = expDamp(leanDegrees_, targetLean, 14.0f, dt);
}

void OwnerAI::updateVerticalPhysics(float dt, const World& world) {
    const bool wasGrounded = grounded_;
    const std::uint64_t prevSurfaceId = surfaceContact_.surfaceId;

    if (!grounded_) {
        verticalVelocity_ += config::kOwnerPlayerGravity * dt;
        position_.y += verticalVelocity_ * dt;
    }

    VerticalResolutionInput vInput;
    vInput.previousPosition = previousPosition_;
    vInput.tentativePosition = position_;
    vInput.verticalVelocity = verticalVelocity_;
    vInput.halfWidth = config::kOwnerHalfWidth;
    vInput.halfLength = config::kOwnerHalfLength;
    vInput.entityHeight = config::kOwnerHeight;
    vInput.wasGrounded = wasGrounded;
    vInput.previousSurfaceId = prevSurfaceId;

    const VerticalResolutionOutput vOut = SurfaceSystem::resolveVerticalMovement(world, vInput);
    position_.y = vOut.resolvedY;
    verticalVelocity_ = vOut.resolvedVerticalVelocity;
    grounded_ = vOut.grounded;
    if (grounded_) {
        boostedJump_ = false;
    }
    surfaceContact_ = vOut.contact;
}

bool OwnerAI::checkOwnObstacleCollision(const AABB& prevBounds, const AABB& currBounds, World& world) {
    const float minZ = (prevBounds.min.z < currBounds.min.z ? prevBounds.min.z : currBounds.min.z) - 6.0f;
    const float maxZ = (prevBounds.max.z > currBounds.max.z ? prevBounds.max.z : currBounds.max.z) + 6.0f;

    bool hitNewObstacle = false;
    std::vector<Segment>& segments = world.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }
        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            Obstacle& obs = seg.obstacles[o];
            if (obs.ownerHitTriggered) {
                continue;
            }
            if (obs.type == ObstacleType::HighWall) {
                if (currBounds.min.y >= obs.bounds.max.y) {
                    continue;
                }
            } else if ((surfaceContact_.grounded && surfaceContact_.ownerObstacleId == obs.id) ||
                       currBounds.min.y >= obs.bounds.max.y - config::kPlatformSurfaceGraceHeight) {
                continue;
            }
            if (obs.type == ObstacleType::WalkableVehicle) {
                const AABB solidHull(
                    obs.bounds.min,
                    Vec3(obs.bounds.max.x, obs.bounds.max.y - config::kPlatformSurfaceGraceHeight, obs.bounds.max.z)
                );
                if (testSweptAABB3D(prevBounds, currBounds, solidHull)) {
                    obs.ownerHitTriggered = true;
                    hitNewObstacle = true;
                }
                continue;
            }
            if (testSweptAABB3D(prevBounds, currBounds, obs.bounds)) {
                // Deduplica pela flag propria da tutora para impedir penalidade duplicada
                obs.ownerHitTriggered = true;
                hitNewObstacle = true;
            }
        }
    }
    return hitNewObstacle;
}

// APRESENTACAO - A captura automatica da Fuga exige alcance e alinhamento 3D.
// A linha de visada fisica evita capturar atraves de um obstaculo solido.
bool OwnerAI::checkCaptureCondition(const Player& player, float prevOwnerZ, const World* world) const {
    const Vec3& pPos = player.position();
    const float dx = std::fabs(position_.x - pPos.x);
    if (dx > config::kCaptureLateralTolerance) {
        return false;
    }

    // Separacao vertical relativa (impede captura se cachorro estiver em caminhao e tutora no chao,
    // ou saltando alto, mas permite captura quando ambos estao na mesma plataforma)
    const float dy = std::fabs(pPos.y - position_.y);
    if (dy > config::kCaptureHeightTolerance) {
        return false;
    }

    const float dzCurr = position_.z - pPos.z;
    const float dzPrev = prevOwnerZ - player.previousPosition().z;

    const bool insideLongitudinal =
        (dzCurr <= config::kCaptureDistance && dzCurr >= config::kCaptureRearOverlapLimit);
    const bool crossedPlayerInStep =
        (dzPrev >= 0.0f && dzCurr <= config::kCaptureDistance && dzCurr >= -2.5f);

    if (!insideLongitudinal && !crossedPlayerInStep) {
        return false;
    }

    // Impede captura atraves de caminhoes, plataformas ou obstaculos solidos (Secao 21)
    if (world != nullptr) {
        CollisionSystem lineCheck;
        if (lineCheck.hasSolidObstacleBetween(position_, pPos, *world)) {
            return false;
        }
    }

    return true;
}

} // namespace paw
