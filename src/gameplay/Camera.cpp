#include "gameplay/Camera.h"

namespace paw {

Camera::Camera()
    : mode_(CameraMode::ThirdPerson),
      gameMode_(GameMode::Escape),
      position_(0.0f, config::kCamThirdPersonOffsetY, config::kCamThirdPersonOffsetZ),
      target_(0.0f, config::kCamThirdPersonLookY, -config::kCamThirdPersonLookAheadZ),
      up_(0.0f, 1.0f, 0.0f),
      fovY_(config::kCameraFovY),
      aspect_(static_cast<float>(config::kWindowWidth) / static_cast<float>(config::kWindowHeight)),
      nearPlane_(config::kCameraNearPlane),
      farPlane_(config::kCameraFarPlane),
      initialized_(false) {}

void Camera::reset(const Vec3& playerPos) {
    snapToTarget(playerPos);
}

void Camera::snapToTarget(const Vec3& playerPos) {
    computeDesiredPose(playerPos, position_, target_);
    initialized_ = true;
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

void Camera::update(float dt, const Vec3& playerPos) {
    Vec3 desiredPos;
    Vec3 desiredTarget;
    computeDesiredPose(playerPos, desiredPos, desiredTarget);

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
    Vec3& outPosition,
    Vec3& outTarget
) const {
    const bool isRescue = (gameMode_ == GameMode::Rescue);

    switch (mode_) {
        case CameraMode::SideChase: {
            outPosition = Vec3(
                config::kCamSideOffsetX,
                config::kCamSideOffsetY,
                playerPos.z + config::kCamSideOffsetZ
            );
            outTarget = Vec3(
                playerPos.x * 0.25f,
                config::kCamSideLookY,
                playerPos.z + (isRescue ? config::kCamRescueSideLookOffsetZ : config::kCamSideLookOffsetZ)
            );
            break;
        }
        case CameraMode::HighOverview: {
            outPosition = Vec3(
                playerPos.x * 0.25f + config::kCamHighOffsetX,
                config::kCamHighOffsetY,
                playerPos.z + config::kCamHighOffsetZ
            );
            outTarget = Vec3(
                playerPos.x * 0.15f,
                config::kCamHighLookY,
                playerPos.z - (isRescue ? config::kCamRescueHighLookAheadZ : config::kCamHighLookAheadZ)
            );
            break;
        }
        case CameraMode::ThirdPerson:
        default: {
            if (isRescue) {
                // Perfil de camera do Modo Resgate: atras e acima da tutora,
                // destacando-a e mantendo o cachorro e os obstaculos visiveis a frente.
                const float followX = playerPos.x * config::kCamRescueFollowXScale;
                const float followY = playerPos.y * config::kCamRescueFollowYScale;
                outPosition = Vec3(
                    followX + config::kCamRescueOffsetX,
                    config::kCamRescueOffsetY + followY,
                    playerPos.z + config::kCamRescueOffsetZ
                );
                outTarget = Vec3(
                    playerPos.x * config::kCamRescueTargetXScale,
                    config::kCamRescueLookY + playerPos.y * config::kCamRescueTargetYScale,
                    playerPos.z - config::kCamRescueLookAheadZ
                );
            } else {
                // Perfil original do Modo Fuga (preservado integralmente)
                const float followX = playerPos.x * config::kCamThirdPersonFollowXScale;
                const float followY = playerPos.y * config::kCamThirdPersonFollowYScale;
                outPosition = Vec3(
                    followX + config::kCamThirdPersonOffsetX,
                    config::kCamThirdPersonOffsetY + followY,
                    playerPos.z + config::kCamThirdPersonOffsetZ
                );
                outTarget = Vec3(
                    playerPos.x * config::kCamThirdPersonTargetXScale,
                    config::kCamThirdPersonLookY + playerPos.y * config::kCamThirdPersonTargetYScale,
                    playerPos.z - config::kCamThirdPersonLookAheadZ
                );
            }
            break;
        }
    }
}

} // namespace paw
