#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {
namespace nav {

// Utilitarios matematicos e de percepcao de pista compartilhados entre OwnerAI e DogAI
// (zero dependencias de OpenGL ou renderizacao).

struct LaneObstacleAssessment {
    bool blocked;
    float clearanceDistance;
    std::uint64_t nearestObstacleId;
    ObstacleType nearestObstacleType;
    bool hasPassableNarrowGate;
    float narrowGateDistance;

    LaneObstacleAssessment()
        : blocked(false),
          clearanceDistance(1000.0f),
          nearestObstacleId(0),
          nearestObstacleType(ObstacleType::LowJumpable),
          hasPassableNarrowGate(false),
          narrowGateDistance(1000.0f) {}
};

inline int laneToArrayIndex(int lane) {
    return clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex) + 1;
}

inline int worldXToNearestLane(float x) {
    const float raw = x / config::kLaneWidth;
    const int rounded = static_cast<int>(std::floor(raw + 0.5f));
    return clamp(rounded, config::kMinLaneIndex, config::kMaxLaneIndex);
}

inline float smoothstep01(float t) {
    const float u = clamp(t, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

inline float moveToward(float current, float target, float maxDelta) {
    if (current < target) {
        return (current + maxDelta < target) ? (current + maxDelta) : target;
    }
    if (current > target) {
        return (current - maxDelta > target) ? (current - maxDelta) : target;
    }
    return target;
}

// Avalia geometricamente em 3D (X, Y, Z) quais faixas estao bloqueadas para um agente
// de altura `entityHeight` e meia-largura `halfWidth` dentro de um horizonte limitado.
// Tambem identifica passagens exclusivas (NARROW_PASSAGE) transitaveis quando a altura
// do agente e menor que o vao inferior (ex.: cachorro 0,65m < 0,82m).
inline void evaluateLanesWithinHorizon(
    const World& world,
    float entityZ,
    float halfWidth,
    float halfLength,
    float entityHeight,
    float horizon,
    std::array<LaneObstacleAssessment, 3>& outAssessments
) {
    for (int i = 0; i < 3; ++i) {
        outAssessments[static_cast<std::size_t>(i)] = LaneObstacleAssessment();
        outAssessments[static_cast<std::size_t>(i)].clearanceDistance = horizon + 6.0f;
        outAssessments[static_cast<std::size_t>(i)].narrowGateDistance = horizon + 6.0f;
    }

    const float frontZ = entityZ - halfLength;
    const float backZ = entityZ + halfLength;
    const float scanMinZ = frontZ - horizon;
    const float scanMaxZ = backZ;

    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < scanMinZ || seg.zFront > scanMaxZ) {
            continue;
        }

        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            const Obstacle& obs = seg.obstacles[o];

            // Respeita estritamente o horizonte de percepcao (sem conhecimento onisciente)
            if (obs.bounds.max.z < scanMinZ || obs.bounds.min.z > scanMaxZ) {
                continue;
            }

            const float distAhead = frontZ - obs.bounds.max.z;
            const float clampedDist = (distAhead > 0.0f) ? distAhead : 0.0f;
            const bool interceptsVertically =
                (obs.bounds.max.y >= 0.0f && obs.bounds.min.y <= entityHeight);

            for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
                const float lx = config::laneToWorldX(lane);
                const float laneMinX = lx - halfWidth;
                const float laneMaxX = lx + halfWidth;
                if (obs.bounds.max.x < laneMinX || obs.bounds.min.x > laneMaxX) {
                    continue;
                }

                LaneObstacleAssessment& info =
                    outAssessments[static_cast<std::size_t>(laneToArrayIndex(lane))];

                if (interceptsVertically) {
                    if (!info.blocked || clampedDist < info.clearanceDistance) {
                        info.blocked = true;
                        info.clearanceDistance = clampedDist;
                        info.nearestObstacleId = obs.id;
                        info.nearestObstacleType = obs.type;
                    }
                } else if (obs.type == ObstacleType::NarrowPassage && distAhead >= 0.0f) {
                    // Abertura inferior geometricamente transitavel para este agente (ex.: cachorro)
                    if (!info.hasPassableNarrowGate || clampedDist < info.narrowGateDistance) {
                        info.hasPassableNarrowGate = true;
                        info.narrowGateDistance = clampedDist;
                    }
                }
            }
        }
    }
}

} // namespace nav
} // namespace paw
