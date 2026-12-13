#pragma once

#include <array>

#include "math/MathTypes.h"

namespace paw {

struct Particle {
    bool active;
    Vec3 position;
    Vec3 velocity;
    Vec3 color;
    float size;
    float life;
    float maxLife;
    float gravity;

    Particle()
        : active(false),
          position(0.0f, 0.0f, 0.0f),
          velocity(0.0f, 0.0f, 0.0f),
          color(1.0f, 1.0f, 1.0f),
          size(0.08f),
          life(0.0f),
          maxLife(0.5f),
          gravity(-14.0f) {}
};

// Pool fixo sem alocacoes dinamicas no loop principal (ZERO OpenGL).
class ParticleSystem {
public:
    static constexpr std::size_t kMaxParticles = 256u;

    ParticleSystem();

    void clear();
    void update(float dt);

    void spawnCardboardBurst(const Vec3& center);
    void spawnObjectDestructionBurst(const Vec3& center, float scale, const Vec3& color);
    void spawnBinTumbleSparks(const Vec3& center);
    void spawnLeafScatter(const Vec3& center);
    void spawnMudSplash(const Vec3& center);
    void spawnWaterSpray(const Vec3& center);
    void spawnShieldShatter(const Vec3& center);
    void spawnBootieJumpSparkles(const Vec3& center);

    const std::array<Particle, kMaxParticles>& particles() const { return particles_; }
    int activeCount() const;

private:
    void emitParticle(
        const Vec3& pos,
        const Vec3& vel,
        const Vec3& color,
        float size,
        float maxLife,
        float gravity
    );

    std::array<Particle, kMaxParticles> particles_;
    std::size_t nextSlot_;
};

} // namespace paw

