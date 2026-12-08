#include "gameplay/Collision.h"

#include <cmath>

#include "core/GameConfig.h"

namespace paw {

namespace {

bool slabAxisInterval(
    float prevMin,
    float prevMax,
    float delta,
    float staticMin,
    float staticMax,
    float& tFirst,
    float& tLast
) {
    if (std::fabs(delta) <= kEpsilon) {
        if (prevMax < staticMin || prevMin > staticMax) {
            return false;
        }
        return true;
    }

    float t0 = 0.0f;
    float t1 = 1.0f;
    if (delta > 0.0f) {
        t0 = (staticMin - prevMax) / delta;
        t1 = (staticMax - prevMin) / delta;
    } else {
        t0 = (staticMax - prevMin) / delta;
        t1 = (staticMin - prevMax) / delta;
    }

    if (t0 > tFirst) {
        tFirst = t0;
    }
    if (t1 < tLast) {
        tLast = t1;
    }
    return tFirst <= tLast;
}

// Determina geometricamente se o primeiro contato do passo swept ocorreu em uma face lateral
// (+X ou -X) do obstaculo (desvio lateral raspando/batendo na lateral, estilo Subway Surfers)
// em vez de impacto frontal (+Z). Retorna tambem a direcao do rebote (-1 esquerda, +1 direita)
// e a coordenada X da parede atingida.
bool isLateralImpact(
    const AABB& prevMoving,
    const AABB& currMoving,
    const AABB& staticBox,
    int& outBounceDirection,
    float& outWallX
) {
    const Vec3 delta = currMoving.center() - prevMoving.center();
    if (std::fabs(delta.x) <= 1e-4f) {
        return false;
    }

    const AABB sweptStart(currMoving.min - delta, currMoving.max - delta);

    const bool enteringLeftFace =
        (delta.x > 0.0f) && (sweptStart.max.x <= staticBox.min.x + 0.08f);
    const bool enteringRightFace =
        (delta.x < 0.0f) && (sweptStart.min.x >= staticBox.max.x - 0.08f);

    if (!enteringLeftFace && !enteringRightFace) {
        return false;
    }

    // Calcula o instante normalizado de entrada em X e em Z para distinguir parede lateral de quina frontal
    float tEnterX = 0.0f;
    if (enteringLeftFace) {
        tEnterX = (staticBox.min.x - sweptStart.max.x) / delta.x;
    } else {
        tEnterX = (staticBox.max.x - sweptStart.min.x) / delta.x;
    }
    if (tEnterX < 0.0f) {
        tEnterX = 0.0f;
    }

    float tEnterZ = 0.0f;
    const bool alreadyOverlappingZ =
        (sweptStart.max.z >= staticBox.min.z) && (sweptStart.min.z <= staticBox.max.z);
    if (!alreadyOverlappingZ) {
        if (std::fabs(delta.z) <= 1e-4f) {
            return false;
        }
        if (delta.z < 0.0f) {
            tEnterZ = (staticBox.max.z - sweptStart.min.z) / delta.z;
        } else {
            tEnterZ = (staticBox.min.z - sweptStart.max.z) / delta.z;
        }
        if (tEnterZ < 0.0f) {
            tEnterZ = 0.0f;
        }
    }

    // Impacto e lateral se ja estava lado a lado em Z ou se o plano X foi tocado apos entrar na faixa Z
    if (!alreadyOverlappingZ && tEnterX <= tEnterZ) {
        return false;
    }

    if (enteringLeftFace) {
        outBounceDirection = -1;
        outWallX = staticBox.min.x;
    } else {
        outBounceDirection = 1;
        outWallX = staticBox.max.x;
    }
    return true;
}

// Determina se o primeiro contato do passo swept ocorreu de cima para baixo (aterrissagem no topo)
// para garantir que cair do ar em cima de qualquer obstaculo nunca configure Game Over.
bool isTopLandingImpact(
    const AABB& prevMoving,
    const AABB& currMoving,
    const AABB& staticBox
) {
    const Vec3 delta = currMoving.center() - prevMoving.center();
    if (delta.y >= -1e-4f) {
        return false;
    }
    const AABB sweptStart(currMoving.min - delta, currMoving.max - delta);
    if (sweptStart.min.y < staticBox.max.y - config::kLandingTopMargin) {
        return false;
    }

    float tEnterY = (staticBox.max.y - sweptStart.min.y) / delta.y;
    if (tEnterY < 0.0f) {
        tEnterY = 0.0f;
    }

    float tEnterZ = 0.0f;
    const bool alreadyOverlappingZ =
        (sweptStart.max.z >= staticBox.min.z) && (sweptStart.min.z <= staticBox.max.z);
    if (!alreadyOverlappingZ && std::fabs(delta.z) > 1e-4f) {
        if (delta.z < 0.0f) {
            tEnterZ = (staticBox.max.z - sweptStart.min.z) / delta.z;
        } else {
            tEnterZ = (staticBox.min.z - sweptStart.max.z) / delta.z;
        }
        if (tEnterZ < 0.0f) {
            tEnterZ = 0.0f;
        }
    }

    return alreadyOverlappingZ || (tEnterY >= tEnterZ);
}

} // namespace

bool testAABBOverlap3D(const AABB& a, const AABB& b) {
    return a.intersects(b);
}

bool testSweptAABB3D(
    const AABB& prevMoving,
    const AABB& currMoving,
    const AABB& staticBox,
    float* outTimeOfImpact
) {
    if (!prevMoving.isValid() || !currMoving.isValid() || !staticBox.isValid()) {
        return false;
    }

    // 1. Intersecao direta na postura/posicao atual
    if (currMoving.intersects(staticBox)) {
        if (outTimeOfImpact != nullptr) {
            *outTimeOfImpact = 1.0f;
        }
        return true;
    }

    // 2. Varredura continua usando as dimensoes atuais (ex.: agachamento ja aplicado)
    // deslocadas pelo vetor de movimento real do passo (prev -> curr)
    const Vec3 delta = currMoving.center() - prevMoving.center();
    const AABB sweptStart(currMoving.min - delta, currMoving.max - delta);

    if (sweptStart.intersects(staticBox)) {
        if (outTimeOfImpact != nullptr) {
            *outTimeOfImpact = 0.0f;
        }
        return true;
    }

    float tFirst = 0.0f;
    float tLast = 1.0f;

    if (!slabAxisInterval(sweptStart.min.x, sweptStart.max.x, delta.x, staticBox.min.x, staticBox.max.x, tFirst, tLast)) {
        return false;
    }
    if (!slabAxisInterval(sweptStart.min.y, sweptStart.max.y, delta.y, staticBox.min.y, staticBox.max.y, tFirst, tLast)) {
        return false;
    }
    if (!slabAxisInterval(sweptStart.min.z, sweptStart.max.z, delta.z, staticBox.min.z, staticBox.max.z, tFirst, tLast)) {
        return false;
    }

    if (tFirst >= 0.0f && tFirst <= 1.0f) {
        if (outTimeOfImpact != nullptr) {
            *outTimeOfImpact = tFirst;
        }
        return true;
    }

    return false;
}

bool testSegmentAABB3D(const Vec3& p0, const Vec3& p1, const AABB& box) {
    if (!box.isValid()) {
        return false;
    }

    const Vec3 delta = p1 - p0;
    float tFirst = 0.0f;
    float tLast = 1.0f;

    if (!slabAxisInterval(p0.x, p0.x, delta.x, box.min.x, box.max.x, tFirst, tLast)) {
        return false;
    }
    if (!slabAxisInterval(p0.y, p0.y, delta.y, box.min.y, box.max.y, tFirst, tLast)) {
        return false;
    }
    if (!slabAxisInterval(p0.z, p0.z, delta.z, box.min.z, box.max.z, tFirst, tLast)) {
        return false;
    }

    return tFirst <= tLast && tLast >= 0.0f && tFirst <= 1.0f;
}

CollisionSystem::CollisionSystem()
    : activeObstacleIds_(),
      currentOverlaps_() {
    activeObstacleIds_.reserve(16);
    currentOverlaps_.reserve(16);
}

void CollisionSystem::reset() {
    activeObstacleIds_.clear();
    currentOverlaps_.clear();
}

bool CollisionSystem::isCeilingBlocked(
    const AABB& standingBounds,
    const World& world,
    float duckHeight
) const {
    if (!standingBounds.isValid()) {
        return false;
    }

    const float queryMinZ = standingBounds.min.z - 6.0f;
    const float queryMaxZ = standingBounds.max.z + 6.0f;

    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < queryMinZ || seg.zFront > queryMaxZ) {
            continue;
        }
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            const Obstacle& obs = seg.obstacles[i];
            if (obs.destroyed) {
                continue;
            }
            // Somente geometrias suspensas acima da altura agachada/deslizando relativa aos pes atuam como teto
            const float duckTopY = standingBounds.min.y + duckHeight;
            if (obs.bounds.min.y > duckTopY && standingBounds.intersects(obs.bounds)) {
                return true;
            }
        }
    }
    return false;
}

