#include "gameplay/World.h"

#include <cmath>

namespace paw {

namespace {

unsigned int hashSegmentSeed(int segmentId, unsigned int salt) {
    unsigned int x = static_cast<unsigned int>(segmentId + 1) * 2654435761u ^ salt;
    x ^= (x >> 16);
    x *= 0x85ebca6bu;
    x ^= (x >> 13);
    return x;
}

float hashUnitFloat(int segmentId, unsigned int salt) {
    const unsigned int h = hashSegmentSeed(segmentId, salt) & 0xFFFFu;
    return static_cast<float>(h) / 65535.0f;
}

AABB expandAABB(const AABB& box, float padding) {
    const Vec3 pad(padding, padding, padding);
    return AABB(box.min - pad, box.max + pad);
}

} // namespace

World::World()
    : segments_(),
      segmentLength_(config::kSegmentLength),
      recycleMargin_(config::kRecycleBehindMargin),
      minForwardRunway_(config::kMinForwardRunway),
      rearIndex_(0),
      frontIndex_(0),
      nextSegmentId_(0),
      recycledCount_(0),
      ownerOutsideActiveWorld_(false),
      seed_(config::kDefaultWorldSeed),
      rng_(config::kDefaultWorldSeed),
      nextEntityId_(1u),
      lastSafeLane_(0),
      gameMode_(GameMode::Escape),
      verticalDebugCourseEnabled_(false),
      trampolineDebugCourseEnabled_(false),
      suppressObstacles_(false),
      debugCourseStage_(0),
      segmentsUntilNextHighWall_(0),
      segmentsUntilNextPowerUp_(2),
      activeWorldEvent_(WorldEventType::None),
      pendingVertical_() {}

void World::init(
    int segmentCount,
    float segmentLength,
    int initialRearSegments,
    float recycleMargin,
    float minForwardRunway,
    std::uint32_t seed,
    GameMode mode
) {
    gameMode_ = mode;
    const int safeCount = (segmentCount >= 2) ? segmentCount : config::kSegmentCount;
    segmentLength_ = (isFiniteFloat(segmentLength) && segmentLength > 1.0f)
        ? segmentLength
        : config::kSegmentLength;
    recycleMargin_ = (isFiniteFloat(recycleMargin) && recycleMargin >= 0.0f)
        ? recycleMargin
        : config::kRecycleBehindMargin;

    const float totalSpan = static_cast<float>(safeCount) * segmentLength_;
    const float maxAllowedRunway = totalSpan - segmentLength_ * 2.0f;
    float desiredRunway = (isFiniteFloat(minForwardRunway) && minForwardRunway > 0.0f)
        ? minForwardRunway
        : config::kMinForwardRunway;
    if (maxAllowedRunway > 0.0f && desiredRunway > maxAllowedRunway) {
        desiredRunway = maxAllowedRunway;
    }
    minForwardRunway_ = desiredRunway;

    const int safeRearCount = clamp(initialRearSegments, 0, safeCount - 1);

    seed_ = seed;
    rng_.seed(seed_);
    nextEntityId_ = 1u;
    lastSafeLane_ = 0;
    debugCourseStage_ = 0;
    suppressObstacles_ = false;
    segmentsUntilNextHighWall_ = 0;
    segmentsUntilNextPowerUp_ = 2;
    activeWorldEvent_ = WorldEventType::None;
    pendingVertical_ = PendingVerticalContinuation();

    // Pre-alocacao unica do pool de segmentos e buffers internos
    segments_.assign(static_cast<std::size_t>(safeCount), Segment());
    nextSegmentId_ = 0;
    recycledCount_ = 0;
    ownerOutsideActiveWorld_ = false;

    const float initialBackZ = static_cast<float>(safeRearCount) * segmentLength_;
    for (int i = 0; i < safeCount; ++i) {
        Segment& seg = segments_[static_cast<std::size_t>(i)];
        seg.obstacles.reserve(static_cast<std::size_t>(config::kMaxObstaclesPerSegment));
        seg.biscuits.reserve(static_cast<std::size_t>(config::kMaxBiscuitsPerSegment));
        seg.surfaces.reserve(static_cast<std::size_t>(config::kMaxSurfacesPerSegment));
        seg.trampolines.reserve(static_cast<std::size_t>(config::kMaxTrampolinesPerSegment));
        seg.powerUps.reserve(static_cast<std::size_t>(config::kMaxPowerUpsPerSegment));
        seg.dynamicProps.reserve(static_cast<std::size_t>(config::kMaxDynamicPropsPerSegment));
        seg.id = nextSegmentId_++;
        seg.zBack = (i == 0)
            ? initialBackZ
            : segments_[static_cast<std::size_t>(i - 1)].zFront;
        seg.zFront = seg.zBack - segmentLength_;
        populateDecor(seg);
        populateGameplayContent(seg, 0.0f);
    }

    rearIndex_ = 0;
    frontIndex_ = safeCount - 1;
}

int World::update(
    float entityAZ,
    float entityBZ,
    float difficultyFactor,
    std::uint64_t entityASurfaceId,
    std::uint64_t entityBSurfaceId
) {
    const int count = segmentCount();
    if (count < 2 || !isFiniteFloat(entityAZ) || !isFiniteFloat(entityBZ)) {
        return 0;
    }

    const float clampedDifficulty = isFiniteFloat(difficultyFactor)
        ? clamp(difficultyFactor, 0.0f, 1.0f)
        : 0.0f;

    int recycledThisUpdate = 0;
    // Em -Z: menor Z = entidade mais avancada (cachorro nos dois modos);
    // maior Z = entidade mais atrasada (tutora nos dois modos).
    const float frontmostZ = (entityAZ < entityBZ) ? entityAZ : entityBZ;
    const float backmostZ = (entityAZ > entityBZ) ? entityAZ : entityBZ;

    for (int iter = 0; iter < count; ++iter) {
        const Segment& rearSeg = segments_[static_cast<std::size_t>(rearIndex_)];

        // Garantia critica (Secao 14): jamais reciclar segmento cuja superficie sustenta um personagem
        if (segmentContainsSurfaceId(rearSeg, entityASurfaceId) ||
            segmentContainsSurfaceId(rearSeg, entityBSurfaceId)) {
            break;
        }

        const float currentMinFrontZ = segments_[static_cast<std::size_t>(frontIndex_)].zFront;
        const float forwardRunway = frontmostZ - currentMinFrontZ;

        // Regra 1 (primaria): intervalo completo [zFront, zBack] inteiramente atras
        // de ambas as entidades + margem de seguranca.
        const bool strictlyBehindBoth = (rearSeg.zFront > backmostZ + recycleMargin_);

        // Regra 2 (salvaguarda de horizonte): impede que uma entidade traseira excessivamente
        // distante bloqueie indefinidamente a reciclagem, preservando sempre o
        // segmento da entidade mais avancada e sem teletransporte.
        const bool strictlyBehindFrontmost = (rearSeg.zFront > frontmostZ + recycleMargin_);
        const bool horizonAtRisk = (forwardRunway < minForwardRunway_);

        if (strictlyBehindBoth || (horizonAtRisk && strictlyBehindFrontmost)) {
            recycleRearmostSegment(clampedDifficulty);
            ++recycledThisUpdate;
        } else {
            break;
        }
    }

    ownerOutsideActiveWorld_ = (backmostZ > segments_[static_cast<std::size_t>(rearIndex_)].zBack);
    return recycledThisUpdate;
}

void World::clearAllGameplayEntities() {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        segments_[i].obstacles.clear();
        segments_[i].biscuits.clear();
        segments_[i].surfaces.clear();
        segments_[i].trampolines.clear();
        segments_[i].powerUps.clear();
        segments_[i].dynamicProps.clear();
        segments_[i].hasGameplayRows = false;
        segments_[i].verticalPattern = VerticalPatternType::Conventional;
        segments_[i].routeProfile = SegmentRouteProfile::Safe;
    }
    pendingVertical_ = PendingVerticalContinuation();
}

void World::clearAllObstaclesAndHazards() {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        Segment& seg = segments_[i];
        seg.obstacles.clear();
        seg.dynamicProps.clear();
        seg.surfaces.clear();
        seg.trampolines.clear();
        seg.hasGameplayRows = false;
        seg.verticalPattern = VerticalPatternType::Conventional;
        seg.routeProfile = SegmentRouteProfile::Safe;
        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            if (seg.biscuits[b].position.y > 0.65f) {
                const float dy = 0.45f - seg.biscuits[b].position.y;
                seg.biscuits[b].position.y = 0.45f;
                seg.biscuits[b].bounds.min.y += dy;
                seg.biscuits[b].bounds.max.y += dy;
            }
        }
    }
    pendingVertical_ = PendingVerticalContinuation();
}

void World::repopulateObstaclesSafelyAhead(float maxAllowedZBack, float difficultyFactor) {
    pendingVertical_ = PendingVerticalContinuation();
    const int count = segmentCount();
    for (int order = 0; order < count; ++order) {
        const int idx = (rearIndex_ + order) % count;
        Segment& seg = segments_[static_cast<std::size_t>(idx)];
        if (seg.zBack <= maxAllowedZBack && seg.obstacles.empty() && seg.surfaces.empty()) {
            populateGameplayContent(seg, difficultyFactor);
        }
    }
}

bool World::addManualObstacle(const Obstacle& obstacle) {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(obstacle.position.z)) {
            segments_[i].obstacles.push_back(obstacle);
            return true;
        }
    }
    return false;
}

bool World::addManualBiscuit(const Biscuit& biscuit) {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(biscuit.position.z)) {
            segments_[i].biscuits.push_back(biscuit);
            return true;
        }
    }
    return false;
}

bool World::addManualSurface(const WalkableSurface& surface) {
    const float midZ = 0.5f * (surface.zFront + surface.zBack);
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(midZ)) {
            WalkableSurface copy = surface;
            copy.segmentId = segments_[i].id;
            segments_[i].surfaces.push_back(copy);
            return true;
        }
    }
    return false;
}

bool World::addManualWalkableVehicle(
    std::uint64_t obstacleId,
    std::uint64_t surfaceId,
    ObstacleVisualStyle style,
    int lane,
    float zBack,
    float customHeight
) {
    float w = config::kTruckWidth;
    float len = config::kTruckLength;
    float h = config::kTruckHeight;
    getWalkableVehicleDimensions(style, w, len, h);
    if (customHeight > 0.1f) {
        h = customHeight;
    }

    const int safeLane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float centerX = config::laneToWorldX(safeLane);
    const float zFront = zBack - len;
    const float centerZ = 0.5f * (zBack + zFront);

    Obstacle obs;
    obs.id = obstacleId;
    obs.type = ObstacleType::WalkableVehicle;
    obs.visualStyle = style;
    obs.lane = safeLane;
    obs.position = Vec3(centerX, 0.0f, centerZ);
    obs.bounds = AABB(
        Vec3(centerX - w * 0.5f, 0.0f, zFront),
        Vec3(centerX + w * 0.5f, h, zBack)
    );

    const WalkableSurface surf = WalkableSurface::makeFlatPlatform(
        surfaceId, -1, obstacleId, safeLane, centerX, w, zFront, zBack, h
    );

    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(centerZ)) {
            segments_[i].obstacles.push_back(obs);
            WalkableSurface sCopy = surf;
            sCopy.segmentId = segments_[i].id;
            segments_[i].surfaces.push_back(sCopy);
            return true;
        }
    }
    return false;
}

bool World::addManualRamp(
    std::uint64_t surfaceId,
    int lane,
    float zBack,
    float length,
    float startHeight,
    float endHeight
) {
    const int safeLane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float centerX = config::laneToWorldX(safeLane);
    const float safeLen = (length > 0.5f) ? length : config::kRampTruckLength;
    const float zFront = zBack - safeLen;
    const WalkableSurface ramp = WalkableSurface::makeRamp(
        surfaceId, -1, safeLane, centerX, config::kRampWidth, zFront, zBack, startHeight, endHeight
    );
    return addManualSurface(ramp);
}

bool World::addManualTrampoline(const Trampoline& trampoline) {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(trampoline.position.z)) {
            Trampoline copy = trampoline;
            copy.segmentId = segments_[i].id;
            segments_[i].trampolines.push_back(copy);
            return true;
        }
    }
    return false;
}

bool World::addManualHighWall(
    std::uint64_t obstacleId,
    int lane,
    float worldZ,
    ObstacleVisualStyle style,
    float customHeight,
    float customThickness
) {
    const Obstacle wall = createCanonicalHighWall(
        obstacleId, lane, worldZ, style, customHeight, customThickness
    );
    return addManualObstacle(wall);
}

bool World::addManualPowerUp(const PowerUpItem& powerUp) {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(powerUp.position.z)) {
            segments_[i].powerUps.push_back(powerUp);
            return true;
        }
    }
    return false;
}

bool World::addManualDynamicProp(const DynamicProp& prop) {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(prop.position.z)) {
            segments_[i].dynamicProps.push_back(prop);
            return true;
        }
    }
    return false;
}

void World::updateTrampolineAnimations(float dt) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }
    for (std::size_t s = 0; s < segments_.size(); ++s) {
        std::vector<Trampoline>& tramps = segments_[s].trampolines;
        for (std::size_t t = 0; t < tramps.size(); ++t) {
            if (tramps[t].bounceAnimTimer > 0.0f) {
                tramps[t].bounceAnimTimer -= dt;
                if (tramps[t].bounceAnimTimer < 0.0f) {
                    tramps[t].bounceAnimTimer = 0.0f;
                }
            }
        }
    }
}

