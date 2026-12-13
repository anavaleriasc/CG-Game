#include "gameplay/WalkableSurface.h"

#include <cmath>

#include "gameplay/World.h"

namespace paw {

WalkableSurface WalkableSurface::makeGround() {
    WalkableSurface s;
    s.id = 0;
    s.segmentId = -1;
    s.ownerObstacleId = 0;
    s.lane = 0;
    s.type = SurfaceType::Ground;
    s.minX = -1000.0f;
    s.maxX = 1000.0f;
    s.zFront = -1000000.0f;
    s.zBack = 1000000.0f;
    s.startHeight = 0.0f;
    s.endHeight = 0.0f;
    s.normal = Vec3(0.0f, 1.0f, 0.0f);
    s.slopeAngleRadians = 0.0f;
    s.active = true;
    return s;
}

WalkableSurface WalkableSurface::makeFlatPlatform(
    std::uint64_t id,
    int segmentId,
    std::uint64_t ownerObstacleId,
    int lane,
    float centerX,
    float width,
    float zFront,
    float zBack,
    float height
) {
    WalkableSurface s;
    s.id = id;
    s.segmentId = segmentId;
    s.ownerObstacleId = ownerObstacleId;
    s.lane = lane;
    s.type = SurfaceType::FlatPlatform;
    const float halfW = width * 0.5f;
    s.minX = centerX - halfW;
    s.maxX = centerX + halfW;
    s.zFront = (zFront < zBack) ? zFront : zBack;
    s.zBack = (zBack > zFront) ? zBack : zFront;
    s.startHeight = height;
    s.endHeight = height;
    s.normal = Vec3(0.0f, 1.0f, 0.0f);
    s.slopeAngleRadians = 0.0f;
    s.active = true;
    return s;
}

WalkableSurface WalkableSurface::makeRamp(
    std::uint64_t id,
    int segmentId,
    int lane,
    float centerX,
    float width,
    float zFront,
    float zBack,
    float startHeight,
    float endHeight
) {
    WalkableSurface s;
    s.id = id;
    s.segmentId = segmentId;
    s.ownerObstacleId = 0;
    s.lane = lane;
    s.type = SurfaceType::Ramp;
    const float halfW = width * 0.5f;
    s.minX = centerX - halfW;
    s.maxX = centerX + halfW;
    s.zFront = (zFront < zBack) ? zFront : zBack;
    s.zBack = (zBack > zFront) ? zBack : zFront;
    s.startHeight = startHeight;
    s.endHeight = endHeight;

    const float run = s.lengthZ();
    const float rise = endHeight - startHeight;
    s.slopeAngleRadians = std::atan2(rise, run);

    // Tangente no sentido de avanco (-Z): T = (0, rise, -run)
    // Produto vetorial X x T = (1,0,0) x (0, rise, -run) = (0, run, rise) -> normal para cima e +Z
    s.normal = Vec3(0.0f, run, rise).normalized();
    s.active = true;
    return s;
}

namespace {

// Verifica se a base horizontal do personagem cobre o topo de um obstaculo convencional
// (ex.: carro, lixeira, caixa, cerca, barreira) para permitir aterrissagem segura de cima.
bool obstacleTopSupportsFootprint(
    const Obstacle& obs,
    float x,
    float z,
    float halfWidth,
    float halfLength
) {
    // WalkableVehicle possui FlatPlatform dedicada; HighWall e obstaculo solido NAO destinado a sustentacao (Secao 13)
    if (obs.destroyed || !obs.bounds.isValid() ||
        obs.type == ObstacleType::WalkableVehicle ||
        obs.type == ObstacleType::HighWall) {
        return false;
    }
    const float xMargin = halfWidth * config::kSurfaceSupportFootprintFactor;
    if (x < (obs.bounds.min.x - xMargin) || x > (obs.bounds.max.x + xMargin)) {
        return false;
    }
    const float zMin = z - halfLength * 0.55f;
    const float zMax = z + halfLength * 0.55f;
    return (zMax >= obs.bounds.min.z && zMin <= obs.bounds.max.z);
}

} // namespace

const WalkableSurface* SurfaceSystem::findSurfaceById(const World& world, std::uint64_t surfaceId) {
    if (surfaceId == 0) {
        return nullptr;
    }
    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
            if (seg.surfaces[i].active && seg.surfaces[i].id == surfaceId) {
                return &seg.surfaces[i];
            }
        }
    }
    return nullptr;
}

