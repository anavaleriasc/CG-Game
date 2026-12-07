#include "gameplay/DogAI.h"

#include <cmath>

#include "gameplay/Collision.h"

namespace paw {

DogAI::DogAI()
    : position_(0.0f, 0.0f, -config::kRescueInitialDistance),
      previousPosition_(0.0f, 0.0f, -config::kRescueInitialDistance),
      longitudinalSpeed_(config::kDogInitialSpeed),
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
      state_(DogState::Running),
      attractedTimer_(0.0f),
      escapeTimer_(0.0f),
      escapeCooldownTimer_(0.0f),
      collisionRecoverTimer_(0.0f),
      reactionTimer_(0.0f),
      laneCommitTimer_(0.0f),
      lastPerceptionHorizon_(config::kDogMinLookahead),
      animPhase_(0.0f),
      tailPhase_(0.0f),
      hasDetectedObstacle_(false),
      detectedObstacleId_(0),
      detectedObstacleType_(ObstacleType::LowJumpable),
      detectedObstacleDistance_(0.0f),
      collisionCount_(0),
      laneChangeCount_(0),
      narrowPassageUses_(0) {}

void DogAI::reset(float initialOwnerZ) {
    const float startZ = initialOwnerZ - config::kRescueInitialDistance;
    position_ = Vec3(config::laneToWorldX(0), 0.0f, startZ);
    previousPosition_ = position_;
    longitudinalSpeed_ = config::kDogInitialSpeed;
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

    state_ = DogState::Running;
    attractedTimer_ = 0.0f;
    escapeTimer_ = 0.0f;
    escapeCooldownTimer_ = 0.0f;
    collisionRecoverTimer_ = 0.0f;
    reactionTimer_ = 0.0f;
    laneCommitTimer_ = 0.0f;
    lastPerceptionHorizon_ = computePerceptionHorizon();
    animPhase_ = 0.0f;
    tailPhase_ = 0.0f;

    hasDetectedObstacle_ = false;
    detectedObstacleId_ = 0;
    detectedObstacleType_ = ObstacleType::LowJumpable;
    detectedObstacleDistance_ = 0.0f;

    collisionCount_ = 0;
    laneChangeCount_ = 0;
    narrowPassageUses_ = 0;
}

bool DogAI::applyTreatAttraction(float durationSeconds) {
    if (state_ == DogState::Caught || attractedTimer_ > 0.0f) {
        return false;
    }
    if (!isFiniteFloat(durationSeconds) || durationSeconds <= 0.0f) {
        return false;
    }

    attractedTimer_ = durationSeconds;
    // Se estava em surto de fuga, o petisco interrompe o surto e aciona cooldown
    if (escapeTimer_ > 0.0f) {
        escapeTimer_ = 0.0f;
        escapeCooldownTimer_ = config::kDogEscapeCooldown;
    }
    if (state_ != DogState::Avoiding) {
        state_ = DogState::Attracted;
    }
    return true;
}

void DogAI::markCaught() {
    state_ = DogState::Caught;
    longitudinalSpeed_ = 0.0f;
    lateralVelocity_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    attractedTimer_ = 0.0f;
    escapeTimer_ = 0.0f;
}

void DogAI::setPositionAndSpeedForTest(const Vec3& pos, float speed) {
    position_ = Vec3(pos.x, pos.y, pos.z);
    previousPosition_ = position_;
    longitudinalSpeed_ = clamp(speed, 0.0f, config::kDogAbsoluteMaxSpeed);
    verticalVelocity_ = 0.0f;
    grounded_ = true;
    boostedJump_ = false;
    surfaceContact_ = SurfaceContact();
    surfaceContact_.supportHeight = pos.y;
    if (pos.y > kEpsilon) {
        surfaceContact_.surfaceType = SurfaceType::FlatPlatform;
    }
    const int nearest = nav::worldXToNearestLane(pos.x);
    currentLane_ = nearest;
    targetLane_ = nearest;
    laneStartX_ = pos.x;
    laneTargetX_ = pos.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    lateralVelocity_ = 0.0f;
    leanDegrees_ = 0.0f;
}

void DogAI::update(float dt, const Player& ownerPlayer, World& world, float difficultyFactor) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    if (state_ == DogState::Caught) {
        longitudinalSpeed_ = 0.0f;
        tailPhase_ += dt * 16.0f;
        return;
    }

