#include "gameplay/Player.h"

#include <cmath>

#include "gameplay/SpeedComposer.h"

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
      jumpOrigin_(JumpOrigin::None),
      launchHeight_(0.0f),
      appliedBoostImpulse_(0.0f),
      timeSinceLaunch_(0.0f),
      lastTrampolineId_(0),
      landingImpactTimer_(0.0f),
      ducking_(false),
      duckTimer_(0.0f),
      slideBlend_(0.0f),
      slideElapsed_(0.0f),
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
      favoriteToyInventory_(0),
      favoriteToyCooldownTimer_(0.0f),
      callDogCooldownTimer_(0.0f),
      captureAnimTimer_(0.0f),
      protectiveCollarTimer_(0.0f),
      superJumpTimer_(0.0f),
      superScentTimer_(0.0f),
      shieldBreakTimer_(0.0f),
      mudSlowTimer_(0.0f),
      sprinklerSlowTimer_(0.0f),
      onboardingSpeedScale_(1.0f),
      animPhase_(0.0f),
      tailPhase_(0.0f),
      surfaceContact_() {}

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
    jumpOrigin_ = JumpOrigin::None;
    launchHeight_ = 0.0f;
    appliedBoostImpulse_ = 0.0f;
    timeSinceLaunch_ = 0.0f;
    lastTrampolineId_ = 0;
    landingImpactTimer_ = 0.0f;

    ducking_ = false;
    duckTimer_ = 0.0f;
    slideBlend_ = 0.0f;
    slideElapsed_ = 0.0f;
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
    favoriteToyInventory_ = 0;
    favoriteToyCooldownTimer_ = 0.0f;
    callDogCooldownTimer_ = 0.0f;
    captureAnimTimer_ = 0.0f;

    protectiveCollarTimer_ = 0.0f;
    superJumpTimer_ = 0.0f;
    superScentTimer_ = 0.0f;
    shieldBreakTimer_ = 0.0f;
    mudSlowTimer_ = 0.0f;
    sprinklerSlowTimer_ = 0.0f;
    onboardingSpeedScale_ = 1.0f;

    animPhase_ = 0.0f;
    tailPhase_ = 0.0f;
    surfaceContact_ = SurfaceContact();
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

// APRESENTACAO - Saltar aplica velocidade inicial para cima, nao uma animacao
// de altura predefinida. A gravidade resolve o restante da trajetoria; grounded
// impede salto duplo. As botinhas mudam o impulso, mantendo a mesma fisica.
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
    const bool superActive = (characterType_ == CharacterType::Dog) && (superJumpTimer_ > 0.0f);
    jumpOrigin_ = superActive ? JumpOrigin::SuperJump : JumpOrigin::Normal;
    verticalVelocity_ = superActive
        ? (profile_.jumpInitialVelocity * config::kSuperJumpImpulseMultiplier)
        : profile_.jumpInitialVelocity;
    launchHeight_ = position_.y;
    appliedBoostImpulse_ = verticalVelocity_;
    timeSinceLaunch_ = 0.0f;
    landingImpactTimer_ = 0.0f;
    surfaceContact_.previousSurfaceId = surfaceContact_.surfaceId;
    surfaceContact_.surfaceId = 0;
    surfaceContact_.ownerObstacleId = 0;
    surfaceContact_.grounded = false;
    surfaceContact_.slopeAngleRadians = 0.0f;
    surfaceContact_.contactType = ContactType::None;
    return true;
}