void World::updateDynamicProps(float dt) {
    if (!isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    for (std::size_t s = 0; s < segments_.size(); ++s) {
        Segment& seg = segments_[s];
        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            Obstacle& obs = seg.obstacles[o];
            if (obs.destroyed && obs.destroyAnimTimer < 1.0f) {
                obs.destroyAnimTimer = clamp(obs.destroyAnimTimer + dt * 3.0f, 0.0f, 1.0f);
            }
        }

        for (std::size_t p = 0; p < seg.dynamicProps.size(); ++p) {
            DynamicProp& prop = seg.dynamicProps[p];
            prop.phaseTimer += dt;
            if (prop.destroyed) {
                prop.activeHazard = false;
                continue;
            }

            switch (prop.type) {
                case DynamicPropType::WaterSprinkler: {
                    const float cycle = std::fmod(prop.phaseTimer + prop.cycleOffset, 4.8f);
                    if (cycle < 2.2f) {
                        prop.openness = 0.0f; // Inativo
                        prop.activeHazard = false;
                    } else if (cycle < 3.0f) {
                        prop.openness = 0.5f; // Aviso antes de ligar
                        prop.activeHazard = false;
                    } else {
                        prop.openness = 1.0f; // Jato ativo
                        prop.activeHazard = true;
                    }
                    break;
                }
                case DynamicPropType::RollingBall: {
                    const float xPos = std::sin(prop.phaseTimer * 1.45f + prop.cycleOffset) * config::kLaneWidth;
                    const float dx = xPos - prop.position.x;
                    prop.position.x = xPos;
                    prop.spinDegrees += (dx / 0.34f) * kRadToDeg;
                    prop.bounds = AABB::fromCenterExtents(
                        Vec3(prop.position.x, 0.34f, prop.position.z),
                        Vec3(0.34f, 0.34f, 0.34f)
                    );
                    prop.activeHazard = true;
                    break;
                }
                case DynamicPropType::TimedGate: {
                    const float cycle = std::fmod(prop.phaseTimer + prop.cycleOffset, 5.9f);
                    if (cycle < 2.4f) {
                        prop.openness = 1.0f; // Aberto
                    } else if (cycle < 3.3f) {
                        const float u = (cycle - 2.4f) / 0.9f;
                        prop.openness = lerp(0.85f, 0.50f, u); // Fechando (aviso)
                    } else if (cycle < 5.3f) {
                        prop.openness = 0.0f; // Fechado
                    } else {
                        const float u = (cycle - 5.3f) / 0.6f;
                        prop.openness = clamp(u, 0.0f, 1.0f); // Abrindo
                    }
                    prop.activeHazard = (prop.openness < 0.70f);
                    break;
                }
                case DynamicPropType::MudPuddle:
                    prop.activeHazard = true;
                    break;
                case DynamicPropType::LeafPile:
                default:
                    prop.activeHazard = false;
                    break;
            }
        }
    }
}

void World::setVerticalDebugCourseEnabled(bool enabled) {
    verticalDebugCourseEnabled_ = enabled;
    if (enabled) {
        trampolineDebugCourseEnabled_ = false;
    }
}

void World::setTrampolineDebugCourseEnabled(bool enabled) {
    trampolineDebugCourseEnabled_ = enabled;
    if (enabled) {
        verticalDebugCourseEnabled_ = false;
    }
}

const Segment& World::segmentAtOrder(int orderedIndex) const {
    const int count = segmentCount();
    const int safeOrder = clamp(orderedIndex, 0, count - 1);
    const int actualIndex = (rearIndex_ + safeOrder) % count;
    return segments_[static_cast<std::size_t>(actualIndex)];
}

int World::activeObstacleCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        total += static_cast<int>(segments_[i].obstacles.size());
    }
    return total;
}

int World::activeBiscuitCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        total += static_cast<int>(segments_[i].biscuits.size());
    }
    return total;
}

int World::activePlatformCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const std::vector<WalkableSurface>& list = segments_[i].surfaces;
        for (std::size_t j = 0; j < list.size(); ++j) {
            if (list[j].active && list[j].type == SurfaceType::FlatPlatform) {
                ++total;
            }
        }
    }
    return total;
}

int World::activeRampCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const std::vector<WalkableSurface>& list = segments_[i].surfaces;
        for (std::size_t j = 0; j < list.size(); ++j) {
            if (list[j].active && list[j].type == SurfaceType::Ramp) {
                ++total;
            }
        }
    }
    return total;
}

int World::activeTrampolineCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const std::vector<Trampoline>& list = segments_[i].trampolines;
        for (std::size_t j = 0; j < list.size(); ++j) {
            if (list[j].active) {
                ++total;
            }
        }
    }
    return total;
}

int World::activeHighWallCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const std::vector<Obstacle>& list = segments_[i].obstacles;
        for (std::size_t j = 0; j < list.size(); ++j) {
            if (list[j].type == ObstacleType::HighWall) {
                ++total;
            }
        }
    }
    return total;
}

VerticalPatternType World::activeVerticalPatternAtZ(float z) const {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(z)) {
            return segments_[i].verticalPattern;
        }
    }
    return VerticalPatternType::Conventional;
}

int World::totalUncollectedBiscuitCount() const {
    int total = 0;
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        const std::vector<Biscuit>& list = segments_[i].biscuits;
        for (std::size_t b = 0; b < list.size(); ++b) {
            if (!list[b].collected) {
                ++total;
            }
        }
    }
    return total;
}

float World::minFrontZ() const {
    if (segments_.empty()) {
        return 0.0f;
    }
    return segments_[static_cast<std::size_t>(frontIndex_)].zFront;
}

float World::maxBackZ() const {
    if (segments_.empty()) {
        return 0.0f;
    }
    return segments_[static_cast<std::size_t>(rearIndex_)].zBack;
}

bool World::isZCovered(float z) const {
    for (std::size_t i = 0; i < segments_.size(); ++i) {
        if (segments_[i].containsZ(z)) {
            return true;
        }
    }
    return false;
}

Obstacle World::createCanonicalObstacle(
    std::uint64_t id,
    ObstacleType type,
    ObstacleVisualStyle style,
    int lane,
    float worldZ,
    GameMode mode
) {
    Obstacle obs;
    obs.id = id;
    obs.type = type;
    obs.visualStyle = style;
    obs.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    obs.position = Vec3(config::laneToWorldX(obs.lane), 0.0f, worldZ);
    obs.hitTriggered = false;
    obs.ownerHitTriggered = false;
    obs.dogAiHitTriggered = false;

    const float x = obs.position.x;
    const float shrink = config::kObstacleHitboxShrink;
    const float overheadMinY = (mode == GameMode::Rescue)
        ? config::kRescueOverheadClearanceY
        : config::kOverheadClearanceY;
    const float overheadTopY = (mode == GameMode::Rescue)
        ? config::kRescueOverheadTopY
        : config::kOverheadTopY;
    const float benchTopY = (mode == GameMode::Rescue) ? 2.25f : 1.68f;

    switch (style) {
        case ObstacleVisualStyle::Cone:
            obs.bounds = AABB(
                Vec3(x - (0.42f - shrink), 0.0f, worldZ - (0.42f - shrink)),
                Vec3(x + (0.42f - shrink), 0.68f, worldZ + (0.42f - shrink))
            );
            break;
        case ObstacleVisualStyle::SmallCrate:
            obs.bounds = AABB(
                Vec3(x - (0.52f - shrink), 0.0f, worldZ - (0.52f - shrink)),
                Vec3(x + (0.52f - shrink), 0.68f, worldZ + (0.52f - shrink))
            );
            break;
        case ObstacleVisualStyle::LowFence:
            obs.bounds = AABB(
                Vec3(x - (0.90f - shrink), 0.0f, worldZ - (0.24f - shrink)),
                Vec3(x + (0.90f - shrink), config::kLowObstacleHeight, worldZ + (0.24f - shrink))
            );
            break;
        case ObstacleVisualStyle::CardboardBox:
            obs.destructible = true;
            obs.bounds = AABB(
                Vec3(x - (0.46f - shrink), 0.0f, worldZ - (0.42f - shrink)),
                Vec3(x + (0.46f - shrink), 0.66f, worldZ + (0.42f - shrink))
            );
            break;
        case ObstacleVisualStyle::InteractiveTrashBin:
            obs.destructible = true;
            obs.bounds = AABB(
                Vec3(x - (0.36f - shrink), 0.0f, worldZ - (0.36f - shrink)),
                Vec3(x + (0.36f - shrink), 0.70f, worldZ + (0.36f - shrink))
            );
            break;
        case ObstacleVisualStyle::ParkedCar:
            obs.bounds = AABB(
                Vec3(x - (0.86f - shrink), 0.0f, worldZ - (1.60f - shrink)),
                Vec3(x + (0.86f - shrink), 2.05f, worldZ + (1.60f - shrink))
            );
            break;
        case ObstacleVisualStyle::LargeTrashBin:
            obs.bounds = AABB(
                Vec3(x - (0.78f - shrink), 0.0f, worldZ - (0.68f - shrink)),
                Vec3(x + (0.78f - shrink), 2.00f, worldZ + (0.68f - shrink))
            );
            break;
        case ObstacleVisualStyle::HighBarrier:
            obs.bounds = AABB(
                Vec3(x - (0.92f - shrink), 0.0f, worldZ - (0.34f - shrink)),
                Vec3(x + (0.92f - shrink), config::kHighObstacleHeight, worldZ + (0.34f - shrink))
            );
            break;
        case ObstacleVisualStyle::OverheadBarrier:
            obs.bounds = AABB(
                Vec3(x - (0.92f - shrink), overheadMinY, worldZ - (0.32f - shrink)),
                Vec3(x + (0.92f - shrink), overheadTopY, worldZ + (0.32f - shrink))
            );
            break;
        case ObstacleVisualStyle::GardenBench:
            obs.bounds = AABB(
                Vec3(x - (0.90f - shrink), overheadMinY, worldZ - (0.52f - shrink)),
                Vec3(x + (0.90f - shrink), benchTopY, worldZ + (0.52f - shrink))
            );
            break;
        case ObstacleVisualStyle::ParkedTruck:
        case ObstacleVisualStyle::ParkedVan:
        case ObstacleVisualStyle::LoadingTrailer:
        case ObstacleVisualStyle::ConstructionPlatform: {
            float w = config::kTruckWidth;
            float len = config::kTruckLength;
            float h = config::kTruckHeight;
            getWalkableVehicleDimensions(style, w, len, h);
            obs.bounds = AABB(
                Vec3(x - w * 0.5f, 0.0f, worldZ - len * 0.5f),
                Vec3(x + w * 0.5f, h, worldZ + len * 0.5f)
            );
            break;
        }
        case ObstacleVisualStyle::BrickWall:
        case ObstacleVisualStyle::HighWoodFence:
        case ObstacleVisualStyle::ConstructionHoarding:
            obs.type = ObstacleType::HighWall;
            obs.bounds = AABB(
                Vec3(x - config::kHighWallWidth * 0.5f, 0.0f, worldZ - config::kHighWallThickness * 0.5f),
                Vec3(x + config::kHighWallWidth * 0.5f, config::kHighWallHeight, worldZ + config::kHighWallThickness * 0.5f)
            );
            break;
        case ObstacleVisualStyle::DogGatePassage:
        default:
            // Passagem exclusiva do cachorro: abertura inferior [0, 0.82m] comporta
            // o cachorro (0.65m em pe / 0.32m agachado), mas bloqueia a
            // tutora (1.72m), cujo volume intercepta [0.82m, 2.05m].
            obs.bounds = AABB(
                Vec3(x - (0.92f - shrink), config::kNarrowPassageClearanceY, worldZ - (0.28f - shrink)),
                Vec3(x + (0.92f - shrink), config::kNarrowPassageTopY, worldZ + (0.28f - shrink))
            );
            break;
    }

    return obs;
}

Biscuit World::createCanonicalBiscuit(
    std::uint64_t id,
    int lane,
    float worldY,
    float worldZ
) {
    Biscuit b;
    b.id = id;
    b.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    b.position = Vec3(config::laneToWorldX(b.lane), worldY, worldZ);
    const float horizontalR = config::kBiscuitHalfSize + config::kBiscuitPickupMargin;
    const float verticalR = 0.18f;
    b.bounds = AABB::fromCenterExtents(b.position, Vec3(horizontalR, verticalR, horizontalR));
    b.collected = false;
    b.beingPulled = false;
    return b;
}

PowerUpItem World::createCanonicalPowerUp(
    std::uint64_t id,
    PowerUpType type,
    int lane,
    float worldY,
    float worldZ
) {
    PowerUpItem item;
    item.id = id;
    item.type = type;
    item.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    item.position = Vec3(config::laneToWorldX(item.lane), worldY, worldZ);
    item.bounds = AABB::fromCenterExtents(item.position, Vec3(0.42f, 0.42f, 0.42f));
    item.collected = false;
    return item;
}

DynamicProp World::createCanonicalDynamicProp(
    std::uint64_t id,
    DynamicPropType type,
    int lane,
    float worldZ,
    float cycleOffset
) {
    DynamicProp prop;
    prop.id = id;
    prop.type = type;
    prop.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float x = config::laneToWorldX(prop.lane);
    prop.basePosition = Vec3(x, 0.0f, worldZ);
    prop.position = prop.basePosition;
    prop.cycleOffset = cycleOffset;
    prop.phaseTimer = 0.0f;

    switch (type) {
        case DynamicPropType::LeafPile:
            prop.destructible = true;
            prop.activeHazard = false;
            prop.bounds = AABB(Vec3(x - 0.56f, 0.0f, worldZ - 0.56f), Vec3(x + 0.56f, 0.34f, worldZ + 0.56f));
            break;
        case DynamicPropType::MudPuddle:
            prop.activeHazard = true;
            prop.bounds = AABB(Vec3(x - 0.66f, 0.0f, worldZ - 0.66f), Vec3(x + 0.66f, 0.09f, worldZ + 0.66f));
            break;
        case DynamicPropType::WaterSprinkler:
            prop.activeHazard = false;
            prop.bounds = AABB(Vec3(x - 0.56f, 0.0f, worldZ - 0.56f), Vec3(x + 0.56f, 0.85f, worldZ + 0.56f));
            break;
        case DynamicPropType::RollingBall:
            prop.activeHazard = true;
            prop.position.y = 0.34f;
            prop.bounds = AABB::fromCenterExtents(Vec3(x, 0.34f, worldZ), Vec3(0.34f, 0.34f, 0.34f));
            break;
        case DynamicPropType::TimedGate:
        default:
            prop.activeHazard = false;
            prop.bounds = AABB(Vec3(x - 0.88f, 0.0f, worldZ - 0.22f), Vec3(x + 0.88f, 1.48f, worldZ + 0.22f));
            break;
    }
    return prop;
}

Trampoline World::createCanonicalTrampoline(
    std::uint64_t id,
    int lane,
    float worldZ,
    float baseY,
    float boostVelocity
) {
    Trampoline tramp;
    tramp.id = id;
    tramp.segmentId = -1;
    tramp.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float safeBaseY = (baseY > 0.0f) ? baseY : 0.0f;
    const float x = config::laneToWorldX(tramp.lane);
    tramp.position = Vec3(x, safeBaseY, worldZ);
    tramp.baseY = safeBaseY;
    tramp.width = config::kTrampolineWidth;
    tramp.length = config::kTrampolineLength;
    tramp.padHeight = config::kTrampolinePadHeight;
    tramp.boostVelocity = (boostVelocity > 0.0f) ? boostVelocity : config::kTrampolineBoostVelocity;

    // Area fisica ativa ligeiramente recuada para corresponder a lona elastica circular visual
    const float activeHalfW = tramp.width * 0.48f;
    const float activeHalfL = tramp.length * 0.48f;
    tramp.activePadBounds = AABB(
        Vec3(x - activeHalfW, safeBaseY + config::kTrampolineFrameHeight, worldZ - activeHalfL),
        Vec3(x + activeHalfW, safeBaseY + tramp.padHeight, worldZ + activeHalfL)
    );
    tramp.supportFrameBounds = AABB(
        Vec3(x - tramp.width * 0.5f, safeBaseY, worldZ - tramp.length * 0.5f),
        Vec3(x + tramp.width * 0.5f, safeBaseY + config::kTrampolineFrameHeight, worldZ + tramp.length * 0.5f)
    );
    tramp.active = true;
    tramp.resetRuntimeState();
    return tramp;
}