    previousPosition_ = position_;
    const AABB prevBounds = bounds();

    // 1. Atualiza temporizadores independentes (atracao, fuga acelerada, cooldown, recuperacao)
    if (attractedTimer_ > 0.0f) {
        attractedTimer_ -= dt;
        if (attractedTimer_ < 0.0f) {
            attractedTimer_ = 0.0f;
        }
    }
    if (escapeTimer_ > 0.0f) {
        escapeTimer_ -= dt;
        if (escapeTimer_ <= 0.0f) {
            escapeTimer_ = 0.0f;
            escapeCooldownTimer_ = config::kDogEscapeCooldown;
        }
    }
    if (escapeCooldownTimer_ > 0.0f) {
        escapeCooldownTimer_ -= dt;
        if (escapeCooldownTimer_ < 0.0f) {
            escapeCooldownTimer_ = 0.0f;
        }
    }
    if (collisionRecoverTimer_ > 0.0f) {
        collisionRecoverTimer_ -= dt;
        if (collisionRecoverTimer_ < 0.0f) {
            collisionRecoverTimer_ = 0.0f;
        }
    }
    if (reactionTimer_ > 0.0f) {
        reactionTimer_ = (reactionTimer_ - dt > 0.0f) ? (reactionTimer_ - dt) : 0.0f;
    }
    if (laneCommitTimer_ > 0.0f) {
        laneCommitTimer_ = (laneCommitTimer_ - dt > 0.0f) ? (laneCommitTimer_ - dt) : 0.0f;
    }

    // 2. Percepcao geometrica 3D limitada ao horizonte para a altura atual do cachorro
    lastPerceptionHorizon_ = computePerceptionHorizon();
    std::array<nav::LaneObstacleAssessment, 3> laneInfo;
    nav::evaluateLanesWithinHorizon(
        world,
        position_.z,
        config::kPlayerHalfWidth,
        config::kPlayerHalfLength,
        config::kPlayerNormalHeight,
        lastPerceptionHorizon_,
        laneInfo,
        position_.y
    );

