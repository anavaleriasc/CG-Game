#include "gameplay/Player.h"

#include <cmath>

namespace paw {

namespace {

int worldXToNearestLane(float x) {
    const float raw = x / config::kLaneWidth;
    const int rounded = static_cast<int>(std::floor(raw + 0.5f));
    return clamp(rounded, config::kMinLaneIndex, config::kMaxLaneIndex);
}

float smoothstep01(float t) {
    const float u = clamp(t, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

} // namespace

Player::Player()
    : characterType_(CharacterType::Dog),
      profile_(config::makeDogProfile()),
      position_(0.0f, 0.0f, 0.0f),
      previousPosition_(0.0f, 0.0f, 0.0f),
      longitudinalSpeed_(profile_.initialSpeed),
      baseSpeed_(profile_.initialSpeed),
      verticalVelocity_(0.0f),
      currentLane_(0),
      targetLane_(0),
      laneStartX_(0.0f),
      laneTargetX_(0.0f),
      laneTransitionElapsed_(0.0f),
      laneTransitionDuration_(0.0f),
      lateralVelocity_(0.0f),
      leanDegrees_(0.0f),
      grounded_(true),
      jumping_(false),
      fastFalling_(false),
      ducking_(false),
      duckTimer_(0.0f),
      ceilingBlocked_(false),
      recovering_(false),
      penaltyTimer_(0.0f),
      vulnerable_(false),
      vulnerabilityTimer_(0.0f),
      recoveryFeedbackTimer_(0.0f),
      energy_(config::kEnergyInitial),
      mischiefActive_(false),
      mischiefTimer_(0.0f),
      treatInventory_(config::kRescueInitialTreats),
      treatCooldownTimer_(0.0f),
      captureAnimTimer_(0.0f),
      animPhase_(0.0f),
      tailPhase_(0.0f) {}

void Player::configureProfile(CharacterType type, const config::CharacterProfile& profile) {
    characterType_ = type;
    profile_ = profile;
}

void Player::resetAs(CharacterType type) {
    if (type == CharacterType::Owner) {
        configureProfile(CharacterType::Owner, config::makeOwnerPlayerProfile());
    } else {
        configureProfile(CharacterType::Dog, config::makeDogProfile());
    }
    reset();
}

void Player::reset() {
    position_ = Vec3(config::laneToWorldX(0), 0.0f, 0.0f);
    previousPosition_ = position_;
    longitudinalSpeed_ = profile_.initialSpeed;
    baseSpeed_ = profile_.initialSpeed;
    verticalVelocity_ = 0.0f;

    currentLane_ = 0;
    targetLane_ = 0;
    laneStartX_ = position_.x;
    laneTargetX_ = position_.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    lateralVelocity_ = 0.0f;
    leanDegrees_ = 0.0f;

    grounded_ = true;
    jumping_ = false;
    fastFalling_ = false;

    ducking_ = false;
    duckTimer_ = 0.0f;
    ceilingBlocked_ = false;

    recovering_ = false;
    penaltyTimer_ = 0.0f;
    vulnerable_ = false;
    vulnerabilityTimer_ = 0.0f;
    recoveryFeedbackTimer_ = 0.0f;

    energy_ = config::kEnergyInitial;
    mischiefActive_ = false;
    mischiefTimer_ = 0.0f;

    treatInventory_ = config::kRescueInitialTreats;
    treatCooldownTimer_ = 0.0f;
    captureAnimTimer_ = 0.0f;

    animPhase_ = 0.0f;
    tailPhase_ = 0.0f;
}

bool Player::moveLeft() {
    return requestLane(targetLane_ - 1);
}

bool Player::moveRight() {
    return requestLane(targetLane_ + 1);
}

bool Player::requestLane(int newTargetLane) {
    const int clamped = clamp(newTargetLane, config::kMinLaneIndex, config::kMaxLaneIndex);
    if (clamped == targetLane_) {
        return false;
    }
    beginLaneTransition(clamped);
    return true;
}

bool Player::jump() {
    // Sem salto duplo e bloqueado enquanto houver teto impedindo erguer-se
    if (!grounded_ || ceilingBlocked_) {
        return false;
    }

    if (ducking_) {
        ducking_ = false;
        duckTimer_ = 0.0f;
    }

    grounded_ = false;
    jumping_ = true;
    fastFalling_ = false;
    verticalVelocity_ = profile_.jumpInitialVelocity;
    return true;
}

bool Player::startDuck() {
    // Agachamento / deslizamento separado do fast-fall: so ativa no solo
    if (!grounded_) {
        return false;
    }
    ducking_ = true;
    duckTimer_ = profile_.duckDuration;
    return true;
}

bool Player::triggerFastFall() {
    // Fast-fall separado do agachamento: acelera apenas a descida no ar
    if (grounded_) {
        return false;
    }
    fastFalling_ = true;
    if (verticalVelocity_ > -profile_.jumpInitialVelocity * 0.35f) {
        verticalVelocity_ = -profile_.jumpInitialVelocity * 0.35f;
    }
    return true;
}

bool Player::activateMischiefMode() {
    if (!profile_.supportsMischiefMode || mischiefActive_ || energy_ < config::kMischiefActivationCost) {
        return false;
    }

    energy_ = clamp(energy_ - config::kMischiefActivationCost, 0.0f, config::kEnergyMax);
    mischiefActive_ = true;
    mischiefTimer_ = config::kMischiefDuration;
    updateLongitudinalSpeed(baseSpeed_);
    return true;
}

bool Player::addTreat() {
    if (treatInventory_ >= config::kRescueMaxTreats) {
        return false;
    }
    ++treatInventory_;
    return true;
}

bool Player::canUseTreat() const {
    return treatInventory_ > 0 && treatCooldownTimer_ <= 0.0f;
}

bool Player::consumeTreat() {
    if (!canUseTreat()) {
        return false;
    }
    --treatInventory_;
    if (treatInventory_ < 0) {
        treatInventory_ = 0;
    }
    treatCooldownTimer_ = config::kRescueTreatCooldown;
    return true;
}

void Player::triggerCaptureAnim() {
    captureAnimTimer_ = config::kRescueCaptureAnimDuration;
}

void Player::applyCollisionPenalty() {
    recovering_ = true;
    penaltyTimer_ = config::kCollisionPenaltyDuration;
    updateLongitudinalSpeed(baseSpeed_);
}

bool Player::applyMinorCollision() {
    const bool wasAlreadyVulnerable = vulnerable_;
    recovering_ = true;
    penaltyTimer_ = config::kCollisionPenaltyDuration;
    vulnerable_ = true;
    vulnerabilityTimer_ = config::kVulnerabilityDuration;
    recoveryFeedbackTimer_ = 0.0f;
    updateLongitudinalSpeed(baseSpeed_);
    return wasAlreadyVulnerable;
}

void Player::addEnergy(float amount) {
    if (!profile_.supportsMischiefMode || !isFiniteFloat(amount) || amount <= 0.0f) {
        return;
    }
    // Durante o Modo Travessura ativo a energia nao acumula para evitar encadeamento imediato
    if (mischiefActive_) {
        return;
    }
    energy_ = clamp(energy_ + amount, 0.0f, config::kEnergyMax);
}

void Player::update(float dt, float progressiveBaseSpeed, bool ceilingBlocked) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    previousPosition_ = position_;

    updateTimers(dt, ceilingBlocked);
    updateLongitudinalSpeed(progressiveBaseSpeed);

    // Corrida automatica continua em -Z independente do FPS
    position_.z -= longitudinalSpeed_ * dt;

    updateLaneMovement(dt);
    updateVerticalPhysics(dt);

    const float animRate = (characterType_ == CharacterType::Owner)
        ? 0.92f
        : (mischiefActive_ ? 1.55f : 1.25f);
    animPhase_ += dt * longitudinalSpeed_ * animRate;
    tailPhase_ += dt * (mischiefActive_ ? 18.0f : 10.0f);
}

void Player::setPositionForTest(const Vec3& pos) {
    position_ = pos;
    previousPosition_ = pos;
    const int nearest = worldXToNearestLane(pos.x);
    currentLane_ = nearest;
    targetLane_ = nearest;
    laneStartX_ = pos.x;
    laneTargetX_ = pos.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    grounded_ = (pos.y <= kEpsilon);
    if (grounded_) {
        position_.y = 0.0f;
        verticalVelocity_ = 0.0f;
        jumping_ = false;
        fastFalling_ = false;
    }
}

bool Player::isMischiefReady() const {
    return profile_.supportsMischiefMode && !mischiefActive_ && energy_ >= config::kMischiefActivationCost;
}

float Player::currentHeight() const {
    return ducking_ ? profile_.duckHeight : profile_.normalHeight;
}

AABB Player::bounds() const {
    const float h = currentHeight();
    const Vec3 center(
        position_.x,
        position_.y + h * 0.5f,
        position_.z
    );
    const Vec3 halfExtents(
        profile_.halfWidth,
        h * 0.5f,
        profile_.halfLength
    );
    return AABB::fromCenterExtents(center, halfExtents);
}

AABB Player::standingBounds() const {
    const float h = profile_.normalHeight;
    const Vec3 center(
        position_.x,
        position_.y + h * 0.5f,
        position_.z
    );
    const Vec3 halfExtents(
        profile_.halfWidth,
        h * 0.5f,
        profile_.halfLength
    );
    return AABB::fromCenterExtents(center, halfExtents);
}

ProxyEntityState Player::proxySnapshot() const {
    ProxyEntityState snap;
    snap.position = position_;
    snap.speed = longitudinalSpeed_;
    snap.animPhase = animPhase_;
    snap.lane = currentLane_;
    return snap;
}

void Player::beginLaneTransition(int newTargetLane) {
    targetLane_ = newTargetLane;
    laneStartX_ = position_.x;
    laneTargetX_ = config::laneToWorldX(targetLane_);
    laneTransitionElapsed_ = 0.0f;

    const float dist = std::fabs(laneTargetX_ - laneStartX_);
    const float switchSpeed = config::kLaneWidth /
        ((profile_.laneSwitchDuration > kEpsilon) ? profile_.laneSwitchDuration : config::kLaneSwitchDuration);
    if (dist <= kEpsilon) {
        laneTransitionDuration_ = 0.0f;
        position_.x = laneTargetX_;
    } else {
        laneTransitionDuration_ = dist / switchSpeed;
    }
}

void Player::updateLaneMovement(float dt) {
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

    const float switchSpeed = config::kLaneWidth /
        ((profile_.laneSwitchDuration > kEpsilon) ? profile_.laneSwitchDuration : config::kLaneSwitchDuration);
    const float targetLean = clamp(
        -(lateralVelocity_ / switchSpeed) * profile_.maxLeanDegrees,
        -profile_.maxLeanDegrees,
        profile_.maxLeanDegrees
    );
    leanDegrees_ = expDamp(leanDegrees_, targetLean, 16.0f, dt);
}

void Player::updateVerticalPhysics(float dt) {
    if (grounded_) {
        position_.y = 0.0f;
        verticalVelocity_ = 0.0f;
        jumping_ = false;
        fastFalling_ = false;
        return;
    }

    const float gravityScale = fastFalling_ ? profile_.fastFallGravityScale : 1.0f;
    verticalVelocity_ += profile_.gravity * gravityScale * dt;
    position_.y += verticalVelocity_ * dt;

    if (position_.y <= 0.0f) {
        position_.y = 0.0f;
        verticalVelocity_ = 0.0f;
        grounded_ = true;
        jumping_ = false;
        fastFalling_ = false;
    }
}

void Player::updateTimers(float dt, bool ceilingBlocked) {
    ceilingBlocked_ = ceilingBlocked;

    // Agachamento / deslizamento: permanece abaixado enquanto teto impedir erguer-se
    if (ducking_) {
        if (duckTimer_ > 0.0f) {
            duckTimer_ -= dt;
            if (duckTimer_ < 0.0f) {
                duckTimer_ = 0.0f;
            }
        }
        if (duckTimer_ <= 0.0f && !ceilingBlocked_) {
            ducking_ = false;
        }
    }

    // 1. Temporizador de penalidade de velocidade (1.0s)
    if (recovering_) {
        penaltyTimer_ -= dt;
        if (penaltyTimer_ <= 0.0f) {
            penaltyTimer_ = 0.0f;
            recovering_ = false;
        }
    }

    // 2. Temporizador independente da janela de vulnerabilidade (5.0s)
    if (vulnerable_) {
        vulnerabilityTimer_ -= dt;
        if (vulnerabilityTimer_ <= 0.0f) {
            vulnerabilityTimer_ = 0.0f;
            vulnerable_ = false;
            recoveryFeedbackTimer_ = config::kRecoveryToastDuration;
        }
    }

    if (recoveryFeedbackTimer_ > 0.0f) {
        recoveryFeedbackTimer_ -= dt;
        if (recoveryFeedbackTimer_ < 0.0f) {
            recoveryFeedbackTimer_ = 0.0f;
        }
    }

    // Modo Travessura (exclusivo do cachorro no Modo Fuga)
    if (mischiefActive_) {
        mischiefTimer_ -= dt;
        if (mischiefTimer_ <= 0.0f) {
            mischiefTimer_ = 0.0f;
            mischiefActive_ = false;
        }
    }

    // Temporizadores do Modo Resgate (cooldown de petiscos e animacao de tentativa de captura)
    if (treatCooldownTimer_ > 0.0f) {
        treatCooldownTimer_ -= dt;
        if (treatCooldownTimer_ < 0.0f) {
            treatCooldownTimer_ = 0.0f;
        }
    }

    if (captureAnimTimer_ > 0.0f) {
        captureAnimTimer_ -= dt;
        if (captureAnimTimer_ < 0.0f) {
            captureAnimTimer_ = 0.0f;
        }
    }
}

void Player::updateLongitudinalSpeed(float progressiveBaseSpeed) {
    const float clampedBase = isFiniteFloat(progressiveBaseSpeed)
        ? clamp(progressiveBaseSpeed, profile_.initialSpeed, profile_.maxBaseSpeed)
        : profile_.initialSpeed;
    baseSpeed_ = clampedBase;

    const float mischiefFactor = (profile_.supportsMischiefMode && mischiefActive_)
        ? config::kMischiefSpeedMultiplier
        : 1.0f;
    const float penaltyFactor = recovering_ ? config::kCollisionSpeedMultiplier : 1.0f;
    const float maxAllowed = profile_.maxBaseSpeed *
        (profile_.supportsMischiefMode ? config::kMischiefSpeedMultiplier : 1.0f);

    longitudinalSpeed_ = clamp(baseSpeed_ * mischiefFactor * penaltyFactor, 0.0f, maxAllowed);
}

} // namespace paw