Obstacle World::createCanonicalHighWall(
    std::uint64_t id,
    int lane,
    float worldZ,
    ObstacleVisualStyle style,
    float customHeight,
    float customThickness
) {
    Obstacle obs;
    obs.id = id;
    obs.type = ObstacleType::HighWall;
    obs.visualStyle = (style == ObstacleVisualStyle::HighWoodFence ||
                       style == ObstacleVisualStyle::ConstructionHoarding)
        ? style
        : ObstacleVisualStyle::BrickWall;
    obs.lane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    obs.position = Vec3(config::laneToWorldX(obs.lane), 0.0f, worldZ);

    const float h = (customHeight > 0.5f) ? customHeight : config::kHighWallHeight;
    const float thick = (customThickness > 0.1f) ? customThickness : config::kHighWallThickness;
    const float x = obs.position.x;
    obs.bounds = AABB(
        Vec3(x - config::kHighWallWidth * 0.5f, 0.0f, worldZ - thick * 0.5f),
        Vec3(x + config::kHighWallWidth * 0.5f, h, worldZ + thick * 0.5f)
    );
    obs.hitTriggered = false;
    obs.ownerHitTriggered = false;
    obs.dogAiHitTriggered = false;
    return obs;
}

void World::getWalkableVehicleDimensions(
    ObstacleVisualStyle style,
    float& outWidth,
    float& outLength,
    float& outHeight
) {
    switch (style) {
        case ObstacleVisualStyle::ParkedVan:
            outWidth = config::kVanWidth;
            outLength = config::kVanLength;
            outHeight = config::kVanHeight;
            break;
        case ObstacleVisualStyle::LoadingTrailer:
            outWidth = config::kTrailerWidth;
            outLength = config::kTrailerLength;
            outHeight = config::kTrailerHeight;
            break;
        case ObstacleVisualStyle::ConstructionPlatform:
            outWidth = config::kConstructionWidth;
            outLength = config::kConstructionLength;
            outHeight = config::kConstructionHeight;
            break;
        case ObstacleVisualStyle::ParkedTruck:
        default:
            outWidth = config::kTruckWidth;
            outLength = config::kTruckLength;
            outHeight = config::kTruckHeight;
            break;
    }
}

bool World::segmentContainsSurfaceId(const Segment& seg, std::uint64_t surfaceId) const {
    if (surfaceId == 0) {
        return false;
    }
    if (SurfaceSystem::isObstacleTopSurfaceId(surfaceId)) {
        const std::uint64_t obsId = SurfaceSystem::extractObstacleIdFromTopSurface(surfaceId);
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            if (seg.obstacles[i].id == obsId) {
                return true;
            }
        }
        return false;
    }
    for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
        if (seg.surfaces[i].id == surfaceId) {
            return true;
        }
    }
    return false;
}

void World::recycleRearmostSegment(float difficultyFactor) {
    Segment& rearSeg = segments_[static_cast<std::size_t>(rearIndex_)];
    const Segment& frontSeg = segments_[static_cast<std::size_t>(frontIndex_)];

    // Limpa conteudo anterior preservando capacidade pre-alocada
    rearSeg.obstacles.clear();
    rearSeg.biscuits.clear();
    rearSeg.surfaces.clear();
    rearSeg.trampolines.clear();
    rearSeg.powerUps.clear();
    rearSeg.dynamicProps.clear();
    rearSeg.hasGameplayRows = false;
    rearSeg.verticalPattern = VerticalPatternType::Conventional;
    rearSeg.routeProfile = SegmentRouteProfile::Safe;

    // Continuidade exata: borda traseira do novo segmento coincide com borda frontal anterior
    rearSeg.zBack = frontSeg.zFront;
    rearSeg.zFront = rearSeg.zBack - segmentLength_;
    rearSeg.id = nextSegmentId_++;
    populateDecor(rearSeg);
    populateGameplayContent(rearSeg, difficultyFactor);

    frontIndex_ = rearIndex_;
    rearIndex_ = (rearIndex_ + 1) % segmentCount();
    ++recycledCount_;
}

void World::populateGameplayContent(Segment& seg, float difficultyFactor) {
    seg.obstacles.clear();
    seg.biscuits.clear();
    seg.surfaces.clear();
    seg.trampolines.clear();
    seg.powerUps.clear();
    seg.dynamicProps.clear();
    seg.hasGameplayRows = false;
    seg.verticalPattern = VerticalPatternType::Conventional;
    seg.routeProfile = SegmentRouteProfile::Safe;
    seg.rowSafeLanes.fill(lastSafeLane_);

    if (trampolineDebugCourseEnabled_) {
        populateDebugTrampolineCourseSegment(seg);
        return;
    }

    if (verticalDebugCourseEnabled_) {
        populateDebugVerticalCourseSegment(seg);
        return;
    }

    // Durante os 5s de pista limpa apos quebra do escudo, nao gera obstaculos nem perigos
    if (suppressObstacles_) {
        const float startZ = seg.zBack - 3.5f;
        const int lane = lastSafeLane_;
        for (int k = 0; k < 3; ++k) {
            const float bz = startZ - static_cast<float>(k) * 4.5f;
            if (bz > seg.zFront + 1.0f) {
                seg.biscuits.push_back(createCanonicalBiscuit(nextEntityId_++, lane, 0.45f, bz));
            }
        }
        return;
    }

    // Segmentos atras da origem ou dentro da zona segura inicial permanecem sem obstaculos
    if (seg.zFront >= -config::kInitialSafeDistance) {
        // Coloca pequena trilha de boas-vindas de biscoitos/petiscos no trecho seguro
        if (seg.zBack <= 0.0f && seg.zFront >= -config::kInitialSafeDistance) {
            if (gameMode_ == GameMode::Rescue) {
                const float startZ = seg.zBack - 4.0f;
                for (int k = 0; k < 3; ++k) {
                    const float bz = startZ - static_cast<float>(k) * 4.5f;
                    if (bz > seg.zFront + 1.0f && bz < -5.0f) {
                        seg.biscuits.push_back(createCanonicalBiscuit(nextEntityId_++, 0, 0.45f, bz));
                    }
                }
            } else {
                const float startZ = seg.zBack - 5.0f;
                for (int k = 0; k < 3; ++k) {
                    const float bz = startZ - static_cast<float>(k) * 3.0f;
                    if (bz > seg.zFront + 1.0f && bz < -10.0f) {
                        seg.biscuits.push_back(createCanonicalBiscuit(nextEntityId_++, 0, 0.36f, bz));
                    }
                }
            }
        }
        return;
    }

    seg.hasGameplayRows = true;

    // Decrementa cooldowns de espacamento minimo em cada segmento jogavel
    if (segmentsUntilNextHighWall_ > 0) {
        --segmentsUntilNextHighWall_;
    }
    if (segmentsUntilNextPowerUp_ > 0) {
        --segmentsUntilNextPowerUp_;
    }

    // 1. Continua padrao vertical composto de 2 segmentos (Padroes C ou E)
    if (pendingVertical_.active) {
        seg.routeProfile = SegmentRouteProfile::Elevated;
        populatePendingVerticalContinuation(seg, difficultyFactor);
        return;
    }

    // 2. Introducao gradual de padroes verticais (Fases 3.3 e 3.4) sem saturar a pista:
    //    prioriza rampas/veiculos e espaca trampolins com muros altos para mantê-los especiais.
    const float diff = clamp(difficultyFactor, 0.0f, 1.0f);
    const float movingDayBonus = (activeWorldEvent_ == WorldEventType::MovingDay) ? 0.14f : 0.0f;
    const float verticalChance = clamp(((diff < 0.25f) ? 0.42f : ((diff < 0.55f) ? 0.54f : 0.62f)) + movingDayBonus, 0.0f, 0.80f);
    std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
    if (unitDist(rng_) < verticalChance) {
        const float trampolineShare = (diff < 0.25f) ? 0.22f : 0.26f;
        if (unitDist(rng_) < trampolineShare) {
            if (tryPopulateTrampolinePattern(seg, diff)) {
                seg.routeProfile = SegmentRouteProfile::Risky;
                if (segmentsUntilNextPowerUp_ <= 0 &&
                    static_cast<int>(seg.powerUps.size()) < config::kMaxPowerUpsPerSegment) {
                    const PowerUpType pType = (gameMode_ == GameMode::Rescue)
                        ? PowerUpType::FavoriteToy
                        : static_cast<PowerUpType>(rng_() % 3u);
                    const PowerUpItem pItem = createCanonicalPowerUp(
                        nextEntityId_++, pType, seg.rowSafeLanes[0], 0.52f, seg.zBack - 4.5f
                    );
                    if (!overlapsAnySegmentObstacle(seg, pItem.bounds, 0.25f)) {
                        seg.powerUps.push_back(pItem);
                        segmentsUntilNextPowerUp_ = config::kMinSegmentsBetweenPowerUps;
                    }
                }
                return;
            }
        }
        if (tryPopulateVerticalPattern(seg, diff)) {
            seg.routeProfile = SegmentRouteProfile::Elevated;
            return;
        }
    }

    // 3. Segmento convencional (2 fileiras com rota terrestre segura conectada)
    const float row0Z = seg.zBack - (segmentLength_ * 0.25f); // zBack - 4.5m
    const float row1Z = seg.zBack - (segmentLength_ * 0.75f); // zBack - 13.5m

    const int safeLane0 = pickNextSafeLane(lastSafeLane_);
    seg.rowSafeLanes[0] = safeLane0;
    spawnRowObstacles(seg, safeLane0, row0Z, difficultyFactor);
    lastSafeLane_ = safeLane0;

    const int safeLane1 = pickNextSafeLane(lastSafeLane_);
    seg.rowSafeLanes[1] = safeLane1;
    spawnRowObstacles(seg, safeLane1, row1Z, difficultyFactor);
    lastSafeLane_ = safeLane1;

    spawnSegmentBiscuits(seg, safeLane0, safeLane1, row0Z, row1Z);

    // Festival de Biscoitos (evento procedural leve): trilha extra em segmentos futuros
    if (activeWorldEvent_ == WorldEventType::CookieFestival && gameMode_ == GameMode::Escape) {
        spawnElevatedBiscuits(seg, safeLane1, row0Z - 2.0f, row1Z + 1.5f, 0.0f, 0.0f, 3);
    }

    // Power-up equilibrado (nunca dentro de obstaculo, espacamento >= 3 segmentos)
    if (segmentsUntilNextPowerUp_ <= 0 &&
        static_cast<int>(seg.powerUps.size()) < config::kMaxPowerUpsPerSegment &&
        unitDist(rng_) < 0.55f) {
        const PowerUpType pType = (gameMode_ == GameMode::Rescue)
            ? PowerUpType::FavoriteToy
            : static_cast<PowerUpType>(rng_() % 3u);
        const PowerUpItem pItem = createCanonicalPowerUp(
            nextEntityId_++, pType, safeLane1, 0.52f, 0.5f * (row0Z + row1Z)
        );
        if (!overlapsAnySegmentObstacle(seg, pItem.bounds, 0.25f)) {
            seg.powerUps.push_back(pItem);
            segmentsUntilNextPowerUp_ = config::kMinSegmentsBetweenPowerUps;
        }
    }

    // Obstaculos dinamicos essenciais e pilhas de folhas apos os primeiros 65m
    if (seg.zBack <= -config::kDynamicPropsStartDistance &&
        static_cast<int>(seg.dynamicProps.size()) < config::kMaxDynamicPropsPerSegment) {
        const float midZ = 0.5f * (row0Z + row1Z);
        int hazardLane = (safeLane0 == 0) ? 1 : 0;
        if (hazardLane == safeLane1) {
            hazardLane = (safeLane1 == -1) ? 1 : -1;
        }
        const float dynRoll = unitDist(rng_);
        if (dynRoll < 0.24f) {
            seg.routeProfile = SegmentRouteProfile::Risky;
            DynamicProp prop = createCanonicalDynamicProp(
                nextEntityId_++, DynamicPropType::MudPuddle, hazardLane, midZ
            );
            seg.dynamicProps.push_back(prop);
        } else if (dynRoll < 0.44f) {
            DynamicProp prop = createCanonicalDynamicProp(
                nextEntityId_++, DynamicPropType::LeafPile, safeLane0, row0Z + 2.2f
            );
            prop.hasHiddenBiscuit = ((rng_() % 2u) == 0u);
            if (!overlapsAnySegmentObstacle(seg, prop.bounds, 0.20f)) {
                seg.dynamicProps.push_back(prop);
            }
        } else if (dynRoll < 0.60f) {
            seg.routeProfile = SegmentRouteProfile::Risky;
            DynamicProp prop = createCanonicalDynamicProp(
                nextEntityId_++, DynamicPropType::WaterSprinkler, hazardLane, midZ,
                hashUnitFloat(seg.id, 701u) * 4.8f
            );
            seg.dynamicProps.push_back(prop);
        } else if (dynRoll < 0.74f && diff >= 0.12f) {
            seg.routeProfile = SegmentRouteProfile::Risky;
            DynamicProp prop = createCanonicalDynamicProp(
                nextEntityId_++, DynamicPropType::RollingBall, 0, midZ,
                hashUnitFloat(seg.id, 733u) * 3.14f
            );
            seg.dynamicProps.push_back(prop);
        } else if (dynRoll < 0.86f && diff >= 0.18f && hazardLane != safeLane0 && hazardLane != safeLane1) {
            seg.routeProfile = SegmentRouteProfile::Risky;
            DynamicProp prop = createCanonicalDynamicProp(
                nextEntityId_++, DynamicPropType::TimedGate, hazardLane, midZ,
                hashUnitFloat(seg.id, 757u) * 5.9f
            );
            seg.dynamicProps.push_back(prop);
        }
    }
}