bool CollisionSystem::hasSolidObstacleBetween(
    const Vec3& ownerPos,
    const Vec3& dogPos,
    const World& world
) const {
    const float minZ = (ownerPos.z < dogPos.z ? ownerPos.z : dogPos.z) - 6.0f;
    const float maxZ = (ownerPos.z > dogPos.z ? ownerPos.z : dogPos.z) + 6.0f;

    const Vec3 lowA(ownerPos.x, ownerPos.y + 0.35f, ownerPos.z);
    const Vec3 lowB(dogPos.x, dogPos.y + 0.35f, dogPos.z);
    const Vec3 highA(ownerPos.x, ownerPos.y + 0.95f, ownerPos.z);
    const Vec3 highB(dogPos.x, dogPos.y + 0.95f, dogPos.z);

    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            const Obstacle& obs = seg.obstacles[i];
            if (obs.destroyed) {
                continue;
            }
            // Bloqueia captura atraves de qualquer obstaculo/veiculo solido na linha do corpo
            if (testSegmentAABB3D(lowA, lowB, obs.bounds)) {
                return true;
            }
            // Bloqueia captura atraves de estruturas altas, veiculos transitaveis, muros ou portoes exclusivos
            if ((obs.type == ObstacleType::HighBlocking ||
                 obs.type == ObstacleType::NarrowPassage ||
                 obs.type == ObstacleType::WalkableVehicle ||
                 obs.type == ObstacleType::HighWall) &&
                testSegmentAABB3D(highA, highB, obs.bounds)) {
                return true;
            }
        }
        // Bloqueia captura atraves do corpo solido inclinado de uma rampa
        for (std::size_t r = 0; r < seg.surfaces.size(); ++r) {
            const WalkableSurface& surf = seg.surfaces[r];
            if (!surf.active || surf.type != SurfaceType::Ramp) {
                continue;
            }
            const AABB rampBox = surf.broadBounds();
            if (!testSegmentAABB3D(lowA, lowB, rampBox)) {
                continue;
            }
            const Vec3 mid = (lowA + lowB) * 0.5f;
            if (mid.x >= surf.minX && mid.x <= surf.maxX &&
                mid.z >= surf.zFront && mid.z <= surf.zBack &&
                mid.y < surf.heightAtZ(mid.z) - 0.08f) {
                return true;
            }
        }
    }
    return false;
}