float SurfaceSystem::queryShadowHeightUnder(
    const World& world,
    float x,
    float z,
    float halfWidth,
    float halfLength,
    float feetY
) {
    float bestY = 0.0f;
    const float queryMinZ = z - halfLength - 6.0f;
    const float queryMaxZ = z + halfLength + 6.0f;

    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < queryMinZ || seg.zFront > queryMaxZ) {
            continue;
        }
        for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
            const WalkableSurface& surf = seg.surfaces[i];
            if (!surf.supportsFootprint(x, z, halfWidth, halfLength)) {
                continue;
            }
            const float h = surf.contactHeightForFootprint(z, halfLength);
            if (h <= feetY + 0.12f && h > bestY) {
                bestY = h;
            }
        }
        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            const Obstacle& obs = seg.obstacles[o];
            if (!obstacleTopSupportsFootprint(obs, x, z, halfWidth, halfLength)) {
                continue;
            }
            const float h = obs.bounds.max.y;
            if (h <= feetY + 0.12f && h > bestY) {
                bestY = h;
            }
        }
    }
    return bestY;
}

// APRESENTACAO - Um topo transitavel e diferente de uma parede de colisao.
// A superficie fornece altura e area de apoio: rampa interpola alturas e
// plataforma mantem altura constante. Sem apoio na borda, inicia-se a queda.
// Na descida, o cruzamento da altura da superficie detecta o pouso mesmo
// quando o passo da simulacao levaria os pes para baixo dela.
VerticalResolutionOutput SurfaceSystem::resolveVerticalMovement(
    const World& world,
    const VerticalResolutionInput& input
) {
    VerticalResolutionOutput out;
    out.contact.previousSurfaceId = input.previousSurfaceId;

    const float prevY = input.previousPosition.y;
    const float currX = input.tentativePosition.x;
    const float currZ = input.tentativePosition.z;
    const float tentY = input.tentativePosition.y;
    const float vy = input.verticalVelocity;

    const float minZ = (input.previousPosition.z < currZ ? input.previousPosition.z : currZ) - input.halfLength - 6.0f;
    const float maxZ = (input.previousPosition.z > currZ ? input.previousPosition.z : currZ) + input.halfLength + 6.0f;

    const std::vector<Segment>& segments = world.segments();

    // =========================================================================
    // CASO 1: Personagem estava APOIADO (grounded) e nao iniciou salto (vy <= 0)
    // =========================================================================
    if (input.wasGrounded && vy <= kEpsilon) {
        const WalkableSurface* bestSurface = nullptr;
        const Obstacle* bestObstacleTop = nullptr;
        float bestHeight = -1e9f;

        for (std::size_t s = 0; s < segments.size(); ++s) {
            const Segment& seg = segments[s];
            if (seg.zBack < minZ || seg.zFront > maxZ) {
                continue;
            }
            for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
                const WalkableSurface& surf = seg.surfaces[i];
                if (!surf.supportsFootprint(currX, currZ, input.halfWidth, input.halfLength)) {
                    continue;
                }

                const float currH = surf.contactHeightForFootprint(currZ, input.halfLength);
                const bool sameSurface = (input.previousSurfaceId != 0 && surf.id == input.previousSurfaceId);

                bool reachable = false;
                if (surf.type == SurfaceType::Ramp) {
                    if (sameSurface) {
                        // Continuidade garantida enquanto permanece sobre a mesma rampa
                        reachable = true;
                    } else {
                        // Entrada natural em uma rampa: verifica que os pes estao proximos da altura
                        // da rampa no ponto de entrada (sem salto instantaneo para o meio/topo de uma rampa alta).
                        const float prevH = surf.contactHeightForFootprint(input.previousPosition.z, input.halfLength);
                        const float minAllowed = prevY - config::kGroundedSnapDownTolerance;
                        const float maxAllowed = prevY + config::kRampSideStepMax;
                        if ((currH >= minAllowed && currH <= maxAllowed) ||
                            (prevH >= minAllowed && prevH <= maxAllowed && currH <= prevY + 0.55f)) {
                            reachable = true;
                        }
                    }
                } else if (surf.type == SurfaceType::FlatPlatform) {
                    if (sameSurface) {
                        reachable = true;
                    } else {
                        // Plataforma horizontal alcancavel somente se a altura for compativel com prevY
                        // (ex.: emenda rampa -> caminhao ou plataformas adjacentes na mesma altura).
                        // Impede subida artificial para plataformas superiores sem salto ou rampa!
                        if (currH <= prevY + config::kPlatformStepUpTolerance &&
                            currH >= prevY - config::kGroundedSnapDownTolerance) {
                            reachable = true;
                        }
                    }
                }

                if (reachable) {
                    // Em caso de empate (ex.: emenda rampa <-> plataforma ou chao <-> entrada de rampa),
                    // prefere a superficie fisicamente alcancavel mais alta (ou FlatPlatform no topo da rampa).
                    const bool better = (bestSurface == nullptr && bestObstacleTop == nullptr) ||
                        (currH > bestHeight + 1e-3f) ||
                        (std::fabs(currH - bestHeight) <= 1e-3f && surf.type == SurfaceType::FlatPlatform);
                    if (better) {
                        bestSurface = &surf;
                        bestObstacleTop = nullptr;
                        bestHeight = currH;
                    }
                }
            }

            // Continuidade de apoio sobre o topo de obstaculo convencional em que o jogador aterrissou
            // (nunca sobe do chao Y = 0 por passo lateral/frontal; so mantem apoio ja elevado)
            for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                const Obstacle& obs = seg.obstacles[o];
                if (!obstacleTopSupportsFootprint(obs, currX, currZ, input.halfWidth, input.halfLength)) {
                    continue;
                }
                const float currH = obs.bounds.max.y;
                const std::uint64_t topId = makeObstacleTopSurfaceId(obs.id);
                const bool sameObstacleTop = (input.previousSurfaceId == topId);
                const bool sameHeightStep =
                    (currH <= prevY + config::kPlatformStepUpTolerance &&
                     currH >= prevY - config::kGroundedSnapDownTolerance);
                if (sameObstacleTop || sameHeightStep) {
                    const bool better = (bestSurface == nullptr && bestObstacleTop == nullptr) ||
                        (currH > bestHeight + 1e-3f);
                    if (better) {
                        bestSurface = nullptr;
                        bestObstacleTop = &obs;
                        bestHeight = currH;
                    }
                }
            }
        }

        if (bestSurface != nullptr) {
            out.resolvedY = bestHeight;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = false;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = bestSurface->id;
            out.contact.ownerObstacleId = bestSurface->ownerObstacleId;
            out.contact.surfaceType = bestSurface->type;
            out.contact.contactType = ContactType::Support;
            out.contact.supportHeight = bestHeight;
            out.contact.slopeAngleRadians = bestSurface->slopeAngleRadians;
            out.contact.normal = bestSurface->normal;
            out.contact.grounded = true;
            return out;
        }

        if (bestObstacleTop != nullptr) {
            out.resolvedY = bestHeight;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = false;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = makeObstacleTopSurfaceId(bestObstacleTop->id);
            out.contact.ownerObstacleId = bestObstacleTop->id;
            out.contact.surfaceType = SurfaceType::FlatPlatform;
            out.contact.contactType = ContactType::Support;
            out.contact.supportHeight = bestHeight;
            out.contact.slopeAngleRadians = 0.0f;
            out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
            out.contact.grounded = true;
            return out;
        }

        // Nenhuma superficie elevada alcancavel sob os pes:
        // Se ja estava no nivel do chao (prevY <= kGroundedSnapDownTolerance), permanece no Ground.
        if (prevY <= config::kGroundedSnapDownTolerance) {
            out.resolvedY = 0.0f;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = false;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = 0;
            out.contact.ownerObstacleId = 0;
            out.contact.surfaceType = SurfaceType::Ground;
            out.contact.contactType = ContactType::Support;
            out.contact.supportHeight = 0.0f;
            out.contact.slopeAngleRadians = 0.0f;
            out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
            out.contact.grounded = true;
            return out;
        }

        // Saiu da borda de uma plataforma ou rampa elevada -> entra em queda natural (airborne),
        // preservando a altura Y atual sem jamais teletransportar para Y = 0!
        out.resolvedY = prevY;
        out.resolvedVerticalVelocity = 0.0f;
        out.grounded = false;
        out.landedThisStep = false;
        out.leftSurfaceThisStep = true;
        out.contact.surfaceId = 0;
        out.contact.ownerObstacleId = 0;
        out.contact.surfaceType = SurfaceType::Ground;
        out.contact.contactType = ContactType::None;
        out.contact.supportHeight = queryShadowHeightUnder(
            world, currX, currZ, input.halfWidth, input.halfLength, prevY
        );
        out.contact.slopeAngleRadians = 0.0f;
        out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
        out.contact.grounded = false;
        return out;
    }

    // =========================================================================
    // CASO 2: Personagem no AR (airborne) — subindo ou descendo (incl. fast-fall)
    // =========================================================================
    if (vy <= 0.0f) {
        // Varredura vertical continua [tentY .. prevY] para detectar aterrissagem anti-tunneling
        // tanto em superficies dedicadas (plataformas/rampas) quanto no topo de obstaculos solidos
        const WalkableSurface* landedSurface = nullptr;
        const Obstacle* landedObstacleTop = nullptr;
        float landedY = -1e9f;

        for (std::size_t s = 0; s < segments.size(); ++s) {
            const Segment& seg = segments[s];
            if (seg.zBack < minZ || seg.zFront > maxZ) {
                continue;
            }
            for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
                const WalkableSurface& surf = seg.surfaces[i];
                if (!surf.supportsFootprint(currX, currZ, input.halfWidth, input.halfLength)) {
                    continue;
                }

                const float surfY = surf.contactHeightForFootprint(currZ, input.halfLength);
                const float prevSurfY = surf.contactHeightForFootprint(input.previousPosition.z, input.halfLength);
                const float refSurfY = (surf.type == SurfaceType::Ramp && prevSurfY < surfY) ? prevSurfY : surfY;

                // Criterio de cruzamento fisico de cima para baixo:
                // 1) A base estava acima (ou dentro da margem de borda) da superficie no inicio do passo.
                // 2) A base alcancou ou cruzou a altura da superficie no final do passo.
                if (prevY >= refSurfY - config::kLandingTopMargin &&
                    tentY <= surfY + config::kLandingSnapMargin) {
                    if ((landedSurface == nullptr && landedObstacleTop == nullptr) || surfY > landedY) {
                        landedSurface = &surf;
                        landedObstacleTop = nullptr;
                        landedY = surfY;
                    }
                }
            }

            // Cair do ar em cima de qualquer obstaculo solido (carro, lixeira, caixa, cerca, barreira)
            // pousa sobre o topo em vez de atravessar e causar Game Over!
            for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                const Obstacle& obs = seg.obstacles[o];
                if (!obstacleTopSupportsFootprint(obs, currX, currZ, input.halfWidth, input.halfLength)) {
                    continue;
                }
                const float topY = obs.bounds.max.y;
                if (prevY >= topY - config::kLandingTopMargin &&
                    tentY <= topY + config::kLandingSnapMargin) {
                    if ((landedSurface == nullptr && landedObstacleTop == nullptr) || topY > landedY) {
                        landedSurface = nullptr;
                        landedObstacleTop = &obs;
                        landedY = topY;
                    }
                }
            }
        }

        if (landedSurface != nullptr) {
            out.resolvedY = landedY;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = true;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = landedSurface->id;
            out.contact.ownerObstacleId = landedSurface->ownerObstacleId;
            out.contact.surfaceType = landedSurface->type;
            out.contact.contactType = ContactType::Landing;
            out.contact.supportHeight = landedY;
            out.contact.slopeAngleRadians = landedSurface->slopeAngleRadians;
            out.contact.normal = landedSurface->normal;
            out.contact.grounded = true;
            return out;
        }

        if (landedObstacleTop != nullptr) {
            out.resolvedY = landedY;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = true;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = makeObstacleTopSurfaceId(landedObstacleTop->id);
            out.contact.ownerObstacleId = landedObstacleTop->id;
            out.contact.surfaceType = SurfaceType::FlatPlatform;
            out.contact.contactType = ContactType::Landing;
            out.contact.supportHeight = landedY;
            out.contact.slopeAngleRadians = 0.0f;
            out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
            out.contact.grounded = true;
            return out;
        }

        // Retorno natural ao chao (Ground em Y = 0)
        if (tentY <= 0.0f) {
            out.resolvedY = 0.0f;
            out.resolvedVerticalVelocity = 0.0f;
            out.grounded = true;
            out.landedThisStep = true;
            out.leftSurfaceThisStep = false;
            out.contact.surfaceId = 0;
            out.contact.ownerObstacleId = 0;
            out.contact.surfaceType = SurfaceType::Ground;
            out.contact.contactType = ContactType::Landing;
            out.contact.supportHeight = 0.0f;
            out.contact.slopeAngleRadians = 0.0f;
            out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
            out.contact.grounded = true;
            return out;
        }
    }

    // Permanece no ar (subindo apos salto ou ainda caindo antes de tocar superficie)
    out.resolvedY = (tentY > 0.0f) ? tentY : 0.0f;
    out.resolvedVerticalVelocity = vy;
    out.grounded = false;
    out.landedThisStep = false;
    out.leftSurfaceThisStep = false;
    out.contact.surfaceId = 0;
    out.contact.ownerObstacleId = 0;
    out.contact.surfaceType = SurfaceType::Ground;
    out.contact.contactType = ContactType::None;
    out.contact.supportHeight = queryShadowHeightUnder(
        world, currX, currZ, input.halfWidth, input.halfLength, out.resolvedY
    );
    out.contact.slopeAngleRadians = 0.0f;
    out.contact.normal = Vec3(0.0f, 1.0f, 0.0f);
    out.contact.grounded = false;
    return out;
}