void World::populateDebugVerticalCourseSegment(Segment& seg) {
    // Mantem pista plana inicial de 18m para leitura confortavel antes do primeiro veiculo
    if (seg.zFront >= -segmentLength_) {
        lastSafeLane_ = 0;
        seg.rowSafeLanes.fill(0);
        return;
    }

    seg.hasGameplayRows = true;
    seg.verticalPattern = VerticalPatternType::DebugVerticalCourse;

    // Faixa esquerda (-1) 100% livre no chao ao longo de todo o percurso de depuracao (Secao 30)
    const int safeLane = -1;
    seg.rowSafeLanes[0] = safeLane;
    seg.rowSafeLanes[1] = safeLane;
    lastSafeLane_ = safeLane;

    const int stage = debugCourseStage_ % 4;
    ++debugCourseStage_;

    if (stage == 0) {
        // 1. Caminhao sem rampa (faixa +1) + 2/3. Caminhao com rampa e plataforma longa (faixa 0)
        addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, 1, seg.zBack - 3.0f);

        float rampEndZ = 0.0f;
        if (addRampSurface(seg, 0, seg.zBack - 1.4f, config::kRampTruckLength, 0.0f, config::kTruckHeight, &rampEndZ)) {
            float truckEndZ = 0.0f;
            float truckTopY = 0.0f;
            if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, 0, rampEndZ, &truckEndZ, &truckTopY)) {
                spawnElevatedBiscuits(seg, 0, seg.zBack - 2.6f, rampEndZ + 0.8f, 0.45f, truckTopY - 0.30f, 2);
                spawnElevatedBiscuits(seg, 0, rampEndZ - 1.2f, truckEndZ + 1.2f, truckTopY, truckTopY, 3);
            }
        }
    } else if (stage == 1) {
        // 4. Segundo caminhao com espaco de salto valido (~3.0m apos Stage 0) na faixa 0
        // 5. Van em faixa adjacente (+1) permitindo transicao lateral/salto diagonal
        float truck2EndZ = 0.0f;
        float truck2TopY = 0.0f;
        if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, 0, seg.zBack - 0.6f, &truck2EndZ, &truck2TopY)) {
            spawnElevatedBiscuits(seg, 0, seg.zBack - 1.6f, truck2EndZ + 1.4f, truck2TopY, truck2TopY, 3);
        }

        float vanEndZ = 0.0f;
        float vanTopY = 0.0f;
        if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, 1, seg.zBack - 6.8f, &vanEndZ, &vanTopY)) {
            spawnElevatedBiscuits(seg, 1, seg.zBack - 7.8f, vanEndZ + 1.0f, vanTopY, vanTopY, 2);
        }
    } else if (stage == 2) {
        // 6. Reboque de altura inferior (0.78m) na faixa 0 + Plataforma de obra (1.35m) com rampa na faixa +1
        // 7. Biscoitos sobre superficies + 8. Retorno natural ao chao no final do segmento
        float trailerEndZ = 0.0f;
        float trailerTopY = 0.0f;
        if (addVehicleWithSurface(seg, ObstacleVisualStyle::LoadingTrailer, 0, seg.zBack - 2.0f, &trailerEndZ, &trailerTopY)) {
            spawnElevatedBiscuits(seg, 0, seg.zBack - 3.0f, trailerEndZ + 1.0f, trailerTopY, trailerTopY, 3);
        }

        float rampEndZ = 0.0f;
        if (addRampSurface(seg, 1, seg.zBack - 2.5f, config::kRampConstructionLength, 0.0f, config::kConstructionHeight, &rampEndZ)) {
            float deckEndZ = 0.0f;
            float deckTopY = 0.0f;
            if (addVehicleWithSurface(seg, ObstacleVisualStyle::ConstructionPlatform, 1, rampEndZ, &deckEndZ, &deckTopY)) {
                spawnElevatedBiscuits(seg, 1, rampEndZ - 1.0f, deckEndZ + 1.0f, deckTopY, deckTopY, 2);
            }
        }
    } else {
        // 9. Obstaculos convencionais apos a descida ao chao (faixa -1 permanece livre)
        const float row0Z = seg.zBack - 5.5f;
        const float row1Z = seg.zBack - 13.0f;
        const Obstacle lowObs = createCanonicalObstacle(
            nextEntityId_++, ObstacleType::LowJumpable, ObstacleVisualStyle::LowFence, 0, row0Z, gameMode_
        );
        const Obstacle overObs = createCanonicalObstacle(
            nextEntityId_++, ObstacleType::OverheadDuckable, ObstacleVisualStyle::OverheadBarrier, 1, row1Z, gameMode_
        );
        seg.obstacles.push_back(lowObs);
        seg.obstacles.push_back(overObs);
        spawnElevatedBiscuits(seg, -1, seg.zBack - 4.0f, seg.zFront + 4.0f, 0.0f, 0.0f, 3);
    }
}

void World::populateDebugTrampolineCourseSegment(Segment& seg) {
    // Mantem pista plana inicial de 18m para leitura confortavel antes do primeiro trampolim
    if (seg.zFront >= -segmentLength_) {
        lastSafeLane_ = 0;
        seg.rowSafeLanes.fill(0);
        return;
    }

    seg.hasGameplayRows = true;
    seg.verticalPattern = VerticalPatternType::DebugTrampolineCourse;

    // Faixa esquerda (-1) 100% livre no chao ao longo de todo o percurso F5 (Secao 29)
    const int safeLane = -1;
    seg.rowSafeLanes[0] = safeLane;
    seg.rowSafeLanes[1] = safeLane;
    lastSafeLane_ = safeLane;

    const float vBase = (gameMode_ == GameMode::Rescue)
        ? config::kRescueOwnerInitialSpeed
        : config::kPlayerInitialSpeed;
    const float entityHalfL = (gameMode_ == GameMode::Rescue)
        ? config::kOwnerHalfLength
        : config::kPlayerHalfLength;
    const float vMin = vBase * config::kCollisionSpeedMultiplier;
    const float vMax = (gameMode_ == GameMode::Rescue)
        ? (vBase * 1.05f)
        : (vBase * config::kMischiefSpeedMultiplier);
    const SurfaceSystem::WallClearanceWindow wallWin = SurfaceSystem::computeBoostedWallClearance(
        config::kTrampolinePadHeight,
        config::kTrampolineBoostVelocity,
        config::kGravity,
        config::kHighWallHeight,
        config::kHighWallThickness,
        entityHalfL,
        vMin,
        vMax,
        vBase
    );
    const float wallDist = wallWin.valid ? wallWin.optimalWallDist : 3.30f;

    const int stage = debugCourseStage_ % 4;
    ++debugCourseStage_;

    if (stage == 0) {
        // 1. Muro alto isolado sem trampolim (faixa +1, desviavel)
        addHighWallInSegment(seg, 1, seg.zBack - 7.5f, ObstacleVisualStyle::BrickWall);

        // 2/3/4. Trampolim seguido de muro alto + trilha de biscoitos no arco + area segura de aterrissagem (faixa 0)
        const float trampZ = seg.zBack - 2.6f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const float wallZ = launchZ - wallDist;
        std::uint64_t trampId = 0;
        std::uint64_t wallId = 0;
        if (addTrampolineInSegment(seg, 0, trampZ, 0.0f, config::kTrampolineBoostVelocity, &trampId) &&
            addHighWallInSegment(seg, 0, wallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
            for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                if (seg.trampolines[t].id == trampId) {
                    seg.trampolines[t].associatedWallId = wallId;
                    seg.trampolines[t].associatedWallZ = wallZ;
                    break;
                }
            }
            spawnBallisticBiscuitArc(
                seg, 0, launchZ, config::kTrampolinePadHeight,
                config::kTrampolineBoostVelocity, vBase, 0.22f, 0.78f, 4
            );
        }
    } else if (stage == 1) {
        // 5/6. Trampolim seguido de caminhao (2.25m) na faixa 0 + van (1.52m) adjacente na faixa +1
        const float trampZ = seg.zBack - 2.2f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const float truckZBack = launchZ - vBase * 0.62f;
        if (addTrampolineInSegment(seg, 0, trampZ, 0.0f, config::kTrampolineBoostVelocity)) {
            float truckEndZ = 0.0f;
            float truckTopY = 0.0f;
            if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, 0, truckZBack, &truckEndZ, &truckTopY)) {
                spawnBallisticBiscuitArc(
                    seg, 0, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.20f, 0.60f, 2
                );
                spawnElevatedBiscuits(seg, 0, truckZBack - 1.4f, truckEndZ + 1.2f, truckTopY, truckTopY, 3);
            }
        }
        float vanEndZ = 0.0f;
        float vanTopY = 0.0f;
        if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, 1, seg.zBack - 7.5f, &vanEndZ, &vanTopY)) {
            spawnElevatedBiscuits(seg, 1, seg.zBack - 8.5f, vanEndZ + 1.0f, vanTopY, vanTopY, 2);
        }
    } else if (stage == 2) {
        // Trampolim elevado sobre plataforma acessivel por rampa + muro alto + retorno ao chao (faixa 0)
        float rampEndZ = 0.0f;
        float trailerEndZ = 0.0f;
        float trailerTopY = 0.0f;
        if (addRampSurface(seg, 0, seg.zBack - 0.8f, config::kRampTrailerLength, 0.0f, config::kTrailerHeight, &rampEndZ) &&
            addVehicleWithSurface(seg, ObstacleVisualStyle::LoadingTrailer, 0, rampEndZ, &trailerEndZ, &trailerTopY)) {
            const float elevTrampZ = trailerEndZ + 1.25f;
            const float elevLaunchZ = elevTrampZ + config::kTrampolineLength * 0.48f;
            const float elevWallZ = elevLaunchZ - wallDist;
            std::uint64_t trampId = 0;
            std::uint64_t wallId = 0;
            if (addTrampolineInSegment(seg, 0, elevTrampZ, trailerTopY, config::kTrampolineBoostVelocity, &trampId) &&
                addHighWallInSegment(seg, 0, elevWallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == trampId) {
                        seg.trampolines[t].associatedWallId = wallId;
                        seg.trampolines[t].associatedWallZ = elevWallZ;
                        break;
                    }
                }
                spawnBallisticBiscuitArc(
                    seg, 0, elevLaunchZ, trailerTopY + config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.22f, 0.72f, 3
                );
            }
        }
    } else {
        // 8/9. Obstaculos convencionais (faixas 0 e +1) + rota terrestre alternativa livre (faixa -1)
        const Obstacle lowObs = createCanonicalObstacle(
            nextEntityId_++, ObstacleType::LowJumpable, ObstacleVisualStyle::LowFence, 0, seg.zBack - 6.0f, gameMode_
        );
        const Obstacle overObs = createCanonicalObstacle(
            nextEntityId_++, ObstacleType::OverheadDuckable, ObstacleVisualStyle::OverheadBarrier, 1, seg.zBack - 12.5f, gameMode_
        );
        seg.obstacles.push_back(lowObs);
        seg.obstacles.push_back(overObs);
        spawnElevatedBiscuits(seg, -1, seg.zBack - 4.0f, seg.zFront + 4.0f, 0.0f, 0.0f, 3);
    }
}

bool World::addTrampolineInSegment(
    Segment& seg,
    int lane,
    float centerZ,
    float baseY,
    float boostVelocity,
    std::uint64_t* outTrampolineId
) {
    if (static_cast<int>(seg.trampolines.size()) >= config::kMaxTrampolinesPerSegment) {
        return false;
    }

    const Trampoline candidate = createCanonicalTrampoline(
        nextEntityId_, lane, centerZ, baseY, boostVelocity
    );
    // Verifica que nenhum obstaculo solido acima da base bloqueia o trampolim
    for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
        const Obstacle& obs = seg.obstacles[i];
        if (obs.type == ObstacleType::WalkableVehicle &&
            baseY >= obs.bounds.max.y - config::kPlatformSurfaceGraceHeight) {
            continue;
        }
        const AABB padded = expandAABB(candidate.activePadBounds, 0.12f);
        if (intersects(padded, obs.bounds)) {
            return false;
        }
    }

    Trampoline stored = candidate;
    stored.id = nextEntityId_++;
    stored.segmentId = seg.id;
    seg.trampolines.push_back(stored);
    if (outTrampolineId != nullptr) {
        *outTrampolineId = stored.id;
    }
    return true;
}

bool World::addHighWallInSegment(
    Segment& seg,
    int lane,
    float centerZ,
    ObstacleVisualStyle style,
    std::uint64_t* outWallId
) {
    if (static_cast<int>(seg.obstacles.size()) >= config::kMaxObstaclesPerSegment) {
        return false;
    }
    const Obstacle candidate = createCanonicalHighWall(nextEntityId_, lane, centerZ, style);
    if (overlapsAnySegmentObstacle(seg, candidate.bounds, 0.14f)) {
        return false;
    }
    for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
        if (intersects(expandAABB(candidate.bounds, 0.25f), seg.trampolines[t].activePadBounds)) {
            return false;
        }
    }

    Obstacle stored = candidate;
    stored.id = nextEntityId_++;
    seg.obstacles.push_back(stored);
    if (outWallId != nullptr) {
        *outWallId = stored.id;
    }
    return true;
}

void World::spawnBallisticBiscuitArc(
    Segment& seg,
    int lane,
    float launchZ,
    float launchY,
    float boostVelocity,
    float nominalSpeed,
    float tStart,
    float tEnd,
    int count
) {
    if (count <= 0 || nominalSpeed <= kEpsilon) {
        return;
    }
    // Preserva escassez tatica de petiscos no Modo Resgate (maximo 2 por arco)
    const int cappedCount = (gameMode_ == GameMode::Rescue && count > 2) ? 2 : count;
    const float centerOffsetY = (gameMode_ == GameMode::Rescue) ? 0.68f : 0.36f;

    for (int i = 0; i < cappedCount; ++i) {
        if (static_cast<int>(seg.biscuits.size()) >= config::kMaxBiscuitsPerSegment) {
            break;
        }
        const float u = (cappedCount == 1)
            ? 0.5f
            : (static_cast<float>(i) / static_cast<float>(cappedCount - 1));
        const float t = lerp(tStart, tEnd, u);
        const float bz = launchZ - nominalSpeed * t;
        if (!seg.containsZ(bz)) {
            continue;
        }
        const float feetY = SurfaceSystem::sampleBallisticHeight(launchY, boostVelocity, config::kGravity, t);
        if (feetY < 0.0f) {
            continue;
        }
        const float itemY = feetY + centerOffsetY;
        const Biscuit candidate = createCanonicalBiscuit(nextEntityId_, lane, itemY, bz);
        if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.16f)) {
            ++nextEntityId_;
            seg.biscuits.push_back(candidate);
        }
    }
}

bool World::addVehicleWithSurface(
    Segment& seg,
    ObstacleVisualStyle style,
    int lane,
    float zBack,
    float* outZFront,
    float* outTopY
) {
    if (static_cast<int>(seg.obstacles.size()) >= config::kMaxObstaclesPerSegment ||
        static_cast<int>(seg.surfaces.size()) >= config::kMaxSurfacesPerSegment) {
        return false;
    }

    float w = config::kTruckWidth;
    float len = config::kTruckLength;
    float h = config::kTruckHeight;
    getWalkableVehicleDimensions(style, w, len, h);

    const int safeLane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float centerX = config::laneToWorldX(safeLane);
    const float zFront = zBack - len;
    const float centerZ = 0.5f * (zBack + zFront);

    const Obstacle obs = createCanonicalObstacle(
        nextEntityId_, ObstacleType::WalkableVehicle, style, safeLane, centerZ, gameMode_
    );
    // Permite emenda exata (ramp.zFront == truck.zBack) sem acusar sobreposicao interna falsa
    if (overlapsAnySegmentObstacle(seg, obs.bounds, 0.08f) ||
        overlapsAnySegmentSurface(seg, centerX - w * 0.5f, centerX + w * 0.5f, zFront, zBack, -0.02f)) {
        return false;
    }

    const std::uint64_t obsId = nextEntityId_++;
    Obstacle storedObs = obs;
    storedObs.id = obsId;
    seg.obstacles.push_back(storedObs);

    const std::uint64_t surfId = nextEntityId_++;
    const WalkableSurface platform = WalkableSurface::makeFlatPlatform(
        surfId, seg.id, obsId, safeLane, centerX, w, zFront, zBack, h
    );
    seg.surfaces.push_back(platform);

    if (outZFront != nullptr) {
        *outZFront = zFront;
    }
    if (outTopY != nullptr) {
        *outTopY = h;
    }
    return true;
}

