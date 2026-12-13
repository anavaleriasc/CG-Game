#pragma once

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "math/MathTypes.h"

namespace paw {

class Camera {
public:
    Camera();

    void reset(const Vec3& playerPos, float supportHeight = 0.0f);
    void snapToTarget(const Vec3& playerPos, float supportHeight = 0.0f);
    void update(
        float dt,
        const Vec3& playerPos,
        float supportHeight = 0.0f,
        float pursuitTensionTarget = 0.0f,
        bool boostedJump = false,
        float speedFovFactor = 0.0f
    );

    void triggerShake(float amplitude = 0.09f, float duration = 0.22f);
    Vec3 shakeOffset() const;

    void setMode(CameraMode mode);
    void setGameMode(GameMode gameMode);
    CameraMode cycleMode();
    void setAspect(float aspect);

    CameraMode mode() const { return mode_; }
    GameMode gameMode() const { return gameMode_; }
    const Vec3& position() const { return position_; }
    const Vec3& target() const { return target_; }
    const Vec3& up() const { return up_; }
    float fovY() const { return fovY_; }
    float aspect() const { return aspect_; }
    float nearPlane() const { return nearPlane_; }
    float farPlane() const { return farPlane_; }

private:
    void computeDesiredPose(
        const Vec3& playerPos,
        float smoothedSupportY,
        Vec3& outPosition,
        Vec3& outTarget
    ) const;

    CameraMode mode_;
    GameMode gameMode_;
    Vec3 position_;
    Vec3 target_;
    Vec3 up_;
    float smoothedSupportY_;
    float pursuitTension_;
    float boostedAirFactor_;
    float fovY_;
    float aspect_;
    float nearPlane_;
    float farPlane_;
    float shakeTimer_;
    float shakeDuration_;
    float shakeAmplitude_;
    float shakePhase_;
    bool initialized_;
};

} // namespace paw
