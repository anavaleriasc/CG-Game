#pragma once

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "math/MathTypes.h"

namespace paw {

class Camera {
public:
    Camera();

    void reset(const Vec3& playerPos);
    void snapToTarget(const Vec3& playerPos);
    void update(float dt, const Vec3& playerPos);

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
        Vec3& outPosition,
        Vec3& outTarget
    ) const;

    CameraMode mode_;
    GameMode gameMode_;
    Vec3 position_;
    Vec3 target_;
    Vec3 up_;
    float fovY_;
    float aspect_;
    float nearPlane_;
    float farPlane_;
    bool initialized_;
};

} // namespace paw