bool CollisionSystem::evaluateTrampolineContact(
    const Vec3& prevPos,
    const Vec3& currPos,
    float verticalVelocity,
    float halfWidth,
    float halfLength,
    float entityHeight,
    TrampolineEntitySlot slot,
    World& world,
    TrampolineLaunchEvent& outEvent
) {
    outEvent = TrampolineLaunchEvent();

    const float minZ = (prevPos.z < currPos.z ? prevPos.z : currPos.z) - halfLength - 6.0f;
    const float maxZ = (prevPos.z > currPos.z ? prevPos.z : currPos.z) + halfLength + 6.0f;

    const AABB prevFootBox(
        Vec3(prevPos.x - halfWidth, prevPos.y, prevPos.z - halfLength),
        Vec3(prevPos.x + halfWidth, prevPos.y + entityHeight, prevPos.z + halfLength)
    );
    const AABB currFootBox(
        Vec3(currPos.x - halfWidth, currPos.y, currPos.z - halfLength),
        Vec3(currPos.x + halfWidth, currPos.y + entityHeight, currPos.z + halfLength)
    );

    std::vector<Segment>& segments = world.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }

        for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
            Trampoline& tramp = seg.trampolines[t];
            if (!tramp.active) {
                continue;
            }

            bool& latched = (slot == TrampolineEntitySlot::Player)
                ? tramp.playerContactLatched
                : ((slot == TrampolineEntitySlot::OwnerAI)
                    ? tramp.ownerAiContactLatched
                    : tramp.dogAiContactLatched);

            const float padTopY = tramp.padTopY();

            // Teste horizontal swept (X e Z) da regiao dos pes/patas da entidade contra a lona elastica ativa
            // (exige entrada real das patas sobre a lona, evitando disparo prematuro no ar antes da borda)
            const float footHalfW = halfWidth * 0.50f;
            const float footHalfL = halfLength * 0.35f;
            const AABB prevHoriz(
                Vec3(prevPos.x - footHalfW, 0.0f, prevPos.z - footHalfL),
                Vec3(prevPos.x + footHalfW, 1.0f, prevPos.z + footHalfL)
            );
            const AABB currHoriz(
                Vec3(currPos.x - footHalfW, 0.0f, currPos.z - footHalfL),
                Vec3(currPos.x + footHalfW, 1.0f, currPos.z + footHalfL)
            );
            const AABB padHoriz(
                Vec3(tramp.activePadBounds.min.x, 0.0f, tramp.activePadBounds.min.z),
                Vec3(tramp.activePadBounds.max.x, 1.0f, tramp.activePadBounds.max.z)
            );
            const bool horizontalOverlap = testSweptAABB3D(prevHoriz, currHoriz, padHoriz);

            if (latched) {
                // Reabilita o trampolim somente quando a entidade deixa a projecao horizontal da lona,
                // impedindo disparo duplo no mesmo passe (inclusive se o jogador acionar fast-fall cedo)
                if (!horizontalOverlap) {
                    latched = false;
                }
                continue;
            }

            if (!horizontalOverlap) {
                continue;
            }

            // Validacao vertical fisica: corrida sobre a base/lona OU descida/aterrissagem valida
            const float minGroundY = tramp.baseY - config::kTrampolineActivationBottomMargin;
            const float maxContactY = padTopY + config::kTrampolineActivationTopMargin;
            const bool runningOntoPad =
                (verticalVelocity <= 0.65f) &&
                (prevPos.y >= minGroundY && prevPos.y <= maxContactY) &&
                (currPos.y >= minGroundY && currPos.y <= maxContactY);
            const bool descendingOntoPad =
                (verticalVelocity <= 0.0f) &&
                (prevPos.y >= padTopY - config::kTrampolineActivationTopMargin) &&
                (currPos.y <= maxContactY);

            if (!runningOntoPad && !descendingOntoPad) {
                continue;
            }

            // Proibe ativacao atraves de um obstaculo solido bloqueando o acesso ao trampolim (Secao 11)
            bool blockedBySolidObstacle = false;
            const Vec3 rayStart(prevPos.x, prevPos.y + entityHeight * 0.45f, prevPos.z);
            const Vec3 rayEnd(tramp.position.x, padTopY + entityHeight * 0.45f, tramp.position.z);
            for (std::size_t cs = 0; cs < segments.size() && !blockedBySolidObstacle; ++cs) {
                const Segment& cSeg = segments[cs];
                if (cSeg.zBack < tramp.activePadBounds.min.z - 4.0f ||
                    cSeg.zFront > prevPos.z + halfLength + 4.0f) {
                    continue;
                }
                for (std::size_t o = 0; o < cSeg.obstacles.size(); ++o) {
                    const Obstacle& obs = cSeg.obstacles[o];
                    // Plataforma sob um trampolim elevado (baseY == obs.bounds.max.y) NAO bloqueia o proprio trampolim
                    if (obs.type == ObstacleType::WalkableVehicle &&
                        tramp.baseY >= obs.bounds.max.y - config::kPlatformSurfaceGraceHeight) {
                        continue;
                    }
                    // Obstaculo solido a frente ou sobre o trampolim intercepta a linha de entrada ou o corpo
                    if (testSegmentAABB3D(rayStart, rayEnd, obs.bounds) ||
                        (testSweptAABB3D(prevFootBox, currFootBox, obs.bounds) &&
                         obs.bounds.max.z >= tramp.activePadBounds.max.z - 0.10f)) {
                        blockedBySolidObstacle = true;
                        break;
                    }
                }
            }

            if (blockedBySolidObstacle) {
                continue;
            }

            latched = true;
            tramp.triggerBounceAnimation();
            outEvent.launched = true;
            outEvent.trampolineId = tramp.id;
            outEvent.launchSurfaceY = padTopY;
            outEvent.boostVelocity = tramp.boostVelocity;
            outEvent.padCenter = Vec3(tramp.position.x, padTopY, tramp.position.z);
            return true;
        }
    }

    return false;
}