    const nav::LaneObstacleAssessment& targetInfo =
        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(targetLane_))];
    const nav::LaneObstacleAssessment& currentInfo =
        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(currentLane_))];

    if (targetInfo.blocked) {
        hasDetectedObstacle_ = true;
        detectedObstacleId_ = targetInfo.nearestObstacleId;
        detectedObstacleType_ = targetInfo.nearestObstacleType;
        detectedObstacleDistance_ = targetInfo.clearanceDistance;
    } else if (currentInfo.blocked) {
        hasDetectedObstacle_ = true;
        detectedObstacleId_ = currentInfo.nearestObstacleId;
        detectedObstacleType_ = currentInfo.nearestObstacleType;
        detectedObstacleDistance_ = currentInfo.clearanceDistance;
    } else {
        hasDetectedObstacle_ = false;
        detectedObstacleId_ = 0;
        detectedObstacleDistance_ = 0.0f;
    }

    // Distancia da tutora atras do cachorro (> 0 quando cachorro esta a frente)
    const float chaseDist = ownerPlayer.position().z - position_.z;
    const bool ownerClose = (chaseDist <= config::kDogEscapeTriggerDistance);

    // Ativa surto limitado de fuga quando a tutora se aproxima (se nao atraido e fora de cooldown)
    if (ownerClose && attractedTimer_ <= 0.0f && escapeTimer_ <= 0.0f && escapeCooldownTimer_ <= 0.0f) {
        escapeTimer_ = config::kDogEscapeDuration;
    }

    // 3. Avaliacao da FSM (CAUGHT > AVOIDING > ATTRACTED > ESCAPING > RUNNING)
    //    Nota: mesmo durante AVOIDING, attractedTimer_ e a reducao de 35% permanecem preservados!
    const bool inLateralTransition = (laneTransitionDuration_ > kEpsilon);
    const bool preferNarrowGate = (escapeTimer_ > 0.0f) || (chaseDist <= 18.0f && attractedTimer_ <= 0.0f);
    const bool evadeOwnerLane = (attractedTimer_ <= 0.0f) && (chaseDist <= 12.0f);

    if (targetInfo.blocked) {
        state_ = DogState::Avoiding;
        const int bestLane = selectBestLane(laneInfo, ownerPlayer.targetLane(), preferNarrowGate, evadeOwnerLane, true);
        if (bestLane != targetLane_) {
            const nav::LaneObstacleAssessment& chosen =
                laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(bestLane))];
            if (chosen.hasPassableNarrowGate && !chosen.blocked) {
                ++narrowPassageUses_;
            }
            beginLaneTransition(bestLane);
            laneCommitTimer_ = config::kDogLaneCommitDuration;
            reactionTimer_ = config::kDogReactionInterval;
        }
    } else if (state_ == DogState::Avoiding && (inLateralTransition || currentInfo.blocked)) {
        // Mantem AVOIDING ate concluir o desvio com seguranca
        state_ = DogState::Avoiding;
    } else {
        if (attractedTimer_ > 0.0f) {
            state_ = DogState::Attracted;
        } else if (escapeTimer_ > 0.0f) {
            state_ = DogState::Escaping;
        } else {
            state_ = DogState::Running;
        }

        // Decisao tatica nao-emergencial: aproveitar passagem exclusiva adjacente ou
        // fintar lateralmente para sair da faixa da tutora proxima (quando nao atraido).
        if (reactionTimer_ <= 0.0f && laneCommitTimer_ <= 0.0f && !inLateralTransition) {
            int tacticalLane = targetLane_;

            // Prioridade 1: buscar passagem exclusiva do cachorro (NARROW_PASSAGE) adjacente e livre
            if (preferNarrowGate && !targetInfo.hasPassableNarrowGate) {
                float bestGateDist = 1e9f;
                for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
                    if (std::abs(lane - currentLane_) != 1) {
                        continue;
                    }
                    const nav::LaneObstacleAssessment& cand =
                        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(lane))];
                    if (!cand.blocked && cand.hasPassableNarrowGate && cand.narrowGateDistance < bestGateDist) {
                        bestGateDist = cand.narrowGateDistance;
                        tacticalLane = lane;
                    }
                }
                if (tacticalLane != targetLane_) {
                    ++narrowPassageUses_;
                }
            }

            // Prioridade 1b: se nao atraido e tutora proxima, aproveitar rampa acessivel adjacente como rota de fuga
            if (tacticalLane == targetLane_ && attractedTimer_ <= 0.0f &&
                chaseDist <= 14.0f && !targetInfo.hasAccessibleRamp && position_.y <= 0.25f) {
                float bestRampDist = 1e9f;
                for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
                    if (std::abs(lane - currentLane_) != 1) {
                        continue;
                    }
                    const nav::LaneObstacleAssessment& cand =
                        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(lane))];
                    if (!cand.blocked && cand.hasAccessibleRamp && cand.rampDistance < bestRampDist) {
                        bestRampDist = cand.rampDistance;
                        tacticalLane = lane;
                    }
                }
            }

            // Prioridade 2: se nao atraido e a tutora aproximar-se na mesma faixa (<= kDogLateralEvadeDistance),
            // fintar para uma faixa segura adjacente (preferindo NARROW_PASSAGE ou maior folga)
            if (tacticalLane == targetLane_ && attractedTimer_ <= 0.0f &&
                ownerPlayer.targetLane() == targetLane_ &&
                chaseDist <= config::kDogLateralEvadeDistance) {
                float bestJukeScore = -1e9f;
                for (int step = -1; step <= 1; step += 2) {
                    const int candLane = targetLane_ + step;
                    if (candLane < config::kMinLaneIndex || candLane > config::kMaxLaneIndex) {
                        continue;
                    }
                    const nav::LaneObstacleAssessment& cand =
                        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(candLane))];
                    if (!cand.blocked) {
                        float jukeScore = cand.clearanceDistance;
                        if (cand.hasPassableNarrowGate) {
                            jukeScore += 25.0f;
                        }
                        if (jukeScore > bestJukeScore) {
                            bestJukeScore = jukeScore;
                            tacticalLane = candLane;
                        }
                    }
                }
                if (tacticalLane != targetLane_) {
                    const nav::LaneObstacleAssessment& chosen =
                        laneInfo[static_cast<std::size_t>(nav::laneToArrayIndex(tacticalLane))];
                    if (chosen.hasPassableNarrowGate) {
                        ++narrowPassageUses_;
                    }
                }
            }

            if (tacticalLane != targetLane_) {
                beginLaneTransition(tacticalLane);
                laneCommitTimer_ = config::kDogLaneCommitDuration;
                reactionTimer_ = config::kDogReactionInterval;
            }
        }
    }

    // 4. Integracao fisica continua de velocidade e posicao (sem teletransporte)
    const float desiredSpeed = computeDesiredSpeed(
        difficultyFactor,
        chaseDist,
        ownerPlayer.longitudinalSpeed()
    );
    const float accelLimit = (desiredSpeed >= longitudinalSpeed_)
        ? config::kDogMaxAccel
        : config::kDogMaxDecel;
    longitudinalSpeed_ = nav::moveToward(longitudinalSpeed_, desiredSpeed, accelLimit * dt);
    longitudinalSpeed_ = clamp(longitudinalSpeed_, 0.0f, config::kDogAbsoluteMaxSpeed);

    position_.z -= longitudinalSpeed_ * dt;

    // Restricao fisica anti-ultrapassagem: no Modo Resgate o cachorro permanece sempre a frente
    // da tutora (owner.z - dog.z >= kRescueMinChaseDistance), respeitando o teto fisico de velocidade
    // por passo (zero teletransporte) e preservando o alcance natural de captura [0.72m .. 1.55m].
    const float maxAllowedDogZ = ownerPlayer.position().z - config::kRescueMinChaseDistance;
    if (position_.z > maxAllowedDogZ) {
        const float maxReachableZ = previousPosition_.z - config::kDogAbsoluteMaxSpeed * dt;
        position_.z = (maxAllowedDogZ >= maxReachableZ) ? maxAllowedDogZ : maxReachableZ;
        const float ownerSpeed = clamp(ownerPlayer.longitudinalSpeed(), 0.0f, config::kDogAbsoluteMaxSpeed);
        if (longitudinalSpeed_ < ownerSpeed) {
            longitudinalSpeed_ = ownerSpeed;
        }
    }

    updateLateralMovement(dt);
    updateVerticalPhysics(dt, world);

    // Resposta fisica real caso a DogAI entre em contato valido com um trampolim (Secao 20)
    TrampolineLaunchEvent trampEv;
    if (CollisionSystem::evaluateTrampolineContact(
            previousPosition_,
            position_,
            verticalVelocity_,
            config::kPlayerHalfWidth,
            config::kPlayerHalfLength,
            config::kPlayerNormalHeight,
            TrampolineEntitySlot::DogAI,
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

    const float animRate = (state_ == DogState::Escaping) ? 1.50f :
                           (attractedTimer_ > 0.0f) ? 0.90f : 1.25f;
    animPhase_ += dt * longitudinalSpeed_ * animRate;
    tailPhase_ += dt * ((attractedTimer_ > 0.0f) ? 18.0f : (state_ == DogState::Escaping ? 15.0f : 10.0f));

    // 5. Colisao fisica propria da DogAI contra obstaculos incompativeis (penalidade independente)
    if (checkOwnObstacleCollision(prevBounds, bounds(), world)) {
        collisionRecoverTimer_ = config::kDogCollisionRecoverDuration;
        const float slowed = longitudinalSpeed_ * config::kDogCollisionSpeedScale;
        longitudinalSpeed_ = slowed;
        ++collisionCount_;
    }
}

AABB DogAI::bounds() const {
    const Vec3 center(
        position_.x,
        position_.y + config::kPlayerNormalHeight * 0.5f,
        position_.z
    );
    const Vec3 halfExtents(
        config::kPlayerHalfWidth,
        config::kPlayerNormalHeight * 0.5f,
        config::kPlayerHalfLength
    );
    return AABB::fromCenterExtents(center, halfExtents);
}

ProxyEntityState DogAI::proxySnapshot() const {
    ProxyEntityState snap;
    snap.position = position_;
    snap.speed = longitudinalSpeed_;
    snap.animPhase = animPhase_;
    snap.lane = currentLane_;
    return snap;
}

float DogAI::computePerceptionHorizon() const {
    const float raw = config::kDogBaseLookahead + longitudinalSpeed_ * config::kDogLookaheadTimeScale;
    return clamp(raw, config::kDogMinLookahead, config::kDogMaxLookahead);
}

int DogAI::selectBestLane(
    const std::array<nav::LaneObstacleAssessment, 3>& assessments,
    int ownerLane,
    bool preferNarrowGate,
    bool evadeOwnerLane,
    bool emergencyAvoid
) const {
    int bestLane = targetLane_;
    float bestScore = -1e9f;

    const float midCrossRequiredDist = longitudinalSpeed_ * config::kDogLaneSwitchDuration * 1.15f + 1.4f;
    const nav::LaneObstacleAssessment& centerInfo =
        assessments[static_cast<std::size_t>(nav::laneToArrayIndex(0))];

    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        const nav::LaneObstacleAssessment& info =
            assessments[static_cast<std::size_t>(nav::laneToArrayIndex(lane))];
        const int laneDelta = std::abs(lane - currentLane_);

        float score = 0.0f;
        if (!info.blocked) {
            score += 100.0f;
            if (preferNarrowGate && info.hasPassableNarrowGate) {
                score += 24.0f; // Forte incentivo a usar passagem exclusiva do cachorro quando viavel
            }
            if (evadeOwnerLane && info.hasAccessibleRamp) {
                score += 14.0f; // Uso tatico de rampas acessiveis para variar rota de fuga
            }
            if (position_.y > 0.35f && info.hasSameHeightPlatform) {
                score += 6.0f;
            }
        } else {
            score += info.clearanceDistance * 4.5f;
        }

        // Penaliza travessia de 2 faixas se o centro estiver obstruido a curta distancia
        if (laneDelta == 2 && centerInfo.blocked && centerInfo.clearanceDistance < midCrossRequiredDist) {
            score -= 65.0f;
        }

        // Prefere mudancas mais curtas para minimizar exposicao em transicao
        score -= static_cast<float>(laneDelta) * 2.5f;

        // Quando nao atraido e a tutora esta perto, desvia lateralmente da faixa dela;
        // sob atracao de petisco, deixa de fintar a tutora para recompensar o uso tatico do item.
        if (evadeOwnerLane) {
            score += static_cast<float>(std::abs(lane - ownerLane)) * 3.2f;
        }

        // Histerese anti-oscilacao
        if (lane == targetLane_ && !info.blocked) {
            score += emergencyAvoid ? 1.0f : 3.5f;
        }

        if (score > bestScore) {
            bestScore = score;
            bestLane = lane;
        }
    }

    return bestLane;
}

