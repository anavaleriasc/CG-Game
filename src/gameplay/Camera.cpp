#include "gameplay/Camera.h"

#include <cmath>

namespace paw {

Camera::Camera()
    : mode_(CameraMode::ThirdPerson),
      gameMode_(GameMode::Escape),
      position_(0.0f, config::kCamThirdPersonOffsetY, config::kCamThirdPersonOffsetZ),
      target_(0.0f, config::kCamThirdPersonLookY, -config::kCamThirdPersonLookAheadZ),
      up_(0.0f, 1.0f, 0.0f),
      smoothedSupportY_(0.0f),
      pursuitTension_(0.0f),
      boostedAirFactor_(0.0f),
      fovY_(config::kCameraFovY),
      aspect_(static_cast<float>(config::kWindowWidth) / static_cast<float>(config::kWindowHeight)),
      nearPlane_(config::kCameraNearPlane),
      farPlane_(config::kCameraFarPlane),
      shakeTimer_(0.0f),
      shakeDuration_(0.0f),
      shakeAmplitude_(0.0f),
      shakePhase_(0.0f),
      initialized_(false) {}

void Camera::reset(const Vec3& playerPos, float supportHeight) {
    snapToTarget(playerPos, supportHeight);
}

void Camera::snapToTarget(const Vec3& playerPos, float supportHeight) {
    smoothedSupportY_ = isFiniteFloat(supportHeight) ? clamp(supportHeight, 0.0f, 12.0f) : 0.0f;
    pursuitTension_ = 0.0f;
    boostedAirFactor_ = 0.0f;
    fovY_ = config::kCameraFovY;
    shakeTimer_ = 0.0f;
    shakeDuration_ = 0.0f;
    shakeAmplitude_ = 0.0f;
    shakePhase_ = 0.0f;
    computeDesiredPose(playerPos, smoothedSupportY_, position_, target_);
    initialized_ = true;
}

void Camera::triggerShake(float amplitude, float duration) {
    if (!isFiniteFloat(amplitude) || !isFiniteFloat(duration) || amplitude <= 0.0f || duration <= 0.0f) {
        return;
    }
    shakeAmplitude_ = clamp(amplitude, 0.0f, 0.16f);
    shakeDuration_ = clamp(duration, 0.05f, 0.45f);
    shakeTimer_ = shakeDuration_;
}

Vec3 Camera::shakeOffset() const {
    if (shakeTimer_ <= 0.0f || shakeDuration_ <= kEpsilon || shakeAmplitude_ <= 0.0f) {
        return Vec3(0.0f, 0.0f, 0.0f);
    }
    const float fade = clamp(shakeTimer_ / shakeDuration_, 0.0f, 1.0f);
    const float amp = shakeAmplitude_ * fade * fade;
    return Vec3(
        std::sin(shakePhase_ * 42.0f) * amp,
        std::cos(shakePhase_ * 54.0f) * amp * 0.65f,
        0.0f
    );
}

void Camera::setMode(CameraMode mode) {
    mode_ = mode;
}

void Camera::setGameMode(GameMode gameMode) {
    gameMode_ = gameMode;
}

CameraMode Camera::cycleMode() {
    switch (mode_) {
        case CameraMode::ThirdPerson:
            mode_ = CameraMode::SideChase;
            break;
        case CameraMode::SideChase:
            mode_ = CameraMode::HighOverview;
            break;
        case CameraMode::HighOverview:
        default:
            mode_ = CameraMode::ThirdPerson;
            break;
    }
    return mode_;
}

// APRESENTACAO - A camera calcula uma pose desejada e se aproxima suavemente dela.
// O amortecimento exponencial usa dt, evitando uma suavizacao dependente do FPS.
// Altura da superficie, velocidade e salto impulsionado ajustam enquadramento/FOV;
// a camera nao participa das colisoes nem modifica o movimento do jogador.
void Camera::update(
    float dt,
    const Vec3& playerPos,
    float supportHeight,
    float pursuitTensionTarget,
    bool boostedJump,
    float speedFovFactor
) {
    const float safeSupportY = isFiniteFloat(supportHeight) ? clamp(supportHeight, 0.0f, 12.0f) : 0.0f;
    const float safePursuit = isFiniteFloat(pursuitTensionTarget) ? clamp(pursuitTensionTarget, 0.0f, 1.0f) : 0.0f;
    const float safeFovFactor = isFiniteFloat(speedFovFactor) ? clamp(speedFovFactor, 0.0f, 1.0f) : 0.0f;
    const float targetBoostFactor = boostedJump ? 1.0f : 0.0f;
    const float desiredFov = config::kCameraFovY + safeFovFactor * config::kCameraSpeedFovBonus;

    if (shakeTimer_ > 0.0f && dt > 0.0f) {
        shakeTimer_ = (shakeTimer_ > dt) ? (shakeTimer_ - dt) : 0.0f;
        shakePhase_ += dt;
    }

    if (!initialized_) {
        smoothedSupportY_ = safeSupportY;
        pursuitTension_ = safePursuit;
        boostedAirFactor_ = targetBoostFactor;
        fovY_ = desiredFov;
    } else {
        smoothedSupportY_ = expDamp(smoothedSupportY_, safeSupportY, config::kCameraSupportDampY, dt);
        pursuitTension_ = expDamp(pursuitTension_, safePursuit, config::kCameraPursuitDamp, dt);
        const float boostRate = boostedJump ? config::kCamBoostedAirDampUp : config::kCamBoostedAirDampDown;
        boostedAirFactor_ = expDamp(boostedAirFactor_, targetBoostFactor, boostRate, dt);
        fovY_ = expDamp(fovY_, desiredFov, config::kCameraFovDamp, dt);
    }

    Vec3 desiredPos;
    Vec3 desiredTarget;
    computeDesiredPose(playerPos, smoothedSupportY_, desiredPos, desiredTarget);

    if (!initialized_) {
        position_ = desiredPos;
        target_ = desiredTarget;
        initialized_ = true;
        return;
    }

    position_.x = expDamp(position_.x, desiredPos.x, config::kCameraPosDampX, dt);
    position_.y = expDamp(position_.y, desiredPos.y, config::kCameraPosDampY, dt);
    position_.z = expDamp(position_.z, desiredPos.z, config::kCameraPosDampZ, dt);

    target_.x = expDamp(target_.x, desiredTarget.x, config::kCameraTargetDamp, dt);
    target_.y = expDamp(target_.y, desiredTarget.y, config::kCameraPosDampY, dt);
    target_.z = expDamp(target_.z, desiredTarget.z, config::kCameraPosDampZ, dt);
}

void Camera::setAspect(float aspect) {
    if (isFiniteFloat(aspect) && aspect > kEpsilon) {
        aspect_ = aspect;
    }
}

void Camera::computeDesiredPose(
    const Vec3& playerPos,
    float smoothedSupportY,
    Vec3& outPosition,
    Vec3& outTarget
) const {
    const bool isRescue = (gameMode_ == GameMode::Rescue);
    // Separa a altura de sustentacao (rampa/plataforma) do deslocamento do salto.
    // Em saltos impulsionados por trampolim, acompanha suavemente ate ~5.5m e afasta ligeiramente
    // para exibir o muro a frente e a regiao de aterrissagem sem mudanca brusca de FOV (Secao 21).
    const float jumpDeltaY = clamp(playerPos.y - smoothedSupportY, -1.5f, 5.5f);
    const float boostYBonus = boostedAirFactor_ * config::kCamBoostedOffsetY;
    const float boostZBonus = boostedAirFactor_ * config::kCamBoostedOffsetZ;
    const float boostLookBonus = boostedAirFactor_ * config::kCamBoostedLookYBonus;

    switch (mode_) {
        case CameraMode::SideChase: {
            const float elevY = smoothedSupportY * config::kCamSideSupportYScale +
                                jumpDeltaY * lerp(0.18f, 0.42f, boostedAirFactor_);
            outPosition = Vec3(
                config::kCamSideOffsetX + boostedAirFactor_ * 1.4f,
                config::kCamSideOffsetY + elevY + boostYBonus * 0.4f,
                playerPos.z + config::kCamSideOffsetZ
            );
            outTarget = Vec3(
                playerPos.x * 0.25f,
                config::kCamSideLookY + smoothedSupportY * 0.85f + jumpDeltaY * lerp(0.12f, 0.34f, boostedAirFactor_),
                playerPos.z + (isRescue ? config::kCamRescueSideLookOffsetZ : config::kCamSideLookOffsetZ)
            );
            break;
        }
        case CameraMode::HighOverview: {
            const float elevY = smoothedSupportY * config::kCamHighSupportYScale +
                                jumpDeltaY * 0.22f * boostedAirFactor_;
            outPosition = Vec3(
                playerPos.x * 0.25f + config::kCamHighOffsetX,
                config::kCamHighOffsetY + elevY + boostYBonus * 0.5f,
                playerPos.z + config::kCamHighOffsetZ + boostZBonus * 0.5f
            );
            outTarget = Vec3(
                playerPos.x * 0.15f,
                config::kCamHighLookY + smoothedSupportY * 0.60f + boostLookBonus * 0.5f,
                playerPos.z - (isRescue ? config::kCamRescueHighLookAheadZ : config::kCamHighLookAheadZ)
            );
            break;
        }
        case CameraMode::ThirdPerson:
        default: {
            if (isRescue) {
                const float followX = playerPos.x * config::kCamRescueFollowXScale;
                const float jumpYScale = lerp(config::kCamRescueFollowYScale, 0.46f, boostedAirFactor_);
                const float targetYScale = lerp(config::kCamRescueTargetYScale, 0.32f, boostedAirFactor_);
                const float followY = smoothedSupportY * config::kCamRescueSupportYScale +
                                      jumpDeltaY * jumpYScale;
                outPosition = Vec3(
                    followX + config::kCamRescueOffsetX,
                    config::kCamRescueOffsetY + followY + boostYBonus,
                    playerPos.z + config::kCamRescueOffsetZ + boostZBonus
                );
                outTarget = Vec3(
                    playerPos.x * config::kCamRescueTargetXScale,
                    config::kCamRescueLookY + smoothedSupportY * 0.90f + jumpDeltaY * targetYScale + boostLookBonus,
                    playerPos.z - config::kCamRescueLookAheadZ
                );
            } else {
                // Perfil do Modo Fuga preservado no chao (smoothedSupportY = 0, pursuitTension = 0, boostedAirFactor = 0)
                const float followX = playerPos.x * config::kCamThirdPersonFollowXScale;
                const float jumpYScale = lerp(config::kCamThirdPersonFollowYScale, 0.46f, boostedAirFactor_);
                const float targetYScale = lerp(config::kCamThirdPersonTargetYScale, 0.32f, boostedAirFactor_);
                const float followY = smoothedSupportY * config::kCamThirdPersonSupportYScale +
                                      jumpDeltaY * jumpYScale;
                outPosition = Vec3(
                    followX + config::kCamThirdPersonOffsetX,
                    config::kCamThirdPersonOffsetY + followY +
                        pursuitTension_ * config::kCamEscapePursuitOffsetY + boostYBonus,
                    playerPos.z + config::kCamThirdPersonOffsetZ +
                        pursuitTension_ * config::kCamEscapePursuitOffsetZ + boostZBonus
                );
                outTarget = Vec3(
                    playerPos.x * config::kCamThirdPersonTargetXScale,
                    config::kCamThirdPersonLookY + smoothedSupportY * 0.90f + jumpDeltaY * targetYScale + boostLookBonus,
                    playerPos.z - config::kCamThirdPersonLookAheadZ
                );
            }
            break;
        }
    }
}

} // namespace paw
