#include "TestFramework.h"

#include <cmath>
#include <unordered_set>

#include "core/GameConfig.h"
#include "gameplay/World.h"

namespace {

void verifySegmentSafetyAndInvariants(
    const paw::Segment& seg,
    int& previousSafeLane,
    bool& pawTestFailed_
) {
    if (!seg.hasGameplayRows) {
        PAW_EXPECT_EQ(static_cast<int>(seg.obstacles.size()), 0);
        return;
    }

    // 1. Verifica conectividade da rota segura (|deltaLane| <= 1) inclusive entre segmentos
    for (int r = 0; r < paw::config::kObstacleRowsPerSegment; ++r) {
        const int safeLane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
        PAW_EXPECT_TRUE(safeLane >= paw::config::kMinLaneIndex && safeLane <= paw::config::kMaxLaneIndex);
        PAW_EXPECT_TRUE(std::abs(safeLane - previousSafeLane) <= 1);

        const float rowZ = seg.zBack - seg.length() * (r == 0 ? 0.25f : 0.75f);

        // Nenhum obstaculo na fileira pode ocupar a faixa segura
        int blockingInRow = 0;
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            const paw::Obstacle& obs = seg.obstacles[i];
            if (std::fabs(obs.position.z - rowZ) < 1.0f) {
                PAW_EXPECT_TRUE(obs.lane != safeLane);
                ++blockingInRow;
            }
        }
        // Nunca todas as 3 faixas bloqueadas simultaneamente
        PAW_EXPECT_TRUE(blockingInRow <= 2);

        previousSafeLane = safeLane;
    }

    // 2. Nenhum biscoito pode estar sobreposto a obstaculos solidos do segmento
    for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            PAW_EXPECT_FALSE(paw::intersects(seg.biscuits[b].bounds, seg.obstacles[o].bounds));
        }
    }

    // 3. Limites de capacidade por segmento
    PAW_EXPECT_TRUE(static_cast<int>(seg.obstacles.size()) <= paw::config::kMaxObstaclesPerSegment);
    PAW_EXPECT_TRUE(static_cast<int>(seg.biscuits.size()) <= paw::config::kMaxBiscuitsPerSegment);
}

} // namespace

PAW_TEST(WorldPhase2_DeterministicGenerationBySeed) {
    paw::World w1;
    paw::World w2;
    paw::World wDiff;

    w1.init(paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
            paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 12345u);
    w2.init(paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
            paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 12345u);
    wDiff.init(paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
               paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 99999u);

    PAW_EXPECT_EQ(w1.activeObstacleCount(), w2.activeObstacleCount());
    PAW_EXPECT_EQ(w1.activeBiscuitCount(), w2.activeBiscuitCount());

    bool identicalSameSeed = true;
    for (int s = 0; s < w1.segmentCount(); ++s) {
        const paw::Segment& a = w1.segmentAtOrder(s);
        const paw::Segment& b = w2.segmentAtOrder(s);
        if (a.obstacles.size() != b.obstacles.size() || a.biscuits.size() != b.biscuits.size()) {
            identicalSameSeed = false;
            break;
        }
        for (std::size_t i = 0; i < a.obstacles.size(); ++i) {
            if (a.obstacles[i].lane != b.obstacles[i].lane ||
                a.obstacles[i].type != b.obstacles[i].type ||
                a.obstacles[i].visualStyle != b.obstacles[i].visualStyle) {
                identicalSameSeed = false;
                break;
            }
        }
    }
    PAW_EXPECT_TRUE(identicalSameSeed);

    // Semente diferente deve produzir alguma variacao nos segmentos jogaveis
    bool differs = false;
    for (int s = 0; s < w1.segmentCount(); ++s) {
        const paw::Segment& a = w1.segmentAtOrder(s);
        const paw::Segment& c = wDiff.segmentAtOrder(s);
        if (a.obstacles.size() != c.obstacles.size()) {
            differs = true;
            break;
        }
        for (std::size_t i = 0; i < a.obstacles.size(); ++i) {
            if (a.obstacles[i].lane != c.obstacles[i].lane ||
                a.obstacles[i].type != c.obstacles[i].type) {
                differs = true;
                break;
            }
        }
    }
    PAW_EXPECT_TRUE(differs);
}