float SurfaceSystem::computeMaxJumpHeight(float jumpInitialVelocity, float gravity) {
    const float g = std::fabs(gravity);
    if (g <= kEpsilon || jumpInitialVelocity <= 0.0f) {
        return 0.0f;
    }
    return (jumpInitialVelocity * jumpInitialVelocity) / (2.0f * g);
}

float SurfaceSystem::computeDiscreteMaxJumpHeight(float jumpInitialVelocity, float gravity, float dt) {
    const float g = std::fabs(gravity);
    if (g <= kEpsilon || jumpInitialVelocity <= 0.0f) {
        return 0.0f;
    }
    const float safeDt = (dt > kEpsilon) ? dt : config::kFixedTimeStep;
    const float vEff = jumpInitialVelocity - 0.5f * g * safeDt;
    if (vEff <= 0.0f) {
        return 0.0f;
    }
    return (vEff * vEff) / (2.0f * g);
}

float SurfaceSystem::computeJumpFlightTime(float jumpInitialVelocity, float gravity, float deltaHeight) {
    const float g = std::fabs(gravity);
    if (g <= kEpsilon || jumpInitialVelocity <= 0.0f) {
        return 0.0f;
    }
    const float maxH = computeMaxJumpHeight(jumpInitialVelocity, gravity);
    if (deltaHeight > maxH - 0.02f) {
        return 0.0f; // Diferenca de altura fisicamente inalcancavel pelo salto
    }
    const float tUp = jumpInitialVelocity / g;
    const float dropH = maxH - deltaHeight;
    const float tDown = (dropH > 0.0f) ? std::sqrt((2.0f * dropH) / g) : 0.0f;
    return tUp + tDown;
}