bool Player::applyTrampolineLaunch(std::uint64_t trampolineId, float launchSurfaceY, float boostVelocity) {
    if (trampolineId == 0 || !isFiniteFloat(boostVelocity) || boostVelocity <= 0.0f) {
        return false;
    }

    // Encerra agachamento/deslizamento ou fast-fall e aplica impulso fisico vertical real
    ducking_ = false;
    duckTimer_ = 0.0f;
    fastFalling_ = false;
    grounded_ = false;
    jumping_ = true;
    jumpOrigin_ = JumpOrigin::Trampoline;

    const float safeLaunchY = (launchSurfaceY > position_.y) ? launchSurfaceY : position_.y;
    position_.y = safeLaunchY;
    verticalVelocity_ = boostVelocity;
    launchHeight_ = safeLaunchY;
    appliedBoostImpulse_ = boostVelocity;
    timeSinceLaunch_ = 0.0f;
    lastTrampolineId_ = trampolineId;
    landingImpactTimer_ = 0.0f;

    surfaceContact_.previousSurfaceId = surfaceContact_.surfaceId;
    surfaceContact_.surfaceId = 0;
    surfaceContact_.ownerObstacleId = 0;
    surfaceContact_.grounded = false;
    surfaceContact_.slopeAngleRadians = 0.0f;
    surfaceContact_.contactType = ContactType::TrampolineLaunch;
    return true;
}