bool World::addRampSurface(
    Segment& seg,
    int lane,
    float zBack,
    float length,
    float startHeight,
    float endHeight,
    float* outZFront
) {
    if (static_cast<int>(seg.surfaces.size()) >= config::kMaxSurfacesPerSegment) {
        return false;
    }

    const int safeLane = clamp(lane, config::kMinLaneIndex, config::kMaxLaneIndex);
    const float centerX = config::laneToWorldX(safeLane);
    const float safeLen = (length > 0.5f) ? length : config::kRampTruckLength;
    const float zFront = zBack - safeLen;

    // Valida ausencia de obstaculo bloqueando a entrada ou o corpo da rampa (Secao 13)
    const AABB rampCheck(
        Vec3(centerX - config::kRampWidth * 0.5f, 0.0f, zFront),
        Vec3(centerX + config::kRampWidth * 0.5f, (endHeight > startHeight ? endHeight : startHeight), zBack + 0.4f)
    );
    if (overlapsAnySegmentObstacle(seg, rampCheck, 0.04f) ||
        overlapsAnySegmentSurface(seg, centerX - config::kRampWidth * 0.5f, centerX + config::kRampWidth * 0.5f, zFront, zBack, -0.02f)) {
        return false;
    }

    const std::uint64_t surfId = nextEntityId_++;
    const WalkableSurface ramp = WalkableSurface::makeRamp(
        surfId, seg.id, safeLane, centerX, config::kRampWidth, zFront, zBack, startHeight, endHeight
    );
    seg.surfaces.push_back(ramp);

    if (outZFront != nullptr) {
        *outZFront = zFront;
    }
    return true;
}

void World::spawnElevatedBiscuits(
    Segment& seg,
    int lane,
    float zStart,
    float zEnd,
    float startSurfaceY,
    float endSurfaceY,
    int count
) {
    if (count <= 0) {
        return;
    }
    // No Modo Resgate, preserva a escassez tatica de petiscos (no maximo 2 por trecho elevado)
    const int cappedCount = (gameMode_ == GameMode::Rescue && count > 2) ? 2 : count;

    for (int i = 0; i < cappedCount; ++i) {
        if (static_cast<int>(seg.biscuits.size()) >= config::kMaxBiscuitsPerSegment) {
            break;
        }
        const float t = (cappedCount == 1)
            ? 0.5f
            : (static_cast<float>(i) / static_cast<float>(cappedCount - 1));
        const float bz = lerp(zStart, zEnd, t);
        const float surfaceY = lerp(startSurfaceY, endSurfaceY, t);
        const float itemY = surfaceY + config::kElevatedBiscuitOffsetY;

        const Biscuit candidate = createCanonicalBiscuit(nextEntityId_, lane, itemY, bz);
        if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.06f)) {
            ++nextEntityId_;
            seg.biscuits.push_back(candidate);
        }
    }
}

bool World::tryPopulateVerticalPattern(Segment& seg, float difficultyFactor) {
    // Mantem obrigatoriamente uma faixa terrestre 100% livre (safeLane) ao longo de todo o segmento
    const int safeLane = pickNextSafeLane(lastSafeLane_);
    int otherLanes[2];
    int otherCount = 0;
    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        if (lane != safeLane) {
            otherLanes[otherCount++] = lane;
        }
    }
    if (otherCount < 2) {
        return false;
    }

    // Selecao de padrao conforme progressao de dificuldade (Secao 15)
    std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
    const float roll = unitDist(rng_);
    VerticalPatternType chosen = VerticalPatternType::TruckWithRamp;

    if (difficultyFactor < 0.25f) {
        // Nivel inicial: caminhoes isolados, rampas simples e plataformas de obra
        if (roll < 0.35f) {
            chosen = VerticalPatternType::IsolatedTruck;
        } else if (roll < 0.78f) {
            chosen = VerticalPatternType::TruckWithRamp;
        } else {
            chosen = VerticalPatternType::MixedVertical;
        }
    } else if (difficultyFactor < 0.55f) {
        // Nivel intermediario: caminhoes com rampa, vans, reboques e saltos consecutivos
        if (roll < 0.16f) {
            chosen = VerticalPatternType::IsolatedTruck;
        } else if (roll < 0.42f) {
            chosen = VerticalPatternType::TruckWithRamp;
        } else if (roll < 0.68f) {
            chosen = VerticalPatternType::ConsecutiveVehicles;
        } else if (roll < 0.86f) {
            chosen = VerticalPatternType::MixedVertical;
        } else {
            chosen = VerticalPatternType::MultiHeightProgression;
        }
    } else {
        // Nivel avancado: todos os 6 padroes (A-F)
        if (roll < 0.12f) {
            chosen = VerticalPatternType::IsolatedTruck;
        } else if (roll < 0.28f) {
            chosen = VerticalPatternType::TruckWithRamp;
        } else if (roll < 0.48f) {
            chosen = VerticalPatternType::ConsecutiveVehicles;
        } else if (roll < 0.68f) {
            chosen = VerticalPatternType::AdjacentPlatforms;
        } else if (roll < 0.85f) {
            chosen = VerticalPatternType::MultiHeightProgression;
        } else {
            chosen = VerticalPatternType::MixedVertical;
        }
    }

    // Para Padrao D (plataformas adjacentes), requer que as 2 faixas restantes sejam vizinhas
    // (ou seja, safeLane deve ser -1 ou +1; se safeLane == 0, alterna para Padrao B ou F)
    if (chosen == VerticalPatternType::AdjacentPlatforms && std::abs(otherLanes[0] - otherLanes[1]) != 1) {
        chosen = VerticalPatternType::TruckWithRamp;
    }

    const int primaryLane = otherLanes[(rng_() % 2u) == 0u ? 0 : 1];
    const int secondaryLane = (primaryLane == otherLanes[0]) ? otherLanes[1] : otherLanes[0];

    // Velocidade minima de referencia usada para validar fisicamente todos os saltos (Secao 13)
    const float refSpeed = (gameMode_ == GameMode::Rescue)
        ? config::kRescueOwnerInitialSpeed
        : config::kPlayerInitialSpeed;

    const int savedLastSafeLane = lastSafeLane_;
    seg.rowSafeLanes[0] = safeLane;
    seg.rowSafeLanes[1] = safeLane;
    seg.verticalPattern = chosen;

    bool built = false;

    switch (chosen) {
        case VerticalPatternType::IsolatedTruck: {
            // Padrao A: Caminhao isolado sem rampa + rota terrestre garantida (folga >= 4.0m nas bordas)
            float endZ = 0.0f;
            if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, primaryLane, seg.zBack - 4.8f, &endZ)) {
                if (unitDist(rng_) < 0.55f) {
                    const ObstacleType convType = (unitDist(rng_) < 0.5f)
                        ? ObstacleType::LowJumpable
                        : ObstacleType::OverheadDuckable;
                    const ObstacleVisualStyle convStyle = (convType == ObstacleType::LowJumpable)
                        ? ObstacleVisualStyle::Cone
                        : ObstacleVisualStyle::OverheadBarrier;
                    const Obstacle obs = createCanonicalObstacle(
                        nextEntityId_, convType, convStyle, secondaryLane, seg.zBack - 9.0f, gameMode_
                    );
                    if (!overlapsAnySegmentObstacle(seg, obs.bounds, 0.15f)) {
                        ++nextEntityId_;
                        seg.obstacles.push_back(obs);
                    }
                }
                spawnElevatedBiscuits(seg, safeLane, seg.zBack - 4.0f, seg.zFront + 4.0f, 0.0f, 0.0f, 3);
                built = true;
            }
            break;
        }

        case VerticalPatternType::TruckWithRamp: {
            // Padrao B: Rampa continua (6.0m) -> Caminhao (8.2m), encerrando em zBack - 15.0m (3.0m de folga na saida)
            float rampEndZ = 0.0f;
            float truckEndZ = 0.0f;
            float truckTopY = 0.0f;
            if (addRampSurface(seg, primaryLane, seg.zBack - 0.8f, config::kRampTruckLength, 0.0f, config::kTruckHeight, &rampEndZ) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, primaryLane, rampEndZ, &truckEndZ, &truckTopY)) {
                spawnElevatedBiscuits(seg, primaryLane, seg.zBack - 2.0f, rampEndZ + 0.8f, 0.45f, truckTopY - 0.30f, 2);
                spawnElevatedBiscuits(seg, primaryLane, rampEndZ - 1.2f, truckEndZ + 1.2f, truckTopY, truckTopY, 3);
                built = true;
            }
            break;
        }

        case VerticalPatternType::ConsecutiveVehicles: {
            // Padrao C: Rampa -> Caminhao 1 -> Gap validado pela fisica -> Caminhao 2 no segmento seguinte
            const float maxSafeGap = SurfaceSystem::computeMaxReachableHorizontalGap(
                refSpeed, config::kJumpInitialVelocity, config::kGravity, 0.0f, config::kOwnerHalfLength
            );
            const float gap = clamp(config::kConsecutiveTruckGap, 2.0f, maxSafeGap * 0.72f);

            float rampEndZ = 0.0f;
            float truck1EndZ = 0.0f;
            float truck1TopY = 0.0f;
            if (addRampSurface(seg, primaryLane, seg.zBack - 1.5f, config::kRampTruckLength, 0.0f, config::kTruckHeight, &rampEndZ) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, primaryLane, rampEndZ, &truck1EndZ, &truck1TopY)) {
                spawnElevatedBiscuits(seg, primaryLane, seg.zBack - 2.6f, rampEndZ + 0.8f, 0.45f, truck1TopY - 0.30f, 2);
                spawnElevatedBiscuits(seg, primaryLane, rampEndZ - 1.2f, truck1EndZ + 1.2f, truck1TopY, truck1TopY, 2);

                pendingVertical_.active = true;
                pendingVertical_.pattern = VerticalPatternType::ConsecutiveVehicles;
                pendingVertical_.lane = primaryLane;
                pendingVertical_.safeLane = safeLane;
                pendingVertical_.prevEndZ = truck1EndZ;
                pendingVertical_.prevTopY = truck1TopY;
                pendingVertical_.desiredGap = gap;
                pendingVertical_.nextStyle = ObstacleVisualStyle::ParkedTruck;
                built = true;
            }
            break;
        }

        case VerticalPatternType::AdjacentPlatforms: {
            // Padrao D: Rampa -> Van 1 (faixa A) + Van 2 adjacente (faixa B), iniciando em zBack - 1.6m
            float rampEndZ = 0.0f;
            float van1EndZ = 0.0f;
            float van1TopY = 0.0f;
            float van2EndZ = 0.0f;
            float van2TopY = 0.0f;
            if (addRampSurface(seg, primaryLane, seg.zBack - 1.6f, config::kRampVanLength, 0.0f, config::kVanHeight, &rampEndZ) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, primaryLane, rampEndZ, &van1EndZ, &van1TopY) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, secondaryLane, van1EndZ + 2.4f, &van2EndZ, &van2TopY)) {
                spawnElevatedBiscuits(seg, primaryLane, rampEndZ - 1.0f, van1EndZ + 1.0f, van1TopY, van1TopY, 2);
                spawnElevatedBiscuits(seg, secondaryLane, van1EndZ + 1.4f, van2EndZ + 1.0f, van2TopY, van2TopY, 3);
                built = true;
            }
            break;
        }

        case VerticalPatternType::MultiHeightProgression: {
            // Padrao E: Reboque (0.78m) -> Van (1.52m) -> Caminhao (2.25m no segmento seguinte)
            const float delta1 = config::kVanHeight - config::kTrailerHeight;
            const float delta2 = config::kTruckHeight - config::kVanHeight;
            const float maxJump = SurfaceSystem::computeMaxJumpHeight(config::kJumpInitialVelocity, config::kGravity);
            if (delta1 < maxJump * 0.75f && delta2 < maxJump * 0.75f) {
                const float maxGap1 = SurfaceSystem::computeMaxReachableHorizontalGap(
                    refSpeed, config::kJumpInitialVelocity, config::kGravity, delta1, config::kOwnerHalfLength
                );
                const float maxGap2 = SurfaceSystem::computeMaxReachableHorizontalGap(
                    refSpeed, config::kJumpInitialVelocity, config::kGravity, delta2, config::kOwnerHalfLength
                );
                const float gap1 = clamp(config::kMultiHeightStepGap, 1.8f, maxGap1 * 0.68f);
                const float gap2 = clamp(config::kMultiHeightStepGap, 1.8f, maxGap2 * 0.68f);

                float trailerEndZ = 0.0f;
                float trailerTopY = 0.0f;
                float vanEndZ = 0.0f;
                float vanTopY = 0.0f;
                if (addVehicleWithSurface(seg, ObstacleVisualStyle::LoadingTrailer, primaryLane, seg.zBack - 2.0f, &trailerEndZ, &trailerTopY) &&
                    addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, primaryLane, trailerEndZ - gap1, &vanEndZ, &vanTopY)) {
                    spawnElevatedBiscuits(seg, primaryLane, seg.zBack - 3.0f, trailerEndZ + 1.0f, trailerTopY, trailerTopY, 2);
                    spawnElevatedBiscuits(seg, primaryLane, trailerEndZ - gap1 - 1.0f, vanEndZ + 1.0f, vanTopY, vanTopY, 2);

                    pendingVertical_.active = true;
                    pendingVertical_.pattern = VerticalPatternType::MultiHeightProgression;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.prevEndZ = vanEndZ;
                    pendingVertical_.prevTopY = vanTopY;
                    pendingVertical_.desiredGap = gap2;
                    pendingVertical_.nextStyle = ObstacleVisualStyle::ParkedTruck;
                    built = true;
                }
            }
            break;
        }

        case VerticalPatternType::MixedVertical:
        default: {
            // Padrao F: Rampa + Plataforma de Obra (1.35m) em uma faixa + obstaculo convencional na outra
            float rampEndZ = 0.0f;
            float deckEndZ = 0.0f;
            float deckTopY = 0.0f;
            if (addRampSurface(seg, primaryLane, seg.zBack - 1.6f, config::kRampConstructionLength, 0.0f, config::kConstructionHeight, &rampEndZ) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::ConstructionPlatform, primaryLane, rampEndZ, &deckEndZ, &deckTopY)) {
                spawnElevatedBiscuits(seg, primaryLane, rampEndZ - 1.0f, deckEndZ + 1.0f, deckTopY, deckTopY, 3);

                const float convRoll = unitDist(rng_);
                ObstacleType convType = ObstacleType::LowJumpable;
                ObstacleVisualStyle convStyle = ObstacleVisualStyle::LowFence;
                if (convRoll < 0.45f) {
                    convType = ObstacleType::LowJumpable;
                    convStyle = ObstacleVisualStyle::LowFence;
                } else {
                    convType = ObstacleType::OverheadDuckable;
                    convStyle = (convRoll < 0.75f)
                        ? ObstacleVisualStyle::OverheadBarrier
                        : ObstacleVisualStyle::GardenBench;
                }
                const Obstacle convObs = createCanonicalObstacle(
                    nextEntityId_, convType, convStyle, secondaryLane, seg.zBack - 8.5f, gameMode_
                );
                if (!overlapsAnySegmentObstacle(seg, convObs.bounds, 0.15f)) {
                    ++nextEntityId_;
                    seg.obstacles.push_back(convObs);
                }
                built = true;
            }
            break;
        }
    }

    if (!built) {
        // Rollback atomico: restaura estado limpo antes do fallback convencional
        seg.obstacles.clear();
        seg.biscuits.clear();
        seg.surfaces.clear();
        seg.verticalPattern = VerticalPatternType::Conventional;
        pendingVertical_ = PendingVerticalContinuation();
        lastSafeLane_ = savedLastSafeLane;
        return false;
    }

    lastSafeLane_ = safeLane;
    return true;
}