float SurfaceSystem::computeDiscreteFlightTime(
    float launchY,
    float jumpInitialVelocity,
    float gravity,
    float targetY,
    float dt
) {
    const float g = std::fabs(gravity);
    if (g <= kEpsilon || jumpInitialVelocity <= 0.0f) {
        return 0.0f;
    }
    const float safeDt = (dt > kEpsilon) ? dt : config::kFixedTimeStep;
    const float vEff = jumpInitialVelocity - 0.5f * g * safeDt;
    if (vEff <= 0.0f) {
        return 0.0f;
    }
    const float deltaH = targetY - launchY;
    const float disc = vEff * vEff - 2.0f * g * deltaH;
    if (disc < 0.0f) {
        return 0.0f;
    }
    return (vEff + std::sqrt(disc)) / g;
}

float SurfaceSystem::sampleBallisticHeight(
    float launchY,
    float jumpInitialVelocity,
    float gravity,
    float elapsedTime,
    float dt
) {
    if (elapsedTime <= 0.0f) {
        return launchY;
    }
    const float g = std::fabs(gravity);
    const float safeDt = (dt > kEpsilon) ? dt : config::kFixedTimeStep;
    // Forma fechada exata do integrador Euler semi-implicito: y(t) = y0 + v0*t - 0.5*g*t*(t + dt)
    return launchY + jumpInitialVelocity * elapsedTime - 0.5f * g * elapsedTime * (elapsedTime + safeDt);
}

