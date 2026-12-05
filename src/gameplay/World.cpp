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
      gameMode_(GameMode::Escape) {}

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

int World::update(float entityAZ, float entityBZ, float difficultyFactor) {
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
        segments_[i].hasGameplayRows = false;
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
    return b;
}

void World::recycleRearmostSegment(float difficultyFactor) {
    Segment& rearSeg = segments_[static_cast<std::size_t>(rearIndex_)];
    const Segment& frontSeg = segments_[static_cast<std::size_t>(frontIndex_)];

    // Limpa conteudo anterior preservando capacidade pre-alocada
    rearSeg.obstacles.clear();
    rearSeg.biscuits.clear();
    rearSeg.hasGameplayRows = false;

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
    seg.hasGameplayRows = false;
    seg.rowSafeLanes.fill(lastSafeLane_);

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

    const float row0Z = seg.zBack - (segmentLength_ * 0.25f); // zBack - 4.5m
    const float row1Z = seg.zBack - (segmentLength_ * 0.75f); // zBack - 13.5m

    // Garantia de conectividade entre fileiras e entre segmentos:
    // cada fileira escolhe uma faixa livre adjacente ou igual a anterior (|deltaLane| <= 1).
    const int safeLane0 = pickNextSafeLane(lastSafeLane_);
    seg.rowSafeLanes[0] = safeLane0;
    spawnRowObstacles(seg, safeLane0, row0Z, difficultyFactor);
    lastSafeLane_ = safeLane0;

    const int safeLane1 = pickNextSafeLane(lastSafeLane_);
    seg.rowSafeLanes[1] = safeLane1;
    spawnRowObstacles(seg, safeLane1, row1Z, difficultyFactor);
    lastSafeLane_ = safeLane1;

    spawnSegmentBiscuits(seg, safeLane0, safeLane1, row0Z, row1Z);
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

        // Distribuicao variada entre os 4 tipos de obstaculos conforme dificuldade
        const float highThreshold = (gameMode_ == GameMode::Rescue)
            ? lerp(0.30f, 0.42f, diff)
            : lerp(0.28f, 0.44f, difficultyFactor);
        const float lowThreshold = highThreshold + ((gameMode_ == GameMode::Rescue)
            ? lerp(0.28f, 0.20f, diff)
            : lerp(0.36f, 0.24f, difficultyFactor));
        const float overheadThreshold = lowThreshold + ((gameMode_ == GameMode::Rescue) ? 0.20f : 0.22f);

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
            const int v = static_cast<int>(rng_() % 3u);
            if (v == 0) {
                style = ObstacleVisualStyle::Cone;
            } else if (v == 1) {
                style = ObstacleVisualStyle::SmallCrate;
            } else {
                style = ObstacleVisualStyle::LowFence;
            }
        } else if (roll < overheadThreshold) {
            type = ObstacleType::OverheadDuckable;
            style = ((rng_() % 2u) == 0u)
                ? ObstacleVisualStyle::OverheadBarrier
                : ObstacleVisualStyle::GardenBench;
        } else {
            type = ObstacleType::NarrowPassage;
            style = ObstacleVisualStyle::DogGatePassage;
        }

        const Obstacle candidate = createCanonicalObstacle(nextEntityId_, type, style, lane, rowZ, gameMode_);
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

void World::populateDecor(Segment& seg) const {
    const int id = seg.id;

    // Casa do lado esquerdo
    seg.leftHouse.localZ = -segmentLength_ * (0.35f + 0.30f * hashUnitFloat(id, 11u));
    seg.leftHouse.width = 4.6f + 1.8f * hashUnitFloat(id, 23u);
    seg.leftHouse.height = 3.2f + 1.6f * hashUnitFloat(id, 37u);
    seg.leftHouse.depth = 5.6f + 2.2f * hashUnitFloat(id, 53u);
    seg.leftHouse.roofHeight = 1.6f + 0.9f * hashUnitFloat(id, 71u);
    seg.leftHouse.wallColorIndex = static_cast<int>(hashSegmentSeed(id, 89u) % 5u);
    seg.leftHouse.roofColorIndex = static_cast<int>(hashSegmentSeed(id, 101u) % 4u);
    seg.leftHouse.hasChimney = (hashSegmentSeed(id, 113u) % 2u) == 0u;

    // Casa do lado direito
    seg.rightHouse.localZ = -segmentLength_ * (0.35f + 0.30f * hashUnitFloat(id, 127u));
    seg.rightHouse.width = 4.6f + 1.8f * hashUnitFloat(id, 139u);
    seg.rightHouse.height = 3.2f + 1.6f * hashUnitFloat(id, 151u);
    seg.rightHouse.depth = 5.6f + 2.2f * hashUnitFloat(id, 167u);
    seg.rightHouse.roofHeight = 1.6f + 0.9f * hashUnitFloat(id, 181u);
    seg.rightHouse.wallColorIndex = static_cast<int>(hashSegmentSeed(id, 193u) % 5u);
    seg.rightHouse.roofColorIndex = static_cast<int>(hashSegmentSeed(id, 211u) % 4u);
    seg.rightHouse.hasChimney = (hashSegmentSeed(id, 227u) % 2u) == 0u;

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
    }

    seg.hasFenceLeft = (hashSegmentSeed(id, 503u) % 4u) != 0u;
    seg.hasFenceRight = (hashSegmentSeed(id, 521u) % 4u) != 0u;
    seg.hasLampLeft = (id % 2) == 0;
    seg.hasLampRight = (id % 2) != 0;
}

} // namespace paw
