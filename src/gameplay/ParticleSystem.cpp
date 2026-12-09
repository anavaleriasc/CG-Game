#include "gameplay/ParticleSystem.h"

#include <cmath>

namespace paw {

ParticleSystem::ParticleSystem() : particles_(), nextSlot_(0u) {}

void ParticleSystem::clear() {
    for (std::size_t i = 0; i < particles_.size(); ++i) {
        particles_[i].active = false;
    }
    nextSlot_ = 0u;
}

// APRESENTACAO - Particulas comunicam eventos: quebra, poeira e impactos.
// Cada particula tem posicao, velocidade e vida limitada. Atualizamos seus dados
// aqui; o Renderer transforma esses dados em desenhos, sem alterar as regras.
void ParticleSystem::update(float dt) {
    if (dt <= 0.0f) {
        return;
    }
    for (std::size_t i = 0; i < particles_.size(); ++i) {
        Particle& p = particles_[i];
        if (!p.active) {
            continue;
        }
        p.life += dt;
        if (p.life >= p.maxLife) {
            p.active = false;
            continue;
        }
        p.velocity.y += p.gravity * dt;
        p.position += p.velocity * dt;
        if (p.position.y < 0.02f && p.velocity.y < 0.0f) {
            p.position.y = 0.02f;
            p.velocity.y = -p.velocity.y * 0.28f;
            p.velocity.x *= 0.72f;
            p.velocity.z *= 0.72f;
        }
    }
}

int ParticleSystem::activeCount() const {
    int count = 0;
    for (std::size_t i = 0; i < particles_.size(); ++i) {
        if (particles_[i].active) {
            ++count;
        }
    }
    return count;
}

void ParticleSystem::emitParticle(
    const Vec3& pos,
    const Vec3& vel,
    const Vec3& color,
    float size,
    float maxLife,
    float gravity
) {
    Particle& slot = particles_[nextSlot_];
    nextSlot_ = (nextSlot_ + 1u) % kMaxParticles;

    slot.active = true;
    slot.position = pos;
    slot.velocity = vel;
    slot.color = color;
    slot.size = size;
    slot.life = 0.0f;
    slot.maxLife = (maxLife > 0.05f) ? maxLife : 0.25f;
    slot.gravity = gravity;
}

void ParticleSystem::spawnCardboardBurst(const Vec3& center) {
    for (int i = 0; i < 14; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 14.0f;
        const float spd = 2.0f + 0.6f * static_cast<float>(i % 4);
        emitParticle(
            center + Vec3(0.0f, 0.30f, 0.0f),
            Vec3(std::cos(angle) * spd, 2.8f + 0.5f * static_cast<float>(i % 3), std::sin(angle) * spd - 1.5f),
            (i % 2 == 0) ? Vec3(0.84f, 0.64f, 0.38f) : Vec3(0.72f, 0.52f, 0.28f),
            0.095f,
            0.55f,
            -16.0f
        );
    }
}

void ParticleSystem::spawnObjectDestructionBurst(const Vec3& center, float scale, const Vec3& color) {
    const float effectScale = clamp(scale, 1.0f, 4.0f);
    const float speedScale = std::sqrt(effectScale);
    const int count = static_cast<int>(14.0f * effectScale);
    for (int i = 0; i < count; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(count);
        const float speed = (2.0f + 0.6f * static_cast<float>(i % 4)) * speedScale;
        const float shade = (i % 2 == 0) ? 1.0f : 0.72f;
        emitParticle(
            center + Vec3(0.0f, 0.30f * effectScale, 0.0f),
            Vec3(std::cos(angle) * speed, 2.8f * speedScale + 0.5f * static_cast<float>(i % 3),
                 std::sin(angle) * speed - 1.5f * speedScale),
            color * shade,
            0.095f * speedScale,
            0.55f * speedScale,
            -16.0f
        );
    }
}

void ParticleSystem::spawnBinTumbleSparks(const Vec3& center) {
    for (int i = 0; i < 12; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 12.0f;
        const float spd = 2.3f + 0.45f * static_cast<float>(i % 3);
        emitParticle(
            center + Vec3(0.0f, 0.42f, 0.0f),
            Vec3(std::cos(angle) * spd, 3.1f + 0.4f * static_cast<float>(i % 3), std::sin(angle) * spd - 1.2f),
            (i % 2 == 0) ? Vec3(0.32f, 0.78f, 0.64f) : Vec3(0.95f, 0.85f, 0.32f),
            0.085f,
            0.50f,
            -16.0f
        );
    }
}

void ParticleSystem::spawnLeafScatter(const Vec3& center) {
    for (int i = 0; i < 14; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 14.0f;
        const float spd = 1.8f + 0.5f * static_cast<float>(i % 3);
        const Vec3 col = (i % 3 == 0)
            ? Vec3(0.92f, 0.46f, 0.16f)
            : ((i % 3 == 1) ? Vec3(0.96f, 0.72f, 0.20f) : Vec3(0.74f, 0.32f, 0.16f));
        emitParticle(
            center + Vec3(0.0f, 0.16f, 0.0f),
            Vec3(std::cos(angle) * spd, 2.4f + 0.4f * static_cast<float>(i % 4), std::sin(angle) * spd - 1.0f),
            col,
            0.09f,
            0.72f,
            -7.5f
        );
    }
}

void ParticleSystem::spawnMudSplash(const Vec3& center) {
    for (int i = 0; i < 10; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 10.0f;
        const float spd = 1.5f + 0.4f * static_cast<float>(i % 3);
        emitParticle(
            center + Vec3(0.0f, 0.08f, 0.0f),
            Vec3(std::cos(angle) * spd, 2.6f + 0.3f * static_cast<float>(i % 2), std::sin(angle) * spd),
            Vec3(0.42f, 0.27f, 0.14f),
            0.075f,
            0.42f,
            -18.0f
        );
    }
}

void ParticleSystem::spawnWaterSpray(const Vec3& center) {
    for (int i = 0; i < 12; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 12.0f;
        const float spd = 1.6f + 0.35f * static_cast<float>(i % 3);
        emitParticle(
            center + Vec3(0.0f, 0.35f, 0.0f),
            Vec3(std::cos(angle) * spd, 3.0f + 0.4f * static_cast<float>(i % 3), std::sin(angle) * spd),
            (i % 2 == 0) ? Vec3(0.36f, 0.84f, 0.98f) : Vec3(0.84f, 0.96f, 1.0f),
            0.068f,
            0.45f,
            -14.0f
        );
    }
}

void ParticleSystem::spawnShieldShatter(const Vec3& center) {
    for (int i = 0; i < 16; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 16.0f;
        const float spd = 2.6f + 0.4f * static_cast<float>(i % 3);
        emitParticle(
            center + Vec3(0.0f, 0.45f, 0.0f),
            Vec3(std::cos(angle) * spd, 2.2f + 0.5f * static_cast<float>(i % 4), std::sin(angle) * spd),
            (i % 2 == 0) ? Vec3(0.28f, 0.94f, 0.98f) : Vec3(1.0f, 0.90f, 0.36f),
            0.085f,
            0.52f,
            -10.0f
        );
    }
}

void ParticleSystem::spawnBootieJumpSparkles(const Vec3& center) {
    for (int i = 0; i < 8; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / 8.0f;
        emitParticle(
            center + Vec3(std::cos(angle) * 0.20f, 0.12f, std::sin(angle) * 0.20f),
            Vec3(std::cos(angle) * 0.9f, 0.8f + 0.25f * static_cast<float>(i % 3), std::sin(angle) * 0.9f),
            (i % 2 == 0) ? Vec3(1.0f, 0.88f, 0.32f) : Vec3(0.36f, 0.96f, 0.82f),
            0.065f,
            0.40f,
            -4.0f
        );
    }
}

} // namespace paw