void CollisionSystem::evaluatePlayerStep(
    const AABB& prevPlayerBounds,
    const AABB& currPlayerBounds,
    const AABB& standingPlayerBounds,
    World& world,
    CollisionFrameResult& outResult,
    CharacterType character,
    float duckHeight,
    const SurfaceContact& verticalContact
) {
    outResult.clear();
    currentOverlaps_.clear();
    outResult.lastContactType = verticalContact.contactType;

    if (!prevPlayerBounds.isValid() || !currPlayerBounds.isValid()) {
        return;
    }

    const float minZ = (prevPlayerBounds.min.z < currPlayerBounds.min.z ? prevPlayerBounds.min.z : currPlayerBounds.min.z) - 6.0f;
    const float maxZ = (prevPlayerBounds.max.z > currPlayerBounds.max.z ? prevPlayerBounds.max.z : currPlayerBounds.max.z) + 6.0f;

    std::vector<Segment>& segments = world.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }

        // 1. Obstaculos convencionais e veiculos transitaveis (com distincao de sustentacao/aterrissagem vs paredes)
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            Obstacle& obs = seg.obstacles[i];
            if (obs.destroyed) {
                continue;
            }

            if (obs.type == ObstacleType::WalkableVehicle) {
                // Contato de sustentacao ou aterrissagem valida sobre o teto NUNCA e colisao prejudicial
                const bool supportedByThisVehicle =
                    verticalContact.grounded && (verticalContact.ownerObstacleId == obs.id);
                const float hullTopY = obs.bounds.max.y - config::kPlatformSurfaceGraceHeight;
                if (supportedByThisVehicle ||
                    currPlayerBounds.min.y >= hullTopY ||
                    isTopLandingImpact(prevPlayerBounds, currPlayerBounds, obs.bounds)) {
                    continue;
                }

                // Testa swept AABB apenas contra o casco solido abaixo da superficie transitavel
                const AABB solidHull(
                    obs.bounds.min,
                    Vec3(obs.bounds.max.x, (hullTopY > obs.bounds.min.y + 0.05f ? hullTopY : obs.bounds.max.y), obs.bounds.max.z)
                );

                float toi = 0.0f;
                if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, solidHull, &toi)) {
                    // Classifica geometricamente o tipo de contato (frontal, lateral, traseiro ou inferior)
                    int bounceDir = 0;
                    float bounceWallX = 0.0f;
                    const bool lateralHit = isLateralImpact(
                        prevPlayerBounds,
                        currPlayerBounds,
                        solidHull,
                        bounceDir,
                        bounceWallX
                    );

                    ContactType cType = ContactType::FrontalCollision;
                    if (obs.bounds.min.y > 0.15f &&
                        prevPlayerBounds.max.y <= obs.bounds.min.y + 0.08f &&
                        currPlayerBounds.max.y > obs.bounds.min.y) {
                        cType = ContactType::UndersideCollision;
                    } else if (lateralHit) {
                        cType = ContactType::LateralCollision;
                    } else if (prevPlayerBounds.min.z >= solidHull.max.z - 0.14f) {
                        cType = ContactType::FrontalCollision;
                    } else if (prevPlayerBounds.max.z <= solidHull.min.z + 0.14f) {
                        cType = ContactType::RearCollision;
                    }

                    if (cType == ContactType::UndersideCollision) {
                        outResult.hitUnderside = true;
                        outResult.undersideCeilingY = obs.bounds.min.y;
                        outResult.lastContactType = ContactType::UndersideCollision;
                        continue;
                    }

                    // Impacto lateral em obstaculo/veiculo alto NAO e Game Over imediato:
                    // empurra o jogador de volta para a faixa de origem e aplica colisao leve (tropeco).
                    if (cType == ContactType::LateralCollision) {
                        outResult.hitLateralBounce = true;
                        outResult.lateralBounceDirection = bounceDir;
                        outResult.lateralBounceWallX = bounceWallX;
                        outResult.lateralBounceLane = clamp(
                            obs.lane + bounceDir,
                            config::kMinLaneIndex,
                            config::kMaxLaneIndex
                        );
                    }

                    if (!containsId(currentOverlaps_, obs.id)) {
                        currentOverlaps_.push_back(obs.id);
                    }
                    if (!containsId(activeObstacleIds_, obs.id) && !obs.hitTriggered) {
                        obs.hitTriggered = true;
                        ObstacleCollisionEvent ev;
                        ev.obstacleId = obs.id;
                        ev.type = obs.type;
                        ev.visualStyle = obs.visualStyle;
                        ev.lane = obs.lane;
                        ev.destructible = obs.destructible;
                        ev.hasHiddenBiscuit = obs.hasHiddenBiscuit;
                        ev.severity = (cType == ContactType::LateralCollision)
                            ? CollisionSeverity::Minor
                            : classifyObstacleSeverity(obs.type, character);
                        ev.contactType = cType;
                        ev.obstacleBounds = solidHull;
                        ev.timeOfImpact = toi;
                        outResult.enteredObstacles.push_back(ev);
                        outResult.lastContactType = cType;
                    }
                }
                continue;
            }

            // Obstaculos convencionais (LowJumpable, HighBlocking, OverheadDuckable, NarrowPassage, HighWall)
            // HighWall e obstaculo solido NAO destinado a sustentacao (Secao 13): nenhum bypass de topo!
            // Nos demais obstaculos convencionais, cair do ar em cima pousa com seguranca sem Game Over.
            if (obs.type != ObstacleType::HighWall) {
                const bool supportedOnObstacleTop =
                    verticalContact.grounded && (verticalContact.ownerObstacleId == obs.id);
                const float obstacleTopGraceY = obs.bounds.max.y - config::kPlatformSurfaceGraceHeight;
                if (supportedOnObstacleTop ||
                    currPlayerBounds.min.y >= obstacleTopGraceY ||
                    isTopLandingImpact(prevPlayerBounds, currPlayerBounds, obs.bounds)) {
                    continue;
                }
            }

            float toi = 0.0f;
            if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, obs.bounds, &toi)) {
                const CollisionSeverity baseSeverity = classifyObstacleSeverity(obs.type, character);
                int bounceDir = 0;
                float bounceWallX = 0.0f;
                const bool lateralHighHit =
                    (baseSeverity == CollisionSeverity::Major) &&
                    isLateralImpact(prevPlayerBounds, currPlayerBounds, obs.bounds, bounceDir, bounceWallX);

                if (lateralHighHit) {
                    outResult.hitLateralBounce = true;
                    outResult.lateralBounceDirection = bounceDir;
                    outResult.lateralBounceWallX = bounceWallX;
                    outResult.lateralBounceLane = clamp(
                        obs.lane + bounceDir,
                        config::kMinLaneIndex,
                        config::kMaxLaneIndex
                    );
                }

                if (!containsId(currentOverlaps_, obs.id)) {
                    currentOverlaps_.push_back(obs.id);
                }
                if (!containsId(activeObstacleIds_, obs.id) && !obs.hitTriggered) {
                    obs.hitTriggered = true;
                    ObstacleCollisionEvent ev;
                    ev.obstacleId = obs.id;
                    ev.type = obs.type;
                    ev.visualStyle = obs.visualStyle;
                    ev.lane = obs.lane;
                    ev.destructible = obs.destructible;
                    ev.hasHiddenBiscuit = obs.hasHiddenBiscuit;
                    ev.severity = lateralHighHit ? CollisionSeverity::Minor : baseSeverity;
                    ev.contactType = lateralHighHit
                        ? ContactType::LateralCollision
                        : ((obs.type == ObstacleType::HighWall)
                            ? ContactType::FrontalCollision
                            : ContactType::ConventionalObstacle);
                    ev.obstacleBounds = obs.bounds;
                    ev.timeOfImpact = toi;
                    outResult.enteredObstacles.push_back(ev);
                    outResult.lastContactType = ev.contactType;
                }
            }
        }

        // 2. Rampas inclinadas: broad-phase + refinamento geometrico contra a cunha solida abaixo do plano h(z)
        const Vec3 currCenter = currPlayerBounds.center();
        const float halfW = (currPlayerBounds.max.x - currPlayerBounds.min.x) * 0.5f;
        const float halfL = (currPlayerBounds.max.z - currPlayerBounds.min.z) * 0.5f;
        for (std::size_t r = 0; r < seg.surfaces.size(); ++r) {
            WalkableSurface& surf = seg.surfaces[r];
            if (!surf.active || surf.type != SurfaceType::Ramp) {
                continue;
            }
            if (verticalContact.grounded && verticalContact.surfaceId == surf.id) {
                continue; // Sustentacao valida sobre a rampa -> zero colisao prejudicial
            }
            const AABB rampBroad = surf.broadBounds();
            float toi = 0.0f;
            if (!testSweptAABB3D(prevPlayerBounds, currPlayerBounds, rampBroad, &toi)) {
                continue;
            }

            // Verifica se o personagem penetrou o volume efetivamente solido abaixo da superficie inclinada
            const float rampSurfaceY = surf.heightAtZ(currCenter.z);
            const bool horizontalInside =
                (currCenter.x + halfW > surf.minX + 0.08f) &&
                (currCenter.x - halfW < surf.maxX - 0.08f) &&
                (currCenter.z + halfL > surf.zFront + 0.06f) &&
                (currCenter.z - halfL < surf.zBack - 0.06f);

            if (horizontalInside && currPlayerBounds.min.y < (rampSurfaceY - config::kRampSideStepMax)) {
                int bounceDir = 0;
                float bounceWallX = 0.0f;
                const bool lateralRampHit = isLateralImpact(
                    prevPlayerBounds,
                    currPlayerBounds,
                    rampBroad,
                    bounceDir,
                    bounceWallX
                );

                if (lateralRampHit) {
                    outResult.hitLateralBounce = true;
                    outResult.lateralBounceDirection = bounceDir;
                    outResult.lateralBounceWallX = bounceWallX;
                    outResult.lateralBounceLane = clamp(
                        surf.lane + bounceDir,
                        config::kMinLaneIndex,
                        config::kMaxLaneIndex
                    );
                }

                if (!containsId(currentOverlaps_, surf.id)) {
                    currentOverlaps_.push_back(surf.id);
                }
                if (!containsId(activeObstacleIds_, surf.id) && !surf.hitTriggered) {
                    surf.hitTriggered = true;
                    ObstacleCollisionEvent ev;
                    ev.obstacleId = surf.id;
                    ev.type = ObstacleType::WalkableVehicle;
                    ev.severity = lateralRampHit ? CollisionSeverity::Minor : CollisionSeverity::Major;
                    ev.contactType = ContactType::RampBodyCollision;
                    ev.obstacleBounds = rampBroad;
                    ev.timeOfImpact = toi;
                    outResult.enteredObstacles.push_back(ev);
                    outResult.lastContactType = ContactType::RampBodyCollision;
                }
            }
        }

        // 3. Biscoitos colecionaveis (proximidade 3D: X, Y e Z — impede coleta atraves de muros solidos)
        const Vec3 playerCenter = currPlayerBounds.center();
        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            Biscuit& biscuit = seg.biscuits[b];
            if (biscuit.collected) {
                continue;
            }
            if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, biscuit.bounds)) {
                bool blockedByWall = false;
                for (std::size_t w = 0; w < seg.obstacles.size(); ++w) {
                    if (seg.obstacles[w].type == ObstacleType::HighWall &&
                        testSegmentAABB3D(playerCenter, biscuit.position, seg.obstacles[w].bounds)) {
                        blockedByWall = true;
                        break;
                    }
                }
                if (!blockedByWall) {
                    biscuit.collected = true;
                    ++outResult.biscuitsCollected;
                }
            }
        }

        // 4. Power-ups enxutos e Brinquedo Favorito (bloqueados atraves de muros solidos)
        for (std::size_t p = 0; p < seg.powerUps.size(); ++p) {
            PowerUpItem& item = seg.powerUps[p];
            if (item.collected) {
                continue;
            }
            if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, item.bounds)) {
                bool blockedByWall = false;
                for (std::size_t w = 0; w < seg.obstacles.size(); ++w) {
                    if (!seg.obstacles[w].destroyed &&
                        seg.obstacles[w].type == ObstacleType::HighWall &&
                        testSegmentAABB3D(playerCenter, item.position, seg.obstacles[w].bounds)) {
                        blockedByWall = true;
                        break;
                    }
                }
                if (!blockedByWall) {
                    item.collected = true;
                    CollectedPowerUpEvent ev;
                    ev.id = item.id;
                    ev.type = item.type;
                    ev.position = item.position;
                    outResult.collectedPowerUps.push_back(ev);
                }
            }
        }

        // 5. Pilhas de folhas e obstaculos dinamicos essenciais
        for (std::size_t d = 0; d < seg.dynamicProps.size(); ++d) {
            DynamicProp& prop = seg.dynamicProps[d];
            if (prop.destroyed) {
                continue;
            }
            if (prop.type == DynamicPropType::LeafPile) {
                if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, prop.bounds)) {
                    prop.destroyed = true;
                    ++outResult.leafPilesScattered;
                    outResult.lastLeafPilePos = prop.position;
                    if (prop.hasHiddenBiscuit) {
                        ++outResult.leafHiddenBiscuits;
                    }
                }
            } else if (prop.type == DynamicPropType::MudPuddle) {
                // So desacelera ao pisar no chao (saltar por cima evita o efeito!)
                if (currPlayerBounds.min.y <= 0.12f &&
                    testSweptAABB3D(prevPlayerBounds, currPlayerBounds, prop.bounds)) {
                    if (!prop.hitTriggered) {
                        prop.hitTriggered = true;
                        outResult.hitMudPuddle = true;
                        outResult.mudPuddlePos = prop.position;
                    }
                }
            } else if (prop.type == DynamicPropType::WaterSprinkler) {
                if (prop.activeHazard &&
                    testSweptAABB3D(prevPlayerBounds, currPlayerBounds, prop.bounds)) {
                    if (!prop.hitTriggered) {
                        prop.hitTriggered = true;
                        outResult.hitWaterSprinkler = true;
                        outResult.waterSprinklerPos = prop.position;
                    }
                }
            } else if (prop.type == DynamicPropType::RollingBall) {
                if (prop.activeHazard &&
                    !isTopLandingImpact(prevPlayerBounds, currPlayerBounds, prop.bounds) &&
                    testSweptAABB3D(prevPlayerBounds, currPlayerBounds, prop.bounds)) {
                    if (!containsId(currentOverlaps_, prop.id)) {
                        currentOverlaps_.push_back(prop.id);
                    }
                    if (!containsId(activeObstacleIds_, prop.id) && !prop.hitTriggered) {
                        prop.hitTriggered = true;
                        ObstacleCollisionEvent ev;
                        ev.obstacleId = prop.id;
                        ev.type = ObstacleType::LowJumpable;
                        ev.lane = prop.lane;
                        ev.destructible = true;
                        ev.fromDynamicProp = true;
                        ev.severity = CollisionSeverity::Minor;
                        ev.contactType = ContactType::ConventionalObstacle;
                        ev.obstacleBounds = prop.bounds;
                        outResult.enteredObstacles.push_back(ev);
                    }
                }
            } else if (prop.type == DynamicPropType::TimedGate) {
                if (prop.activeHazard &&
                    testSweptAABB3D(prevPlayerBounds, currPlayerBounds, prop.bounds)) {
                    if (!containsId(currentOverlaps_, prop.id)) {
                        currentOverlaps_.push_back(prop.id);
                    }
                    if (!containsId(activeObstacleIds_, prop.id) && !prop.hitTriggered) {
                        prop.hitTriggered = true;
                        ObstacleCollisionEvent ev;
                        ev.obstacleId = prop.id;
                        ev.type = ObstacleType::HighBlocking;
                        ev.lane = prop.lane;
                        ev.destructible = false;
                        ev.fromDynamicProp = true;
                        ev.severity = CollisionSeverity::Major;
                        ev.contactType = ContactType::FrontalCollision;
                        ev.obstacleBounds = prop.bounds;
                        outResult.enteredObstacles.push_back(ev);
                    }
                }
            }
        }
    }

    // Detecta saida de volumes de obstaculos previamente ocupados
    for (std::size_t i = 0; i < activeObstacleIds_.size(); ++i) {
        const std::uint64_t prevId = activeObstacleIds_[i];
        if (!containsId(currentOverlaps_, prevId)) {
            outResult.exitedObstacleIds.push_back(prevId);
        }
    }

    activeObstacleIds_ = currentOverlaps_;
    outResult.activeOverlapCount = static_cast<int>(activeObstacleIds_.size());
    outResult.ceilingBlocked = isCeilingBlocked(standingPlayerBounds, world, duckHeight);
}