float DogAI::computeDesiredSpeed(
    float difficultyFactor,
    float chaseDistance,
    float ownerSpeed
) const {
    const float diff = clamp(difficultyFactor, 0.0f, 1.0f);
    float desired = lerp(config::kDogInitialSpeed, config::kDogMaxBaseSpeed, diff);

    // Surto limitado de fuga (ESCAPING) quando ativo e nao atraido
    if (escapeTimer_ > 0.0f && attractedTimer_ <= 0.0f) {
        desired += config::kDogEscapeSpeedBonus;
    }

    // Efeito de atracao de petisco (-35% velocidade) preservado mesmo durante AVOIDING!
    if (attractedTimer_ > 0.0f) {
        desired *= config::kRescueTreatSpeedFactor;
    }

    // Perda realista de momento em desvios laterais
    if (state_ == DogState::Avoiding) {
        desired *= config::kDogAvoidSpeedFactor;
    }

    // Penalidade temporaria independente caso a DogAI atinja um obstaculo
    if (collisionRecoverTimer_ > 0.0f) {
        desired *= config::kDogCollisionSpeedScale;
    }

    // Acompanhamento fisico suave no limite de aproximacao: impede que a tutora ultrapasse
    // o cachorro (mantendo-o sempre a frente dentro do alcance de captura [0.72m .. 1.55m]).
    if (chaseDistance <= config::kRescueMinChaseDistance + 0.35f) {
        const float paceFloor = (attractedTimer_ > 0.0f || collisionRecoverTimer_ > 0.0f)
            ? ownerSpeed
            : (ownerSpeed + 0.85f);
        if (paceFloor > desired) {
            desired = paceFloor;
        }
    }

    return clamp(desired, 0.0f, config::kDogAbsoluteMaxSpeed);
}