// APRESENTACAO - A geracao de muros/trampolins usa a mesma trajetoria discreta
// do salto para estimar a janela em que o corpo ultrapassa o muro.
// Isso relaciona o desenho da fase com as capacidades fisicas do personagem.
SurfaceSystem::WallClearanceWindow SurfaceSystem::computeBoostedWallClearance(
    float launchY,
    float boostVelocity,
    float gravity,
    float wallHeight,
    float wallThickness,
    float entityHalfLength,
    float minSpeed,
    float maxSpeed,
    float nominalSpeed
) {
    WallClearanceWindow w;
    const float g = std::fabs(gravity);
    if (g <= kEpsilon || boostVelocity <= 0.0f || minSpeed <= kEpsilon || maxSpeed < minSpeed) {
        return w;
    }

    const float dt = config::kFixedTimeStep;
    const float vEff = boostVelocity - 0.5f * g * dt;
    if (vEff <= 0.0f) {
        return w;
    }

    w.apexY = launchY + (vEff * vEff) / (2.0f * g);
    w.flightTimeToGround = computeDiscreteFlightTime(launchY, boostVelocity, gravity, 0.0f, dt);

    const float requiredY = wallHeight + config::kHighWallClearanceMargin;
    const float deltaH = requiredY - launchY;
    const float disc = vEff * vEff - 2.0f * g * deltaH;
    if (disc <= 0.0f) {
        return w; // Pico do salto nao supera o muro com margem de seguranca
    }

    const float sqrtDisc = std::sqrt(disc);
    w.tEnter = (vEff - sqrtDisc) / g;
    w.tExit = (vEff + sqrtDisc) / g;
    if (w.tEnter < 0.0f) {
        w.tEnter = 0.0f;
    }
    if (w.tExit <= w.tEnter) {
        return w;
    }

    // Metade da largura longitudinal combinada (espessura do muro + AABB do personagem + tolerancia de disparo)
    const float halfSpan = wallThickness * 0.5f + entityHalfLength + 0.12f;
    w.minWallDist = maxSpeed * w.tEnter + halfSpan;
    w.maxWallDist = minSpeed * w.tExit - halfSpan;

    if (w.minWallDist <= w.maxWallDist) {
        w.valid = true;
        const float midTime = 0.5f * (w.tEnter + w.tExit);
        const float idealNominal = nominalSpeed * midTime * 0.86f;
        w.optimalWallDist = clamp(idealNominal, w.minWallDist, w.maxWallDist);
    }
    return w;
}

float SurfaceSystem::computeMaxReachableHorizontalGap(
    float speed,
    float jumpInitialVelocity,
    float gravity,
    float deltaHeight,
    float halfLength
) {
    const float flightTime = computeJumpFlightTime(jumpInitialVelocity, gravity, deltaHeight);
    if (flightTime <= kEpsilon || speed <= 0.0f) {
        return 0.0f;
    }
    // Margem conservadora de 78% do alcance teorico para acomodar tempo de reacao humano
    return speed * flightTime * 0.78f + halfLength * 0.8f;
}

} // namespace paw
