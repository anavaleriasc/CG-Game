#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"
#include "math/MathTypes.h"

namespace paw {
namespace nav {

// Utilitarios matematicos e de percepcao local 3D (incluindo rampas e plataformas)
// compartilhados entre OwnerAI e DogAI (ZERO dependencias de OpenGL).

struct LaneObstacleAssessment {
    bool blocked;
    float clearanceDistance;
    std::uint64_t nearestObstacleId;
    ObstacleType nearestObstacleType;
    bool hasPassableNarrowGate;
    float narrowGateDistance;

    // Informacoes verticais locais (Fase 3.3)
    bool hasAccessibleRamp;
    float rampDistance;
    float rampEndHeight;
    bool hasSameHeightPlatform;
    bool impliesDropOff;
    bool hasOverheadObstacle;

    // Informacoes de trampolim (Fase 3.4)
    bool hasTrampoline;
    float trampolineDistance;

    LaneObstacleAssessment()
        : blocked(false),
          clearanceDistance(1000.0f),
          nearestObstacleId(0),
          nearestObstacleType(ObstacleType::LowJumpable),
          hasPassableNarrowGate(false),
          narrowGateDistance(1000.0f),
          hasAccessibleRamp(false),
          rampDistance(1000.0f),
          rampEndHeight(0.0f),
          hasSameHeightPlatform(false),
          impliesDropOff(false),
          hasOverheadObstacle(false),
          hasTrampoline(false),
          trampolineDistance(1000.0f) {}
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

// Verifica se existe uma rampa acessivel imediatamente conectada a entrada (zBack) de um veiculo
// transitavel na mesma faixa dentro do horizonte, permitindo que a IA suba em vez de desviar.
inline bool hasAccessibleRampLeadingToVehicle(
    const World& world,
    const Obstacle& vehicleObs,
    float entityZ,
    float entityY,
    float halfLength
) {
    if (vehicleObs.type != ObstacleType::WalkableVehicle) {
        return false;
    }
    const float vehicleEntryZ = vehicleObs.bounds.max.z;
    const float vehicleTopY = vehicleObs.bounds.max.y;
    const std::vector<Segment>& segments = world.segments();

    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < vehicleEntryZ - 6.0f || seg.zFront > vehicleEntryZ + 12.0f) {
            continue;
        }
        for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
            const WalkableSurface& surf = seg.surfaces[i];
            if (!surf.active || surf.type != SurfaceType::Ramp) {
                continue;
            }
            if (surf.lane != vehicleObs.lane) {
                continue;
            }
            // Continuidade geometrica: saida da rampa (zFront, endHeight) conecta-se ao veiculo
            const bool seamConnected =
                (std::fabs(surf.zFront - vehicleEntryZ) <= 0.65f) &&
                (std::fabs(surf.endHeight - vehicleTopY) <= 0.25f);
            if (!seamConnected) {
                continue;
            }
            // Acessivel se o agente esta antes da rampa (na altura inicial) OU ja subindo a rampa
            const bool beforeRampAtEntryHeight =
                (entityZ + halfLength >= surf.zBack - 0.5f) &&
                (std::fabs(entityY - surf.startHeight) <= config::kRampSideStepMax);
            const bool alreadyOnRamp =
                (entityZ <= surf.zBack + halfLength && entityZ >= surf.zFront - halfLength) &&
                (entityY >= surf.heightAtZ(entityZ) - config::kRampSideStepMax);
            if (beforeRampAtEntryHeight || alreadyOnRamp) {
                return true;
            }
        }
    }
    return false;
}

