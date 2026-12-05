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

    const float queryMinZ = standingBounds.min.z - 2.5f;
    const float queryMaxZ = standingBounds.max.z + 2.5f;

    const std::vector<Segment>& segments = world.segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        const Segment& seg = segments[s];
        if (seg.zBack < queryMinZ || seg.zFront > queryMaxZ) {
            continue;
        }
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            const Obstacle& obs = seg.obstacles[i];
            // Somente geometrias suspensas acima da altura agachada/deslizando atuam como teto
            if (obs.bounds.min.y > duckHeight && standingBounds.intersects(obs.bounds)) {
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
    const float minZ = (ownerPos.z < dogPos.z ? ownerPos.z : dogPos.z) - 2.0f;
    const float maxZ = (ownerPos.z > dogPos.z ? ownerPos.z : dogPos.z) + 2.0f;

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
            // Bloqueia captura atraves de qualquer obstaculo baixo/alto na linha do solo
            if (testSegmentAABB3D(lowA, lowB, obs.bounds)) {
                return true;
            }
            // Bloqueia captura atraves de estruturas altas ou portoes exclusivos (NARROW_PASSAGE)
            if ((obs.type == ObstacleType::HighBlocking || obs.type == ObstacleType::NarrowPassage) &&
                testSegmentAABB3D(highA, highB, obs.bounds)) {
                return true;
            }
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
    float duckHeight
) {
    outResult.clear();
    currentOverlaps_.clear();

    if (!prevPlayerBounds.isValid() || !currPlayerBounds.isValid()) {
        return;
    }

    const float minZ = (prevPlayerBounds.min.z < currPlayerBounds.min.z ? prevPlayerBounds.min.z : currPlayerBounds.min.z) - 2.5f;
    const float maxZ = (prevPlayerBounds.max.z > currPlayerBounds.max.z ? prevPlayerBounds.max.z : currPlayerBounds.max.z) + 2.5f;

    std::vector<Segment>& segments = world.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }

        // 1. Obstaculos (entrada, permanencia sem duplicacao, saida)
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            Obstacle& obs = seg.obstacles[i];
            float toi = 0.0f;
            if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, obs.bounds, &toi)) {
                if (!containsId(currentOverlaps_, obs.id)) {
                    currentOverlaps_.push_back(obs.id);
                }
                if (!containsId(activeObstacleIds_, obs.id) && !obs.hitTriggered) {
                    obs.hitTriggered = true;
                    ObstacleCollisionEvent ev;
                    ev.obstacleId = obs.id;
                    ev.type = obs.type;
                    ev.severity = classifyObstacleSeverity(obs.type, character);
                    ev.obstacleBounds = obs.bounds;
                    ev.timeOfImpact = toi;
                    outResult.enteredObstacles.push_back(ev);
                }
            }
        }

        // 2. Biscoitos colecionaveis (coleta unica garantida antes da reciclagem)
        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            Biscuit& biscuit = seg.biscuits[b];
            if (biscuit.collected) {
                continue;
            }
            if (testSweptAABB3D(prevPlayerBounds, currPlayerBounds, biscuit.bounds)) {
                biscuit.collected = true;
                ++outResult.biscuitsCollected;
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

} // namespace paw