bool World::tryPopulateTrampolinePattern(Segment& seg, float difficultyFactor) {
    // Mantem obrigatoriamente uma faixa terrestre alternativa 100% livre (Secao 16)
    const int safeLane = pickNextSafeLane(lastSafeLane_);
    int otherLanes[2];
    int otherCount = 0;
    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        if (lane != safeLane) {
            otherLanes[otherCount++] = lane;
        }
    }
    if (otherCount < 2) {
        return false;
    }

    const float diff = clamp(difficultyFactor, 0.0f, 1.0f);
    const float vBase = (gameMode_ == GameMode::Rescue)
        ? lerp(config::kRescueOwnerInitialSpeed, config::kRescueOwnerMaxBaseSpeed, diff)
        : lerp(config::kPlayerInitialSpeed, config::kPlayerMaxBaseSpeed, diff);
    const float vMin = vBase * config::kCollisionSpeedMultiplier;
    const float vMax = (gameMode_ == GameMode::Rescue)
        ? (vBase * 1.05f)
        : (vBase * config::kMischiefSpeedMultiplier);
    const float entityHalfL = (gameMode_ == GameMode::Rescue)
        ? config::kOwnerHalfLength
        : config::kPlayerHalfLength;

    const SurfaceSystem::WallClearanceWindow clearance = SurfaceSystem::computeBoostedWallClearance(
        config::kTrampolinePadHeight,
        config::kTrampolineBoostVelocity,
        config::kGravity,
        config::kHighWallHeight,
        config::kHighWallThickness,
        entityHalfL,
        vMin,
        vMax,
        vBase
    );
    if (!clearance.valid) {
        return false;
    }

    // Selecao progressiva dos padroes 3.4 A-F equilibrando trampolins com e sem muro alto
    std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
    const float roll = unitDist(rng_);
    VerticalPatternType chosen = VerticalPatternType::TrampolineToTruck;
    if (diff < 0.25f) {
        if (roll < 0.36f) {
            chosen = VerticalPatternType::TrampolineToTruck;
        } else if (roll < 0.62f) {
            chosen = VerticalPatternType::TrampolineIntro;
        } else if (roll < 0.84f) {
            chosen = VerticalPatternType::TrampolineRewardArc;
        } else {
            chosen = VerticalPatternType::TrampolineRouteChoice;
        }
    } else if (diff < 0.55f) {
        if (roll < 0.36f) {
            chosen = VerticalPatternType::TrampolineToTruck;
        } else if (roll < 0.48f) {
            chosen = VerticalPatternType::TrampolineElevated;
        } else if (roll < 0.60f) {
            chosen = VerticalPatternType::TrampolineIntro;
        } else if (roll < 0.76f) {
            chosen = VerticalPatternType::TrampolineRewardArc;
        } else if (roll < 0.90f) {
            chosen = VerticalPatternType::TrampolineWallToPlatform;
        } else {
            chosen = VerticalPatternType::TrampolineRouteChoice;
        }
    } else {
        if (roll < 0.28f) {
            chosen = VerticalPatternType::TrampolineToTruck;
        } else if (roll < 0.46f) {
            chosen = VerticalPatternType::TrampolineElevated;
        } else if (roll < 0.56f) {
            chosen = VerticalPatternType::TrampolineIntro;
        } else if (roll < 0.72f) {
            chosen = VerticalPatternType::TrampolineRewardArc;
        } else if (roll < 0.88f) {
            chosen = VerticalPatternType::TrampolineWallToPlatform;
        } else {
            chosen = VerticalPatternType::TrampolineRouteChoice;
        }
    }

    const bool patternHasHighWall =
        (chosen == VerticalPatternType::TrampolineIntro ||
         chosen == VerticalPatternType::TrampolineRewardArc ||
         chosen == VerticalPatternType::TrampolineWallToPlatform ||
         chosen == VerticalPatternType::TrampolineRouteChoice);
    // Respeita cooldown minimo entre muros altos para evitar saturacao visual e repeticao
    if (patternHasHighWall && segmentsUntilNextHighWall_ > 0) {
        return false;
    }

    // Padrao A (Introducao) prefere a faixa central (0) quando ela nao for a safeLane
    int primaryLane = otherLanes[(rng_() % 2u) == 0u ? 0 : 1];
    if (chosen == VerticalPatternType::TrampolineIntro && safeLane != 0) {
        primaryLane = 0;
    }
    const int secondaryLane = (primaryLane == otherLanes[0]) ? otherLanes[1] : otherLanes[0];

    const int savedLastSafeLane = lastSafeLane_;
    seg.rowSafeLanes[0] = safeLane;
    seg.rowSafeLanes[1] = safeLane;
    seg.verticalPattern = chosen;

    bool built = false;

    switch (chosen) {
        case VerticalPatternType::TrampolineIntro: {
            // Padrao A: Trampolim + Muro alto validado + faixas laterais livres + biscoitos de entrada
            const float trampZ = seg.zBack - 2.6f;
            const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
            const float wallZ = launchZ - clearance.optimalWallDist;
            std::uint64_t trampId = 0;
            std::uint64_t wallId = 0;
            if (seg.containsZ(wallZ) &&
                addTrampolineInSegment(seg, primaryLane, trampZ, 0.0f, config::kTrampolineBoostVelocity, &trampId) &&
                addHighWallInSegment(seg, primaryLane, wallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == trampId) {
                        seg.trampolines[t].associatedWallId = wallId;
                        seg.trampolines[t].associatedWallZ = wallZ;
                        break;
                    }
                }
                // Biscoito de entrada indicando alinhamento com o trampolim + biscoito no topo do arco
                spawnElevatedBiscuits(seg, primaryLane, seg.zBack - 0.8f, trampZ + 1.2f, 0.0f, 0.0f, 1);
                spawnBallisticBiscuitArc(
                    seg, primaryLane, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.35f, 0.65f, 2
                );

                const float landingEndZ = launchZ - vMax * clearance.flightTimeToGround - config::kTrampolineLandingBuffer;
                if (landingEndZ < seg.zFront + 0.5f) {
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.landingRunwayOnly = true;
                    pendingVertical_.clearUntilZ = landingEndZ;
                }
                built = true;
            }
            break;
        }

        case VerticalPatternType::TrampolineRewardArc: {
            // Padrao B: Trampolim + Muro alto + arco completo de biscoitos + aterrissagem segura
            const float trampZ = seg.zBack - 2.4f;
            const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
            const float wallZ = launchZ - clearance.optimalWallDist;
            std::uint64_t trampId = 0;
            std::uint64_t wallId = 0;
            if (seg.containsZ(wallZ) &&
                addTrampolineInSegment(seg, primaryLane, trampZ, 0.0f, config::kTrampolineBoostVelocity, &trampId) &&
                addHighWallInSegment(seg, primaryLane, wallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == trampId) {
                        seg.trampolines[t].associatedWallId = wallId;
                        seg.trampolines[t].associatedWallZ = wallZ;
                        break;
                    }
                }
                spawnBallisticBiscuitArc(
                    seg, primaryLane, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.22f, 0.82f, 4
                );

                const float landingEndZ = launchZ - vMax * clearance.flightTimeToGround - config::kTrampolineLandingBuffer;
                if (landingEndZ < seg.zFront + 0.5f) {
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.landingRunwayOnly = true;
                    pendingVertical_.clearUntilZ = landingEndZ;
                }
                built = true;
            }
            break;
        }

        case VerticalPatternType::TrampolineToTruck: {
            // Padrao C: Trampolim no chao -> Caminhao (2.25m) na distancia exata de aterrissagem balistica
            const float trampZ = seg.zBack - 2.5f;
            const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
            const float truckZBack = launchZ - vBase * 0.60f;
            if (addTrampolineInSegment(seg, primaryLane, trampZ, 0.0f, config::kTrampolineBoostVelocity)) {
                spawnBallisticBiscuitArc(
                    seg, primaryLane, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.20f, 0.58f, 2
                );
                if (truckZBack - config::kTruckLength >= seg.zFront + 2.8f) {
                    float truckEndZ = 0.0f;
                    float truckTopY = 0.0f;
                    if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedTruck, primaryLane, truckZBack, &truckEndZ, &truckTopY)) {
                        spawnElevatedBiscuits(seg, primaryLane, truckZBack - 1.4f, truckEndZ + 1.2f, truckTopY, truckTopY, 3);
                        built = true;
                    }
                } else {
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.placeVehicleInNext = true;
                    pendingVertical_.nextVehicleZBack = truckZBack;
                    pendingVertical_.nextStyle = ObstacleVisualStyle::ParkedTruck;
                    built = true;
                }
            }
            break;
        }

        case VerticalPatternType::TrampolineWallToPlatform: {
            // Padrao D: Trampolim -> Muro alto -> Plataforma transitavel (Van 1.52m) apos o muro
            const float trampZ = seg.zBack - 2.5f;
            const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
            const float wallZ = launchZ - clearance.optimalWallDist;
            float platZBack = launchZ - vBase * 0.68f;
            const float minAfterWall = wallZ - (config::kHighWallThickness * 0.5f + 1.35f);
            if (platZBack > minAfterWall) {
                platZBack = minAfterWall;
            }

            std::uint64_t trampId = 0;
            std::uint64_t wallId = 0;
            if (seg.containsZ(wallZ) &&
                addTrampolineInSegment(seg, primaryLane, trampZ, 0.0f, config::kTrampolineBoostVelocity, &trampId) &&
                addHighWallInSegment(seg, primaryLane, wallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == trampId) {
                        seg.trampolines[t].associatedWallId = wallId;
                        seg.trampolines[t].associatedWallZ = wallZ;
                        break;
                    }
                }
                spawnBallisticBiscuitArc(
                    seg, primaryLane, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.24f, 0.66f, 3
                );

                if (platZBack - config::kVanLength >= seg.zFront + 2.8f) {
                    float vanEndZ = 0.0f;
                    float vanTopY = 0.0f;
                    if (addVehicleWithSurface(seg, ObstacleVisualStyle::ParkedVan, primaryLane, platZBack, &vanEndZ, &vanTopY)) {
                        spawnElevatedBiscuits(seg, primaryLane, platZBack - 1.0f, vanEndZ + 1.0f, vanTopY, vanTopY, 2);
                        built = true;
                    }
                } else {
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.placeVehicleInNext = true;
                    pendingVertical_.nextVehicleZBack = platZBack;
                    pendingVertical_.nextStyle = ObstacleVisualStyle::ParkedVan;
                    built = true;
                }
            }
            break;
        }

        case VerticalPatternType::TrampolineRouteChoice: {
            // Padrao E: Faixa com trampolim+muro, faixa com obstaculo convencional, faixa terrestre livre
            const float trampZ = seg.zBack - 2.4f;
            const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
            const float wallZ = launchZ - clearance.optimalWallDist;
            std::uint64_t trampId = 0;
            std::uint64_t wallId = 0;
            if (seg.containsZ(wallZ) &&
                addTrampolineInSegment(seg, primaryLane, trampZ, 0.0f, config::kTrampolineBoostVelocity, &trampId) &&
                addHighWallInSegment(seg, primaryLane, wallZ, ObstacleVisualStyle::BrickWall, &wallId)) {
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == trampId) {
                        seg.trampolines[t].associatedWallId = wallId;
                        seg.trampolines[t].associatedWallZ = wallZ;
                        break;
                    }
                }
                spawnBallisticBiscuitArc(
                    seg, primaryLane, launchZ, config::kTrampolinePadHeight,
                    config::kTrampolineBoostVelocity, vBase, 0.24f, 0.78f, 3
                );

                // Obstaculo convencional na segunda faixa
                const float convRoll = unitDist(rng_);
                ObstacleType convType = ObstacleType::LowJumpable;
                ObstacleVisualStyle convStyle = ObstacleVisualStyle::LowFence;
                if (convRoll < 0.45f) {
                    convType = ObstacleType::LowJumpable;
                    convStyle = ObstacleVisualStyle::LowFence;
                } else {
                    convType = ObstacleType::OverheadDuckable;
                    convStyle = (convRoll < 0.75f)
                        ? ObstacleVisualStyle::OverheadBarrier
                        : ObstacleVisualStyle::GardenBench;
                }
                const Obstacle convObs = createCanonicalObstacle(
                    nextEntityId_, convType, convStyle, secondaryLane, seg.zBack - 8.5f, gameMode_
                );
                if (!overlapsAnySegmentObstacle(seg, convObs.bounds, 0.15f)) {
                    ++nextEntityId_;
                    seg.obstacles.push_back(convObs);
                }

                const float landingEndZ = launchZ - vMax * clearance.flightTimeToGround - config::kTrampolineLandingBuffer;
                if (landingEndZ < seg.zFront + 0.5f) {
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.landingRunwayOnly = true;
                    pendingVertical_.clearUntilZ = landingEndZ;
                }
                built = true;
            }
            break;
        }

        case VerticalPatternType::TrampolineElevated:
        default: {
            // Padrao F: Rampa -> Reboque (0.78m) -> Trampolim sobre o reboque -> Caminhao (2.25m) no segmento seguinte
            float rampEndZ = 0.0f;
            float trailerEndZ = 0.0f;
            float trailerTopY = 0.0f;
            if (addRampSurface(seg, primaryLane, seg.zBack - 1.6f, config::kRampTrailerLength, 0.0f, config::kTrailerHeight, &rampEndZ) &&
                addVehicleWithSurface(seg, ObstacleVisualStyle::LoadingTrailer, primaryLane, rampEndZ, &trailerEndZ, &trailerTopY)) {
                const float elevTrampZ = trailerEndZ + 1.25f;
                const float elevLaunchZ = elevTrampZ + config::kTrampolineLength * 0.48f;
                const float truckZBack = elevLaunchZ - vBase * 0.68f;
                if (addTrampolineInSegment(seg, primaryLane, elevTrampZ, trailerTopY, config::kTrampolineBoostVelocity)) {
                    spawnElevatedBiscuits(seg, primaryLane, rampEndZ - 0.8f, elevTrampZ + 1.4f, trailerTopY, trailerTopY, 1);
                    spawnBallisticBiscuitArc(
                        seg, primaryLane, elevLaunchZ, trailerTopY + config::kTrampolinePadHeight,
                        config::kTrampolineBoostVelocity, vBase, 0.20f, 0.55f, 2
                    );
                    pendingVertical_.active = true;
                    pendingVertical_.pattern = chosen;
                    pendingVertical_.lane = primaryLane;
                    pendingVertical_.safeLane = safeLane;
                    pendingVertical_.placeVehicleInNext = true;
                    pendingVertical_.nextVehicleZBack = truckZBack;
                    pendingVertical_.nextStyle = ObstacleVisualStyle::ParkedTruck;
                    built = true;
                }
            }
            break;
        }
    }

    if (!built) {
        seg.obstacles.clear();
        seg.biscuits.clear();
        seg.surfaces.clear();
        seg.trampolines.clear();
        seg.verticalPattern = VerticalPatternType::Conventional;
        pendingVertical_ = PendingVerticalContinuation();
        lastSafeLane_ = savedLastSafeLane;
        return false;
    }

    if (patternHasHighWall) {
        segmentsUntilNextHighWall_ = config::kMinSegmentsBetweenHighWalls + 1;
    }
    lastSafeLane_ = safeLane;
    return true;
}