// Avalia geometricamente em 3D (X, Y, Z) quais faixas estao bloqueadas, livres no chao,
// com rampa acessivel, com plataforma na altura atual ou implicando descida natural,
// estritamente dentro de um horizonte local limitado.
inline void evaluateLanesWithinHorizon(
    const World& world,
    float entityZ,
    float halfWidth,
    float halfLength,
    float entityHeight,
    float horizon,
    std::array<LaneObstacleAssessment, 3>& outAssessments,
    float entityY = 0.0f
) {
    for (int i = 0; i < 3; ++i) {
        outAssessments[static_cast<std::size_t>(i)] = LaneObstacleAssessment();
        outAssessments[static_cast<std::size_t>(i)].clearanceDistance = horizon + 6.0f;
        outAssessments[static_cast<std::size_t>(i)].narrowGateDistance = horizon + 6.0f;
        outAssessments[static_cast<std::size_t>(i)].rampDistance = horizon + 6.0f;
        outAssessments[static_cast<std::size_t>(i)].trampolineDistance = horizon + 6.0f;
    }

    const float frontZ = entityZ - halfLength;
    const float backZ = entityZ + halfLength;
    const float scanMinZ = frontZ - horizon;
    const float scanMaxZ = backZ;
    const float entityTopY = entityY + entityHeight;

    const std::vector<Segment>& segments = world.segments();

    // 1. Avalia superficies transitaveis (rampas e plataformas) no horizonte local
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < scanMinZ - 6.0f || seg.zFront > scanMaxZ + 6.0f) {
            continue;
        }
        for (std::size_t r = 0; r < seg.surfaces.size(); ++r) {
            const WalkableSurface& surf = seg.surfaces[r];
            if (!surf.active) {
                continue;
            }
            if (surf.zBack < scanMinZ || surf.zFront > scanMaxZ) {
                continue;
            }
            const int idx = laneToArrayIndex(surf.lane);
            LaneObstacleAssessment& info = outAssessments[static_cast<std::size_t>(idx)];
            const float distAhead = frontZ - surf.zBack;
            const float clampedDist = (distAhead > 0.0f) ? distAhead : 0.0f;

            if (surf.type == SurfaceType::Ramp) {
                const bool approachingEntry =
                    (entityZ >= surf.zBack - halfLength * 0.5f) &&
                    (std::fabs(entityY - surf.startHeight) <= config::kRampSideStepMax);
                const bool ridingRamp =
                    (entityZ <= surf.zBack + halfLength && entityZ >= surf.zFront - halfLength) &&
                    (entityY >= surf.heightAtZ(entityZ) - config::kRampSideStepMax);

                if (approachingEntry || ridingRamp) {
                    if (!info.hasAccessibleRamp || clampedDist < info.rampDistance) {
                        info.hasAccessibleRamp = true;
                        info.rampDistance = clampedDist;
                        info.rampEndHeight = surf.endHeight;
                    }
                } else {
                    // Corpo solido lateral de uma rampa alta em relacao a altura atual do agente
                    const float localRampY = surf.heightAtZ(entityZ);
                    if (entityY < localRampY - config::kRampSideStepMax) {
                        if (!info.blocked || clampedDist < info.clearanceDistance) {
                            info.blocked = true;
                            info.clearanceDistance = clampedDist;
                            info.nearestObstacleId = surf.id;
                            info.nearestObstacleType = ObstacleType::WalkableVehicle;
                        }
                    }
                }
            } else if (surf.type == SurfaceType::FlatPlatform) {
                if (std::fabs(entityY - surf.endHeight) <= config::kPlatformStepUpTolerance) {
                    info.hasSameHeightPlatform = true;
                }
            }
        }
        // Reconhecimento local de trampolins no horizonte (Fase 3.4)
        for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
            const Trampoline& tramp = seg.trampolines[t];
            if (!tramp.active) {
                continue;
            }
            if (tramp.activePadBounds.max.z < scanMinZ || tramp.activePadBounds.min.z > scanMaxZ) {
                continue;
            }
            if (std::fabs(entityY - tramp.baseY) <= 0.45f) {
                const int idx = laneToArrayIndex(tramp.lane);
                LaneObstacleAssessment& info = outAssessments[static_cast<std::size_t>(idx)];
                const float distAhead = frontZ - tramp.activePadBounds.max.z;
                const float clampedDist = (distAhead > 0.0f) ? distAhead : 0.0f;
                if (!info.hasTrampoline || clampedDist < info.trampolineDistance) {
                    info.hasTrampoline = true;
                    info.trampolineDistance = clampedDist;
                }
            }
        }
    }

    // 2. Avalia obstaculos solidos e veiculos considerando a altura atual (entityY) e rampas conectadas
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < scanMinZ - 6.0f || seg.zFront > scanMaxZ + 6.0f) {
            continue;
        }

        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            const Obstacle& obs = seg.obstacles[o];
            if (obs.destroyed) {
                continue;
            }

            if (obs.bounds.max.z < scanMinZ || obs.bounds.min.z > scanMaxZ) {
                continue;
            }

            const float distAhead = frontZ - obs.bounds.max.z;
            const float clampedDist = (distAhead > 0.0f) ? distAhead : 0.0f;

            // Se o personagem ja esta apoiado/acima do teto de um veiculo transitavel,
            // ou acessando-o diretamente por uma rampa conectada, ele NAO e obstaculo bloqueante!
            if (obs.type == ObstacleType::WalkableVehicle) {
                if (entityY >= obs.bounds.max.y - config::kPlatformSurfaceGraceHeight) {
                    const int idx = laneToArrayIndex(obs.lane);
                    outAssessments[static_cast<std::size_t>(idx)].hasSameHeightPlatform = true;
                    continue;
                }
                if (hasAccessibleRampLeadingToVehicle(world, obs, entityZ, entityY, halfLength)) {
                    continue;
                }
            }

            const bool interceptsVertically =
                (obs.bounds.max.y > entityY + 0.05f && obs.bounds.min.y < entityTopY);
            const bool isOverheadAbove = (obs.bounds.min.y >= entityTopY);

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
                } else {
                    if (isOverheadAbove) {
                        info.hasOverheadObstacle = true;
                    }
                    if (obs.type == ObstacleType::NarrowPassage && distAhead >= 0.0f && entityY <= 0.25f) {
                        if (!info.hasPassableNarrowGate || clampedDist < info.narrowGateDistance) {
                            info.hasPassableNarrowGate = true;
                            info.narrowGateDistance = clampedDist;
                        }
                    }
                }
            }
        }

        for (std::size_t d = 0; d < seg.dynamicProps.size(); ++d) {
            const DynamicProp& prop = seg.dynamicProps[d];
            if (prop.destroyed || !prop.activeHazard) {
                continue;
            }
            if (prop.type != DynamicPropType::TimedGate && prop.type != DynamicPropType::RollingBall) {
                continue;
            }
            if (prop.bounds.max.z < scanMinZ || prop.bounds.min.z > scanMaxZ) {
                continue;
            }
            const float distAhead = frontZ - prop.bounds.max.z;
            const float clampedDist = (distAhead > 0.0f) ? distAhead : 0.0f;
            for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
                const float lx = config::laneToWorldX(lane);
                if (prop.bounds.max.x < lx - halfWidth || prop.bounds.min.x > lx + halfWidth) {
                    continue;
                }
                LaneObstacleAssessment& info =
                    outAssessments[static_cast<std::size_t>(laneToArrayIndex(lane))];
                if (!info.blocked || clampedDist < info.clearanceDistance) {
                    info.blocked = true;
                    info.clearanceDistance = clampedDist;
                    info.nearestObstacleId = prop.id;
                    info.nearestObstacleType = (prop.type == DynamicPropType::TimedGate)
                        ? ObstacleType::HighBlocking
                        : ObstacleType::LowJumpable;
                }
            }
        }
    }

    // 3. Sinaliza faixas que implicam descida natural quando o agente esta em plataforma elevada
    if (entityY > 0.35f) {
        for (int i = 0; i < 3; ++i) {
            LaneObstacleAssessment& info = outAssessments[static_cast<std::size_t>(i)];
            if (!info.blocked && !info.hasSameHeightPlatform && !info.hasAccessibleRamp) {
                info.impliesDropOff = true;
            }
        }
    }
}

} // namespace nav
} // namespace paw