void DogAI::beginLaneTransition(int newTargetLane) {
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
        laneTransitionDuration_ = dist / config::kDogLaneSwitchSpeed;
    }
    ++laneChangeCount_;
}

void DogAI::updateLateralMovement(float dt) {
    const float prevX = position_.x;

    if (laneTransitionDuration_ > kEpsilon) {
        laneTransitionElapsed_ += dt;
        const float rawT = clamp(laneTransitionElapsed_ / laneTransitionDuration_, 0.0f, 1.0f);
        const float easedT = nav::smoothstep01(rawT);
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
    currentLane_ = nav::worldXToNearestLane(position_.x);

    const float targetLean = clamp(
        -(lateralVelocity_ / config::kDogLaneSwitchSpeed) * config::kDogMaxLeanDegrees,
        -config::kDogMaxLeanDegrees,
        config::kDogMaxLeanDegrees
    );
    leanDegrees_ = expDamp(leanDegrees_, targetLean, 16.0f, dt);
}

void DogAI::updateVerticalPhysics(float dt, const World& world) {
    const bool wasGrounded = grounded_;
    const std::uint64_t prevSurfaceId = surfaceContact_.surfaceId;

    if (!grounded_) {
        verticalVelocity_ += config::kGravity * dt;
        position_.y += verticalVelocity_ * dt;
    }

    VerticalResolutionInput vInput;
    vInput.previousPosition = previousPosition_;
    vInput.tentativePosition = position_;
    vInput.verticalVelocity = verticalVelocity_;
    vInput.halfWidth = config::kPlayerHalfWidth;
    vInput.halfLength = config::kPlayerHalfLength;
    vInput.entityHeight = config::kPlayerNormalHeight;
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

bool DogAI::checkOwnObstacleCollision(const AABB& prevBounds, const AABB& currBounds, World& world) {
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
            if (obs.dogAiHitTriggered) {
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
                    obs.dogAiHitTriggered = true;
                    hitNewObstacle = true;
                }
                continue;
            }
            if (testSweptAABB3D(prevBounds, currBounds, obs.bounds)) {
                obs.dogAiHitTriggered = true;
                hitNewObstacle = true;
            }
        }
    }
    return hitNewObstacle;
}

} // namespace paw