void World::populatePendingVerticalContinuation(Segment& seg, float /*difficultyFactor*/) {
    const PendingVerticalContinuation cont = pendingVertical_;
    pendingVertical_ = PendingVerticalContinuation();

    seg.verticalPattern = cont.pattern;
    seg.rowSafeLanes[0] = cont.safeLane;
    seg.rowSafeLanes[1] = cont.safeLane;
    lastSafeLane_ = cont.safeLane;

    // Caso 1 (Fase 3.4): Reserva zona de aterrissagem 100% livre apos salto impulsionado longo
    if (cont.landingRunwayOnly) {
        if (gameMode_ == GameMode::Escape) {
            spawnElevatedBiscuits(seg, cont.lane, seg.zBack - 3.0f, seg.zFront + 5.0f, 0.0f, 0.0f, 2);
        }
        return;
    }

    // Caso 2 (Fase 3.4): Posiciona caminhao ou plataforma de destino alcancada pelo trampolim
    if (cont.placeVehicleInNext) {
        float targetZBack = cont.nextVehicleZBack;
        if (targetZBack > seg.zBack - 0.4f) {
            targetZBack = seg.zBack - 0.4f;
        }
        if (targetZBack < seg.zFront + config::kTruckLength + 0.5f) {
            targetZBack = seg.zBack - 2.0f;
        }
        float nextEndZ = 0.0f;
        float nextTopY = 0.0f;
        if (addVehicleWithSurface(seg, cont.nextStyle, cont.lane, targetZBack, &nextEndZ, &nextTopY)) {
            spawnElevatedBiscuits(seg, cont.lane, targetZBack - 1.2f, nextEndZ + 1.2f, nextTopY, nextTopY, 3);
        }
        if (gameMode_ == GameMode::Escape) {
            spawnElevatedBiscuits(seg, cont.safeLane, seg.zBack - 4.0f, seg.zFront + 5.0f, 0.0f, 0.0f, 2);
        }
        return;
    }

    // Caso 3 (Fase 3.3): Continuidade de plataformas consecutivas (Padroes C e E)
    float targetZBack = cont.prevEndZ - cont.desiredGap;
    if (targetZBack > seg.zBack - 0.35f) {
        targetZBack = seg.zBack - 0.35f;
    }
    if (targetZBack < seg.zBack - 4.0f) {
        targetZBack = seg.zBack - 1.2f;
    }

    float nextEndZ = 0.0f;
    float nextTopY = 0.0f;
    if (addVehicleWithSurface(seg, cont.nextStyle, cont.lane, targetZBack, &nextEndZ, &nextTopY)) {
        // Biscoito no arco de salto sobre o vao entre plataformas (se houver espaco dentro do seg)
        const float gapMidZ = 0.5f * (cont.prevEndZ + targetZBack);
        if (seg.containsZ(gapMidZ) && static_cast<int>(seg.biscuits.size()) < config::kMaxBiscuitsPerSegment) {
            const float arcY = ((cont.prevTopY > nextTopY ? cont.prevTopY : nextTopY) + 1.05f);
            const Biscuit arcBiscuit = createCanonicalBiscuit(nextEntityId_, cont.lane, arcY, gapMidZ);
            if (!overlapsAnySegmentObstacle(seg, arcBiscuit.bounds, 0.08f)) {
                ++nextEntityId_;
                seg.biscuits.push_back(arcBiscuit);
            }
        }
        spawnElevatedBiscuits(seg, cont.lane, targetZBack - 1.2f, nextEndZ + 1.2f, nextTopY, nextTopY, 3);
    }

    // Recompensa opcional no solo para manter a escolha entre rota terrestre e elevada equilibrada
    if (gameMode_ == GameMode::Escape) {
        spawnElevatedBiscuits(seg, cont.safeLane, seg.zBack - 4.0f, seg.zFront + 5.0f, 0.0f, 0.0f, 2);
    }
}

int World::pickNextSafeLane(int previousSafeLane) {
    int candidates[3];
    int count = 0;
    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        if (std::abs(lane - previousSafeLane) <= 1) {
            candidates[count++] = lane;
        }
    }
    if (count <= 0) {
        return 0;
    }
    std::uniform_int_distribution<int> dist(0, count - 1);
    return candidates[dist(rng_)];
}

void World::spawnRowObstacles(Segment& seg, int safeLane, float rowZ, float difficultyFactor) {
    int otherLanes[2];
    int otherCount = 0;
    for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
        if (lane != safeLane) {
            otherLanes[otherCount++] = lane;
        }
    }

    // Probabilidade de preencher 2 faixas cresce suavemente com a dificuldade.
    // No Modo Resgate, a pista inicia mais exigente e com mais portoes exclusivos (NARROW_PASSAGE)
    // sem alterar a geracao deterministica validada do Modo Fuga.
    const float diff = clamp(difficultyFactor, 0.0f, 1.0f);
    const float twoObstacleChance = (gameMode_ == GameMode::Rescue)
        ? lerp(0.58f, 0.92f, diff)
        : lerp(0.35f, 0.85f, diff);
    std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
    const bool spawnTwo = unitDist(rng_) < twoObstacleChance;

    int lanesToFill[2];
    int fillCount = 0;
    if (spawnTwo) {
        lanesToFill[0] = otherLanes[0];
        lanesToFill[1] = otherLanes[1];
        fillCount = 2;
    } else {
        const int chosen = (unitDist(rng_) < 0.5f) ? 0 : 1;
        lanesToFill[0] = otherLanes[chosen];
        fillCount = 1;
    }

    for (int i = 0; i < fillCount; ++i) {
        if (static_cast<int>(seg.obstacles.size()) >= config::kMaxObstaclesPerSegment) {
            break;
        }

        const int lane = lanesToFill[i];
        const float roll = unitDist(rng_);

        ObstacleType type = ObstacleType::LowJumpable;
        ObstacleVisualStyle style = ObstacleVisualStyle::Cone;

        // Distribuicao variada entre os tipos de obstaculos conforme dificuldade
        const float highThreshold = (gameMode_ == GameMode::Rescue)
            ? lerp(0.30f, 0.42f, diff)
            : lerp(0.28f, 0.44f, difficultyFactor);
        const float lowThreshold = highThreshold + ((gameMode_ == GameMode::Rescue)
            ? lerp(0.28f, 0.20f, diff)
            : lerp(0.36f, 0.24f, difficultyFactor));

        if (roll < highThreshold) {
            type = ObstacleType::HighBlocking;
            const int v = static_cast<int>(rng_() % 3u);
            if (v == 0) {
                style = ObstacleVisualStyle::ParkedCar;
            } else if (v == 1) {
                style = ObstacleVisualStyle::LargeTrashBin;
            } else {
                style = ObstacleVisualStyle::HighBarrier;
            }
        } else if (roll < lowThreshold) {
            type = ObstacleType::LowJumpable;
            const bool movingDay = (activeWorldEvent_ == WorldEventType::MovingDay);
            const int v = static_cast<int>(rng_() % (movingDay ? 6u : 5u));
            if (v == 0) {
                style = ObstacleVisualStyle::Cone;
            } else if (v == 1) {
                style = ObstacleVisualStyle::SmallCrate;
            } else if (v == 2) {
                style = ObstacleVisualStyle::LowFence;
            } else if (v == 3 || v == 5) {
                style = ObstacleVisualStyle::CardboardBox;
            } else {
                style = ObstacleVisualStyle::InteractiveTrashBin;
            }
        } else {
            type = ObstacleType::OverheadDuckable;
            style = ((rng_() % 2u) == 0u)
                ? ObstacleVisualStyle::OverheadBarrier
                : ObstacleVisualStyle::GardenBench;
        }

        Obstacle candidate = createCanonicalObstacle(nextEntityId_, type, style, lane, rowZ, gameMode_);
        if (candidate.destructible && (rng_() % 2u) == 0u) {
            candidate.hasHiddenBiscuit = true;
        }
        if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.15f)) {
            ++nextEntityId_;
            seg.obstacles.push_back(candidate);
        }
    }
}

void World::spawnSegmentBiscuits(
    Segment& seg,
    int safeLaneRow0,
    int safeLaneRow1,
    float row0Z,
    float row1Z
) {
    // No Modo Resgate, petiscos sao recursos taticos mais escassos (1 a 2 por segmento,
    // frequentemente exigindo salto/deslizamento ou desvio atento), preservando o Modo Fuga intacto.
    if (gameMode_ == GameMode::Rescue) {
        std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
        bool spawnedRiskTreat = false;

        if (unitDist(rng_) < 0.55f) {
            for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
                const Obstacle& obs = seg.obstacles[i];
                if (std::fabs(obs.position.z - row0Z) > 0.5f) {
                    continue;
                }
                if (obs.type == ObstacleType::LowJumpable) {
                    const Biscuit candidate = createCanonicalBiscuit(nextEntityId_, obs.lane, 1.42f, row0Z);
                    if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.12f)) {
                        ++nextEntityId_;
                        seg.biscuits.push_back(candidate);
                        spawnedRiskTreat = true;
                    }
                    break;
                } else if (obs.type == ObstacleType::OverheadDuckable) {
                    const Biscuit candidate = createCanonicalBiscuit(nextEntityId_, obs.lane, 0.42f, row0Z);
                    if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.06f)) {
                        ++nextEntityId_;
                        seg.biscuits.push_back(candidate);
                        spawnedRiskTreat = true;
                    }
                    break;
                }
            }
        }

        if (!spawnedRiskTreat && unitDist(rng_) < 0.72f &&
            static_cast<int>(seg.biscuits.size()) < config::kMaxBiscuitsPerSegment) {
            const Biscuit safeTreat = createCanonicalBiscuit(nextEntityId_, safeLaneRow1, 0.38f, row1Z);
            if (!overlapsAnySegmentObstacle(seg, safeTreat.bounds, 0.15f)) {
                ++nextEntityId_;
                seg.biscuits.push_back(safeTreat);
            }
        }
        return;
    }

    // 1. Verifica se ha obstaculo saltavel ou suspenso na fileira 0 para incentivar salto/agachamento
    bool spawnedSpecialTrail = false;
    std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);

    if (unitDist(rng_) < 0.45f) {
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            const Obstacle& obs = seg.obstacles[i];
            if (std::fabs(obs.position.z - row0Z) > 0.5f) {
                continue;
            }
            if (obs.type == ObstacleType::LowJumpable) {
                // Arco de 3 biscoitos incentivando o salto sobre obstaculo baixo
                const float offsetsZ[3] = {1.8f, 0.0f, -1.8f};
                const float heightsY[3] = {0.85f, 1.42f, 0.85f};
                for (int k = 0; k < 3; ++k) {
                    const Biscuit candidate = createCanonicalBiscuit(
                        nextEntityId_, obs.lane, heightsY[k], row0Z + offsetsZ[k]
                    );
                    if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.12f)) {
                        ++nextEntityId_;
                        seg.biscuits.push_back(candidate);
                        spawnedSpecialTrail = true;
                    }
                }
                break;
            } else if (obs.type == ObstacleType::OverheadDuckable ||
                       (obs.type == ObstacleType::NarrowPassage && gameMode_ == GameMode::Escape)) {
                // Trilha baixa sob abertura inferior incentivando agachar/deslizar
                // (No Modo Resgate nao coloca petiscos sob NARROW_PASSAGE, pois a tutora nao passa la)
                const float offsetsZ[3] = {1.6f, 0.0f, -1.6f};
                const float lowBiscuitY = (gameMode_ == GameMode::Rescue) ? 0.42f : 0.22f;
                for (int k = 0; k < 3; ++k) {
                    const Biscuit candidate = createCanonicalBiscuit(
                        nextEntityId_, obs.lane, lowBiscuitY, row0Z + offsetsZ[k]
                    );
                    if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.06f)) {
                        ++nextEntityId_;
                        seg.biscuits.push_back(candidate);
                        spawnedSpecialTrail = true;
                    }
                }
                break;
            }
        }
    }

    // 2. Sequencia de biscoitos na faixa segura guiando a mudanca lateral
    if (!spawnedSpecialTrail) {
        const int trailCount = 3 + static_cast<int>(rng_() % 2u); // 3 ou 4 biscoitos
        const float startZ = row0Z + 2.2f;
        for (int k = 0; k < trailCount; ++k) {
            if (static_cast<int>(seg.biscuits.size()) >= config::kMaxBiscuitsPerSegment) {
                break;
            }
            const float bz = startZ - static_cast<float>(k) * 2.2f;
            const int lane = (bz > 0.5f * (row0Z + row1Z)) ? safeLaneRow0 : safeLaneRow1;
            const Biscuit candidate = createCanonicalBiscuit(nextEntityId_, lane, 0.36f, bz);
            if (!overlapsAnySegmentObstacle(seg, candidate.bounds, 0.15f)) {
                ++nextEntityId_;
                seg.biscuits.push_back(candidate);
            }
        }
    }

    // 3. Biscoito isolado adicional na faixa segura da fileira 1 (variedade)
    if (unitDist(rng_) < 0.60f && static_cast<int>(seg.biscuits.size()) < config::kMaxBiscuitsPerSegment) {
        const Biscuit single = createCanonicalBiscuit(nextEntityId_, safeLaneRow1, 0.36f, row1Z);
        if (!overlapsAnySegmentObstacle(seg, single.bounds, 0.15f)) {
            ++nextEntityId_;
            seg.biscuits.push_back(single);
        }
    }
}