PAW_TEST(WorldPhase2_RecyclingClearsEntitiesUniqueIdsAndBoundedCount) {
    paw::World world;
    world.init(paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
               paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 4242u);

    std::unordered_set<std::uint64_t> seenIds;
    auto recordSegmentIds = [&](int orderedIdx) {
        const paw::Segment& seg = world.segmentAtOrder(orderedIdx);
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            PAW_EXPECT_TRUE(seenIds.insert(seg.obstacles[i].id).second);
            PAW_EXPECT_FALSE(seg.obstacles[i].hitTriggered);
        }
        for (std::size_t i = 0; i < seg.biscuits.size(); ++i) {
            PAW_EXPECT_TRUE(seenIds.insert(seg.biscuits[i].id).second);
            PAW_EXPECT_FALSE(seg.biscuits[i].collected);
        }
    };

    // Marca biscoitos iniciais como coletados para garantir reinicializacao na reciclagem
    std::vector<paw::Segment>& segs = world.mutableSegments();
    for (std::size_t s = 0; s < segs.size(); ++s) {
        for (std::size_t b = 0; b < segs[s].biscuits.size(); ++b) {
            segs[s].biscuits[b].collected = true;
        }
        for (std::size_t o = 0; o < segs[s].obstacles.size(); ++o) {
            segs[s].obstacles[o].hitTriggered = true;
        }
    }

    float playerZ = 0.0f;
    for (int step = 0; step < 300; ++step) {
        playerZ -= 1.0f;
        const int recycled = world.update(playerZ, playerZ + 6.5f, 0.5f);
        for (int r = 0; r < recycled; ++r) {
            recordSegmentIds(world.segmentCount() - recycled + r);
        }
        PAW_EXPECT_TRUE(world.activeObstacleCount() <= paw::config::kSegmentCount * paw::config::kMaxObstaclesPerSegment);
        PAW_EXPECT_TRUE(world.activeBiscuitCount() <= paw::config::kSegmentCount * paw::config::kMaxBiscuitsPerSegment);
    }

    PAW_EXPECT_TRUE(world.recycledCount() >= 12);
    PAW_EXPECT_TRUE(seenIds.size() > 30u);
}

PAW_TEST(WorldPhase2_StressTest1000SegmentsMultipleSeeds) {
    const std::uint32_t seeds[3] = {101u, 20261208u, 777777u};
    const int segmentsPerSeed = 400; // 3 * 400 = 1.200 geracoes de segmentos (> 1.000)

    int totalSegmentsVerified = 0;
    bool sawLow = false;
    bool sawHigh = false;
    bool sawOverhead = false;
    bool sawNarrow = false;

    for (int seedIdx = 0; seedIdx < 3; ++seedIdx) {
        paw::World world;
        world.init(
            paw::config::kSegmentCount,
            paw::config::kSegmentLength,
            paw::config::kInitialRearSegments,
            paw::config::kRecycleBehindMargin,
            paw::config::kMinForwardRunway,
            seeds[seedIdx]
        );

        int prevSafeLane = 0;
        for (int i = 0; i < world.segmentCount(); ++i) {
            verifySegmentSafetyAndInvariants(world.segmentAtOrder(i), prevSafeLane, pawTestFailed_);
            ++totalSegmentsVerified;
        }

        float playerZ = 0.0f;
        int generatedForSeed = 0;
        while (generatedForSeed < segmentsPerSeed) {
            playerZ -= paw::config::kSegmentLength;
            const float diff = paw::clamp(static_cast<float>(generatedForSeed) / static_cast<float>(segmentsPerSeed), 0.0f, 1.0f);
            const int recycled = world.update(playerZ, playerZ + 6.5f, diff);
            for (int r = 0; r < recycled; ++r) {
                const paw::Segment& newlyRecycled = world.segmentAtOrder(world.segmentCount() - recycled + r);
                verifySegmentSafetyAndInvariants(newlyRecycled, prevSafeLane, pawTestFailed_);
                for (std::size_t o = 0; o < newlyRecycled.obstacles.size(); ++o) {
                    if (newlyRecycled.obstacles[o].type == paw::ObstacleType::LowJumpable) sawLow = true;
                    if (newlyRecycled.obstacles[o].type == paw::ObstacleType::HighBlocking) sawHigh = true;
                    if (newlyRecycled.obstacles[o].type == paw::ObstacleType::OverheadDuckable) sawOverhead = true;
                    if (newlyRecycled.obstacles[o].type == paw::ObstacleType::NarrowPassage) sawNarrow = true;
                }
                ++generatedForSeed;
                ++totalSegmentsVerified;
            }

            // Continuidade e contagem constante ao longo do estresse
            PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
            const paw::Segment& segA = world.segmentAtOrder(0);
            const paw::Segment& segB = world.segmentAtOrder(1);
            PAW_EXPECT_NEAR(segA.zFront, segB.zBack, 1e-4f);
        }
    }

    PAW_EXPECT_TRUE(totalSegmentsVerified >= 1200);
    PAW_EXPECT_TRUE(sawLow);
    PAW_EXPECT_TRUE(sawHigh);
    PAW_EXPECT_TRUE(sawOverhead);
    PAW_EXPECT_FALSE(sawNarrow);
}