bool CollisionSystem::containsId(const std::vector<std::uint64_t>& list, std::uint64_t id) const {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == id) {
            return true;
        }
    }
    return false;
}

// Determina se o primeiro contato do passo swept ocorreu de cima para baixo (aterrissagem no topo)
// para garantir que cair do ar em cima de qualquer obstaculo nunca configure Game Over.
bool isTopLandingImpact(
    const AABB& prevMoving,
    const AABB& currMoving,
    const AABB& staticBox
) {
    const Vec3 delta = currMoving.center() - prevMoving.center();
    if (delta.y >= -1e-4f) {
        return false;
    }
    const AABB sweptStart(currMoving.min - delta, currMoving.max - delta);
    if (sweptStart.min.y < staticBox.max.y - config::kLandingTopMargin) {
        return false;
    }

    float tEnterY = (staticBox.max.y - sweptStart.min.y) / delta.y;
    if (tEnterY < 0.0f) {
        tEnterY = 0.0f;
    }

    float tEnterZ = 0.0f;
    const bool alreadyOverlappingZ =
        (sweptStart.max.z >= staticBox.min.z) && (sweptStart.min.z <= staticBox.max.z);
    if (!alreadyOverlappingZ && std::fabs(delta.z) > 1e-4f) {
        if (delta.z < 0.0f) {
            tEnterZ = (staticBox.max.z - sweptStart.min.z) / delta.z;
        } else {
            tEnterZ = (staticBox.min.z - sweptStart.max.z) / delta.z;
        }
        if (tEnterZ < 0.0f) {
            tEnterZ = 0.0f;
        }
    }

    return alreadyOverlappingZ || (tEnterY >= tEnterZ);
}

} // namespace paw