bool World::overlapsAnySegmentObstacle(const Segment& seg, const AABB& candidate, float padding) const {
    const AABB padded = expandAABB(candidate, padding);
    for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
        if (intersects(padded, seg.obstacles[i].bounds)) {
            return true;
        }
    }
    return false;
}

bool World::overlapsAnySegmentSurface(
    const Segment& seg,
    float minX,
    float maxX,
    float zFront,
    float zBack,
    float padding
) const {
    for (std::size_t i = 0; i < seg.surfaces.size(); ++i) {
        const WalkableSurface& s = seg.surfaces[i];
        if (!s.active) {
            continue;
        }
        const bool xOverlap = (minX - padding <= s.maxX) && (maxX + padding >= s.minX);
        const bool zOverlap = (zFront - padding <= s.zBack) && (zBack + padding >= s.zFront);
        if (xOverlap && zOverlap) {
            return true;
        }
    }
    return false;
}

void World::populateDecor(Segment& seg) const {
    const int id = seg.id;

    // Casa do lado esquerdo (jitter moderado para preservar recuo entre vizinhos do pack OBJ)
    seg.leftHouse.localZ = -segmentLength_ * (0.42f + 0.16f * hashUnitFloat(id, 11u));
    seg.leftHouse.width = 4.6f + 1.8f * hashUnitFloat(id, 23u);
    seg.leftHouse.height = 3.2f + 1.6f * hashUnitFloat(id, 37u);
    seg.leftHouse.depth = 5.6f + 2.2f * hashUnitFloat(id, 53u);
    seg.leftHouse.roofHeight = 1.6f + 0.9f * hashUnitFloat(id, 71u);
    seg.leftHouse.wallColorIndex = static_cast<int>(hashSegmentSeed(id, 89u) % 5u);
    seg.leftHouse.roofColorIndex = static_cast<int>(hashSegmentSeed(id, 101u) % 4u);
    seg.leftHouse.modelVariant = static_cast<int>(hashSegmentSeed(id, 241u) % 20u);
    seg.leftHouse.hasChimney = (hashSegmentSeed(id, 113u) % 2u) == 0u;
    seg.leftHouse.yardSetback = 2.15f + 1.20f * hashUnitFloat(id, 601u);
    seg.leftHouse.hasDriveway = (hashSegmentSeed(id, 607u) % 3u) != 0u;
    seg.leftHouse.drivewayLocalZ = clamp(seg.leftHouse.localZ + 2.95f, -segmentLength_ + 2.4f, -2.4f);
    seg.leftHouse.walkwayLocalZ = clamp(seg.leftHouse.localZ - 0.35f, -segmentLength_ + 2.2f, -2.2f);
    seg.leftHouse.fenceStyle = static_cast<int>(hashSegmentSeed(id, 613u) % 3u);

    // Casa do lado direito (variante sempre distinta da casa esquerda no mesmo segmento)
    seg.rightHouse.localZ = -segmentLength_ * (0.42f + 0.16f * hashUnitFloat(id, 127u));
    seg.rightHouse.width = 4.6f + 1.8f * hashUnitFloat(id, 139u);
    seg.rightHouse.height = 3.2f + 1.6f * hashUnitFloat(id, 151u);
    seg.rightHouse.depth = 5.6f + 2.2f * hashUnitFloat(id, 167u);
    seg.rightHouse.roofHeight = 1.6f + 0.9f * hashUnitFloat(id, 181u);
    seg.rightHouse.wallColorIndex = static_cast<int>(hashSegmentSeed(id, 193u) % 5u);
    seg.rightHouse.roofColorIndex = static_cast<int>(hashSegmentSeed(id, 211u) % 4u);
    int rightVariant = static_cast<int>(hashSegmentSeed(id, 263u) % 20u);
    if (rightVariant == seg.leftHouse.modelVariant) {
        rightVariant = (rightVariant + 7) % 20;
    }
    seg.rightHouse.modelVariant = rightVariant;
    seg.rightHouse.hasChimney = (hashSegmentSeed(id, 227u) % 2u) == 0u;
    seg.rightHouse.yardSetback = 2.15f + 1.20f * hashUnitFloat(id, 619u);
    seg.rightHouse.hasDriveway = (hashSegmentSeed(id, 631u) % 3u) != 0u;
    seg.rightHouse.drivewayLocalZ = clamp(seg.rightHouse.localZ - 2.95f, -segmentLength_ + 2.4f, -2.4f);
    seg.rightHouse.walkwayLocalZ = clamp(seg.rightHouse.localZ + 0.35f, -segmentLength_ + 2.2f, -2.2f);
    seg.rightHouse.fenceStyle = static_cast<int>(hashSegmentSeed(id, 641u) % 3u);

    // Arbustos e canteiros decorativos nos jardins frontais (fora das faixas e sem atravessar casas/caminhos)
    for (int b = 0; b < 3; ++b) {
        const unsigned int bs = static_cast<unsigned int>(700 + b * 23);
        float lz = -segmentLength_ * (0.12f + 0.36f * static_cast<float>(b) + 0.06f * hashUnitFloat(id, bs + 1u));
        if (std::fabs(lz - seg.leftHouse.walkwayLocalZ) < 1.35f) {
            lz = clamp(lz - 1.55f, -segmentLength_ + 1.2f, -1.2f);
        }
        seg.leftBushes[static_cast<std::size_t>(b)].localZ = lz;
        seg.leftBushes[static_cast<std::size_t>(b)].offsetFromSidewalk = 0.85f + 0.85f * hashUnitFloat(id, bs + 3u);
        seg.leftBushes[static_cast<std::size_t>(b)].radius = 0.42f + 0.26f * hashUnitFloat(id, bs + 5u);
        seg.leftBushes[static_cast<std::size_t>(b)].colorIndex = static_cast<int>(hashSegmentSeed(id, bs + 7u) % 3u);
        seg.leftBushes[static_cast<std::size_t>(b)].hasFlowers = (hashSegmentSeed(id, bs + 11u) % 3u) == 0u;

        float rz = -segmentLength_ * (0.14f + 0.35f * static_cast<float>(b) + 0.06f * hashUnitFloat(id, bs + 13u));
        if (std::fabs(rz - seg.rightHouse.walkwayLocalZ) < 1.35f) {
            rz = clamp(rz + 1.55f, -segmentLength_ + 1.2f, -1.2f);
        }
        seg.rightBushes[static_cast<std::size_t>(b)].localZ = rz;
        seg.rightBushes[static_cast<std::size_t>(b)].offsetFromSidewalk = 0.85f + 0.85f * hashUnitFloat(id, bs + 15u);
        seg.rightBushes[static_cast<std::size_t>(b)].radius = 0.42f + 0.26f * hashUnitFloat(id, bs + 17u);
        seg.rightBushes[static_cast<std::size_t>(b)].colorIndex = static_cast<int>(hashSegmentSeed(id, bs + 19u) % 3u);
        seg.rightBushes[static_cast<std::size_t>(b)].hasFlowers = (hashSegmentSeed(id, bs + 21u) % 3u) == 0u;
    }

    // Arvores estilizadas em ambos os lados
    for (int t = 0; t < 2; ++t) {
        const unsigned int baseSalt = static_cast<unsigned int>(300 + t * 50);
        seg.leftTrees[static_cast<std::size_t>(t)].localZ =
            -segmentLength_ * (0.15f + 0.68f * static_cast<float>(t) + 0.08f * hashUnitFloat(id, baseSalt + 1u));
        seg.leftTrees[static_cast<std::size_t>(t)].offsetFromRoadEdge =
            3.1f + 0.9f * hashUnitFloat(id, baseSalt + 7u);
        seg.leftTrees[static_cast<std::size_t>(t)].trunkHeight =
            1.4f + 0.7f * hashUnitFloat(id, baseSalt + 13u);
        seg.leftTrees[static_cast<std::size_t>(t)].crownRadius =
            1.05f + 0.45f * hashUnitFloat(id, baseSalt + 19u);
        seg.leftTrees[static_cast<std::size_t>(t)].foliageColorIndex =
            static_cast<int>(hashSegmentSeed(id, baseSalt + 29u) % 3u);
        seg.leftTrees[static_cast<std::size_t>(t)].modelVariant =
            static_cast<int>(hashSegmentSeed(id, baseSalt + 53u) % 40u);
        seg.leftTrees[static_cast<std::size_t>(t)].yawDeg =
            360.0f * hashUnitFloat(id, baseSalt + 59u);

        seg.rightTrees[static_cast<std::size_t>(t)].localZ =
            -segmentLength_ * (0.18f + 0.65f * static_cast<float>(t) + 0.08f * hashUnitFloat(id, baseSalt + 31u));
        seg.rightTrees[static_cast<std::size_t>(t)].offsetFromRoadEdge =
            3.1f + 0.9f * hashUnitFloat(id, baseSalt + 37u);
        seg.rightTrees[static_cast<std::size_t>(t)].trunkHeight =
            1.4f + 0.7f * hashUnitFloat(id, baseSalt + 41u);
        seg.rightTrees[static_cast<std::size_t>(t)].crownRadius =
            1.05f + 0.45f * hashUnitFloat(id, baseSalt + 43u);
        seg.rightTrees[static_cast<std::size_t>(t)].foliageColorIndex =
            static_cast<int>(hashSegmentSeed(id, baseSalt + 47u) % 3u);
        seg.rightTrees[static_cast<std::size_t>(t)].modelVariant =
            static_cast<int>(hashSegmentSeed(id, baseSalt + 61u) % 40u);
        seg.rightTrees[static_cast<std::size_t>(t)].yawDeg =
            360.0f * hashUnitFloat(id, baseSalt + 67u);
    }

    seg.hasFenceLeft = (hashSegmentSeed(id, 503u) % 4u) != 0u;
    seg.hasFenceRight = (hashSegmentSeed(id, 521u) % 4u) != 0u;
    seg.hasLampLeft = (id % 2) == 0;
    seg.hasLampRight = (id % 2) != 0;
    seg.hasCrosswalk = (id >= 0) && ((id % 4) == 1);
    seg.hasStormDrainLeft = (hashSegmentSeed(id, 787u) % 2u) == 0u;
    seg.hasStormDrainRight = (hashSegmentSeed(id, 797u) % 2u) == 0u;

    // Mobiliario urbano 3D na borda externa da calcada (bancos, caixas de correio, placas)
    // Posicionados longe de entradas de garagem, caminhos e postes (zero interferencia na pista)
    auto pickSidewalkProp = [&](bool isLeft, const HouseProp& hProp, bool hasLamp, unsigned int salt) {
        SceneryPropPlacement p;
        const std::uint32_t roll = hashSegmentSeed(id, salt);
        if ((roll % 5u) == 0u) {
            return p; // Alguns trechos livres para ritmo visual natural
        }
        // Prioriza placa de rua perto de faixas de pedestres; senao alterna banco e caixas de correio
        int kind = static_cast<int>((roll / 5u) % 3u); // 0=Bench, 1=MailboxTall, 2=MailboxPost
        if (seg.hasCrosswalk && isLeft) {
            kind = 3; // StreetSign na esquina da faixa de pedestres
        }
        float lz = -segmentLength_ * (0.20f + 0.58f * hashUnitFloat(id, salt + 7u));
        // Evita sobreposicao com garagem, caminho de entrada e poste central
        if (hProp.hasDriveway && std::fabs(lz - hProp.drivewayLocalZ) < 2.2f) {
            lz = (hProp.drivewayLocalZ > -segmentLength_ * 0.5f) ? (-segmentLength_ * 0.78f) : (-segmentLength_ * 0.20f);
        }
        if (std::fabs(lz - hProp.walkwayLocalZ) < 1.5f) {
            lz = clamp(lz + 2.2f, -segmentLength_ + 1.6f, -1.6f);
        }
        if (hasLamp && std::fabs(lz + segmentLength_ * 0.5f) < 1.4f) {
            lz = clamp(lz - 2.1f, -segmentLength_ + 1.6f, -1.6f);
        }
        p.active = true;
        p.kind = kind;
        p.localZ = lz;
        // Encostado na borda externa da calcada (largura 2.6m) para manter calcada ampla e limpa
        p.offsetFromRoadEdge = (kind == 3) ? 0.55f : 2.02f;
        if (kind == 2) {
            // MailboxPost frente em +Z -> gira para encarar a rua
            p.yawDeg = isLeft ? 90.0f : -90.0f;
        } else if (kind == 3) {
            p.yawDeg = isLeft ? 0.0f : 180.0f;
        } else {
            // Bench e MailboxTall frente em +X -> 0 deg no lado esquerdo, 180 deg no lado direito
            p.yawDeg = isLeft ? 0.0f : 180.0f;
        }
        return p;
    };

    seg.leftSidewalkProp = pickSidewalkProp(true, seg.leftHouse, seg.hasLampLeft, 811u);
    seg.rightSidewalkProp = pickSidewalkProp(false, seg.rightHouse, seg.hasLampRight, 829u);

    // Itens de jardim e patio 3D nos terrenos residenciais (mesinhas de jardim, cortador de grama, caixotes, barris)
    auto pickYardProp = [&](bool isLeft, const HouseProp& hProp, unsigned int salt) {
        SceneryPropPlacement p;
        const std::uint32_t roll = hashSegmentSeed(id, salt);
        if ((roll % 4u) == 0u) {
            return p;
        }
        const int kind = 4 + static_cast<int>((roll / 4u) % 4u); // 4=CafeTable, 5=Lawnmower, 6=Crate, 7=Barrel
        float lz = (hProp.localZ > -segmentLength_ * 0.5f)
            ? (-segmentLength_ * (0.72f + 0.14f * hashUnitFloat(id, salt + 11u)))
            : (-segmentLength_ * (0.16f + 0.14f * hashUnitFloat(id, salt + 11u)));
        if (hProp.hasDriveway && std::fabs(lz - hProp.drivewayLocalZ) < 1.8f) {
            lz = clamp(lz + (lz > -segmentLength_ * 0.5f ? -2.6f : 2.6f), -segmentLength_ + 1.8f, -1.8f);
        }
        p.active = true;
        p.kind = kind;
        p.localZ = lz;
        // Dentro do jardim frontal (entre a cerca em 2.95m e a fachada da casa em ~4.8m+)
        p.offsetFromRoadEdge = config::kSidewalkWidth + 1.35f + 0.55f * hashUnitFloat(id, salt + 19u);
        p.yawDeg = (isLeft ? 25.0f : -155.0f) + 70.0f * (hashUnitFloat(id, salt + 23u) - 0.5f);
        return p;
    };

    seg.leftYardProp = pickYardProp(true, seg.leftHouse, 853u);
    seg.rightYardProp = pickYardProp(false, seg.rightHouse, 877u);
}

} // namespace paw