// APRESENTACAO - Agachar/deslizar reduz a altura usada na AABB do personagem.
// Isso permite passar sob vigas. No ar, o comando usa o fast-fall separado;
// a trava de teto evita voltar a ficar em pe dentro de um obstaculo.
bool Player::startDuck() {
    // Agachamento / deslizamento separado do fast-fall: so ativa no solo
    if (!grounded_) {
        return false;
    }
    if (!ducking_) {
        slideElapsed_ = 0.0f;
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

bool Player::addFavoriteToy() {
    if (favoriteToyInventory_ >= config::kRescueMaxFavoriteToys) {
        return false;
    }
    ++favoriteToyInventory_;
    return true;
}

bool Player::canUseFavoriteToy() const {
    return favoriteToyInventory_ > 0 && favoriteToyCooldownTimer_ <= 0.0f;
}

bool Player::consumeFavoriteToy() {
    if (!canUseFavoriteToy()) {
        return false;
    }
    --favoriteToyInventory_;
    if (favoriteToyInventory_ < 0) {
        favoriteToyInventory_ = 0;
    }
    favoriteToyCooldownTimer_ = config::kRescueToyCooldown;
    return true;
}

bool Player::canCallDog() const {
    return callDogCooldownTimer_ <= 0.0f;
}

bool Player::consumeCallDogCooldown() {
    if (!canCallDog()) {
        return false;
    }
    callDogCooldownTimer_ = config::kRescueCallCooldown;
    return true;
}

// APRESENTACAO - Power-ups ativam estados temporarios, consultados pelas regras:
// coleira protege de um impacto grave; botinhas aumentam o impulso de salto;
// Superfaro habilita a atracao dos biscoitos. Os timers controlam a duracao.
void Player::activatePowerUp(PowerUpType type) {
    if (characterType_ != CharacterType::Dog) {
        return;
    }
    switch (type) {
        case PowerUpType::ProtectiveCollar:
            protectiveCollarTimer_ = config::kProtectiveCollarDuration;
            break;
        case PowerUpType::SuperJumpBoots:
            superJumpTimer_ = config::kSuperJumpBootsDuration;
            break;
        case PowerUpType::SuperScent:
            superScentTimer_ = config::kSuperScentDuration;
            break;
        default:
            break;
    }
}

bool Player::consumeProtectiveCollar() {
    if (protectiveCollarTimer_ <= 0.0f) {
        return false;
    }
    protectiveCollarTimer_ = 0.0f;
    shieldBreakTimer_ = 0.55f;
    return true;
}

void Player::applyProtectedShieldDisplacement(int safeLane, int bounceDirection, float wallX, float fallbackSafeZ) {
    if (bounceDirection != 0) {
        applyLateralBounce(safeLane, bounceDirection, wallX);
        return;
    }
    if (safeLane != currentLane_) {
        beginLaneTransition(clamp(safeLane, config::kMinLaneIndex, config::kMaxLaneIndex));
        position_.x = lerp(position_.x, config::laneToWorldX(safeLane), 0.45f);
    }
    if (fallbackSafeZ > position_.z) {
        position_.z = fallbackSafeZ;
    }
    if (position_.y < surfaceContact_.supportHeight) {
        position_.y = surfaceContact_.supportHeight;
    }
    if (verticalVelocity_ < 0.0f && position_.y <= surfaceContact_.supportHeight + 0.05f) {
        verticalVelocity_ = 0.0f;
    }
}

void Player::applyMudSlow(float durationSeconds) {
    if (durationSeconds > mudSlowTimer_) {
        mudSlowTimer_ = durationSeconds;
    }
    updateLongitudinalSpeed(baseSpeed_, onboardingSpeedScale_);
}

void Player::applySprinklerSlow(float durationSeconds) {
    if (durationSeconds > sprinklerSlowTimer_) {
        sprinklerSlowTimer_ = durationSeconds;
    }
    updateLongitudinalSpeed(baseSpeed_, onboardingSpeedScale_);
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

void Player::update(float dt, float progressiveBaseSpeed, bool ceilingBlocked, const World& world, float onboardingSpeedScale) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    previousPosition_ = position_;
    onboardingSpeedScale_ = clamp(onboardingSpeedScale, 0.50f, 1.0f);

    updateTimers(dt, ceilingBlocked);
    updateLongitudinalSpeed(progressiveBaseSpeed, onboardingSpeedScale_);

    // Corrida automatica continua em -Z independente do FPS
    position_.z -= longitudinalSpeed_ * dt;

    updateLaneMovement(dt);
    updateVerticalPhysicsWithWorld(dt, world);

    const float animRate = (characterType_ == CharacterType::Owner)
        ? 0.92f
        : (mischiefActive_ ? 1.55f : 1.25f);
    animPhase_ += dt * longitudinalSpeed_ * animRate;
    tailPhase_ += dt * (mischiefActive_ ? 18.0f : 10.0f);
}

void Player::applyUndersideBump(float ceilingY) {
    if (verticalVelocity_ > 0.0f) {
        verticalVelocity_ = 0.0f;
    }
    const float maxFeetY = ceilingY - currentHeight() - 0.01f;
    if (position_.y > maxFeetY && maxFeetY >= 0.0f) {
        position_.y = maxFeetY;
    }
}

void Player::applyLateralBounce(int safeLane, int bounceDirection, float wallX) {
    const float minX = config::laneToWorldX(config::kMinLaneIndex);
    const float maxX = config::laneToWorldX(config::kMaxLaneIndex);
    const float clearance = profile_.halfWidth + 0.04f;

    if (bounceDirection < 0) {
        const float safeX = wallX - clearance;
        if (position_.x > safeX) {
            position_.x = safeX;
        }
    } else if (bounceDirection > 0) {
        const float safeX = wallX + clearance;
        if (position_.x < safeX) {
            position_.x = safeX;
        }
    }

    position_.x = clamp(position_.x, minX, maxX);
    currentLane_ = worldXToNearestLane(position_.x);

    const int clampedLane = clamp(safeLane, config::kMinLaneIndex, config::kMaxLaneIndex);
    beginLaneTransition(clampedLane);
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
    surfaceContact_ = SurfaceContact();
    if (grounded_) {
        position_.y = 0.0f;
        verticalVelocity_ = 0.0f;
        jumping_ = false;
        fastFalling_ = false;
        jumpOrigin_ = JumpOrigin::None;
    } else {
        surfaceContact_.grounded = false;
        surfaceContact_.contactType = ContactType::None;
    }
}

void Player::setGroundedSupportForTest(const Vec3& pos, std::uint64_t surfaceId, SurfaceType surfaceType) {
    position_ = pos;
    previousPosition_ = pos;
    const int nearest = worldXToNearestLane(pos.x);
    currentLane_ = nearest;
    targetLane_ = nearest;
    laneStartX_ = pos.x;
    laneTargetX_ = pos.x;
    laneTransitionElapsed_ = 0.0f;
    laneTransitionDuration_ = 0.0f;
    grounded_ = true;
    jumping_ = false;
    fastFalling_ = false;
    jumpOrigin_ = JumpOrigin::None;
    verticalVelocity_ = 0.0f;
    surfaceContact_ = SurfaceContact();
    surfaceContact_.surfaceId = surfaceId;
    surfaceContact_.previousSurfaceId = surfaceId;
    surfaceContact_.surfaceType = surfaceType;
    surfaceContact_.supportHeight = pos.y;
    surfaceContact_.grounded = true;
    surfaceContact_.contactType = ContactType::Support;
}

bool Player::isMischiefReady() const {
    return profile_.supportsMischiefMode && !mischiefActive_ && energy_ >= config::kMischiefActivationCost;
}

float Player::currentHeight() const {
    return ducking_ ? profile_.duckHeight : profile_.normalHeight;
}

float Player::predictedApexY() const {
    if (grounded_ || jumpOrigin_ == JumpOrigin::None) {
        return position_.y;
    }
    return launchHeight_ + SurfaceSystem::computeDiscreteMaxJumpHeight(appliedBoostImpulse_, profile_.gravity);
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

// APRESENTACAO - As tres faixas sao destinos discretos, mas X e continuo.
// smoothstep suaviza a troca de faixa; as colisoes consideram o percurso real.
// A inclinacao visual acompanha a velocidade lateral e nao muda a hitbox.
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
        surfaceContact_ = SurfaceContact();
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
        if (jumpOrigin_ != JumpOrigin::None) {
            landingImpactTimer_ = (jumpOrigin_ == JumpOrigin::Trampoline)
                ? config::kLandingImpactAnimDuration
                : (config::kLandingImpactAnimDuration * 0.65f);
        }
        jumpOrigin_ = JumpOrigin::None;
        surfaceContact_ = SurfaceContact();
        surfaceContact_.contactType = ContactType::Landing;
    } else {
        if (jumpOrigin_ != JumpOrigin::None) {
            timeSinceLaunch_ += dt;
        }
        surfaceContact_.grounded = false;
        surfaceContact_.contactType = ContactType::None;
    }
}

// APRESENTACAO - Euler semi-implicito: primeiro v += g*dt, depois y += v*dt.
// A posicao candidata e entregue a SurfaceSystem para resolver pouso, rampas
// e queda de bordas. Separar integracao e contato permite reutilizar a fisica.
void Player::updateVerticalPhysicsWithWorld(float dt, const World& world) {
    const bool wasGrounded = grounded_;
    const std::uint64_t prevSurfaceId = surfaceContact_.surfaceId;

    if (!grounded_) {
        const float gravityScale = fastFalling_ ? profile_.fastFallGravityScale : 1.0f;
        verticalVelocity_ += profile_.gravity * gravityScale * dt;
        position_.y += verticalVelocity_ * dt;
    }

    VerticalResolutionInput vInput;
    vInput.previousPosition = previousPosition_;
    vInput.tentativePosition = position_;
    vInput.verticalVelocity = verticalVelocity_;
    vInput.halfWidth = profile_.halfWidth;
    vInput.halfLength = profile_.halfLength;
    vInput.entityHeight = currentHeight();
    vInput.wasGrounded = wasGrounded;
    vInput.previousSurfaceId = prevSurfaceId;

    const VerticalResolutionOutput vOut = SurfaceSystem::resolveVerticalMovement(world, vInput);

    position_.y = vOut.resolvedY;
    verticalVelocity_ = vOut.resolvedVerticalVelocity;
    grounded_ = vOut.grounded;
    surfaceContact_ = vOut.contact;

    if (vOut.landedThisStep) {
        landingImpactTimer_ = (jumpOrigin_ == JumpOrigin::Trampoline)
            ? config::kLandingImpactAnimDuration
            : (config::kLandingImpactAnimDuration * 0.65f);
    }

    if (grounded_) {
        jumping_ = false;
        fastFalling_ = false;
        jumpOrigin_ = JumpOrigin::None;
    } else if (jumpOrigin_ != JumpOrigin::None) {
        timeSinceLaunch_ += dt;
    }
}

void Player::updateTimers(float dt, bool ceilingBlocked) {
    ceilingBlocked_ = ceilingBlocked;

    if (landingImpactTimer_ > 0.0f) {
        landingImpactTimer_ -= dt;
        if (landingImpactTimer_ < 0.0f) {
            landingImpactTimer_ = 0.0f;
        }
    }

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

    // Interpolacao visual suave do deslizamento (sem alterar altura fisica da AABB)
    if (ducking_) {
        slideBlend_ = clamp(slideBlend_ + dt / 0.085f, 0.0f, 1.0f);
        slideElapsed_ += dt;
    } else {
        const float exitDuration = grounded_ ? 0.13f : 0.055f;
        slideBlend_ = clamp(slideBlend_ - dt / exitDuration, 0.0f, 1.0f);
        if (slideBlend_ > 0.001f) {
            slideElapsed_ += dt;
        } else {
            slideElapsed_ = 0.0f;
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

    if (favoriteToyCooldownTimer_ > 0.0f) {
        favoriteToyCooldownTimer_ -= dt;
        if (favoriteToyCooldownTimer_ < 0.0f) {
            favoriteToyCooldownTimer_ = 0.0f;
        }
    }

    if (callDogCooldownTimer_ > 0.0f) {
        callDogCooldownTimer_ -= dt;
        if (callDogCooldownTimer_ < 0.0f) {
            callDogCooldownTimer_ = 0.0f;
        }
    }

    if (protectiveCollarTimer_ > 0.0f) {
        protectiveCollarTimer_ -= dt;
        if (protectiveCollarTimer_ < 0.0f) {
            protectiveCollarTimer_ = 0.0f;
        }
    }

    if (superJumpTimer_ > 0.0f) {
        superJumpTimer_ -= dt;
        if (superJumpTimer_ < 0.0f) {
            superJumpTimer_ = 0.0f;
        }
    }

    if (superScentTimer_ > 0.0f) {
        superScentTimer_ -= dt;
        if (superScentTimer_ < 0.0f) {
            superScentTimer_ = 0.0f;
        }
    }

    if (shieldBreakTimer_ > 0.0f) {
        shieldBreakTimer_ -= dt;
        if (shieldBreakTimer_ < 0.0f) {
            shieldBreakTimer_ = 0.0f;
        }
    }

    if (mudSlowTimer_ > 0.0f) {
        mudSlowTimer_ -= dt;
        if (mudSlowTimer_ < 0.0f) {
            mudSlowTimer_ = 0.0f;
        }
    }

    if (sprinklerSlowTimer_ > 0.0f) {
        sprinklerSlowTimer_ -= dt;
        if (sprinklerSlowTimer_ < 0.0f) {
            sprinklerSlowTimer_ = 0.0f;
        }
    }

    if (captureAnimTimer_ > 0.0f) {
        captureAnimTimer_ -= dt;
        if (captureAnimTimer_ < 0.0f) {
            captureAnimTimer_ = 0.0f;
        }
    }
}

void Player::updateLongitudinalSpeed(float progressiveBaseSpeed, float onboardingSpeedScale) {
    const float clampedBase = isFiniteFloat(progressiveBaseSpeed)
        ? clamp(progressiveBaseSpeed, profile_.initialSpeed, profile_.maxBaseSpeed)
        : profile_.initialSpeed;
    baseSpeed_ = clampedBase;

    PlayerSpeedInput spdIn;
    spdIn.progressiveBaseSpeed = baseSpeed_;
    spdIn.initialSpeed = profile_.initialSpeed;
    spdIn.maxBaseSpeed = profile_.maxBaseSpeed;
    spdIn.onboardingSpeedScale = onboardingSpeedScale;
    spdIn.supportsMischiefMode = profile_.supportsMischiefMode;
    spdIn.mischiefActive = mischiefActive_;
    spdIn.collisionRecovering = recovering_;
    spdIn.mudSlowActive = (mudSlowTimer_ > 0.0f);
    spdIn.sprinklerSlowActive = (sprinklerSlowTimer_ > 0.0f);

    longitudinalSpeed_ = SpeedComposer::composePlayerSpeed(spdIn);
}

} // namespace paw
