#include "TestFramework.h"

#include "core/GameConfig.h"
#include "gameplay/World.h"

namespace {

void verifyWorldContinuity(const paw::World& world, bool& pawTestFailed_) {
    const int count = world.segmentCount();
    PAW_EXPECT_TRUE(count >= 2);

    const float expectedLen = world.segmentLength();
    for (int i = 0; i < count; ++i) {
        const paw::Segment& seg = world.segmentAtOrder(i);
        PAW_EXPECT_NEAR(seg.length(), expectedLen, 1e-4f);
        PAW_EXPECT_TRUE(seg.zFront < seg.zBack);

        if (i + 1 < count) {
            const paw::Segment& nextSeg = world.segmentAtOrder(i + 1);
            // Continuidade espacial exata sem lacunas nem sobreposicao
            PAW_EXPECT_NEAR(seg.zFront, nextSeg.zBack, 1e-4f);
        }
    }

    const float totalSpan = world.maxBackZ() - world.minFrontZ();
    PAW_EXPECT_NEAR(totalSpan, static_cast<float>(count) * expectedLen, 1e-3f);
}

} // namespace

PAW_TEST(World_InitialSegmentCountContinuityAndNoGaps) {
    paw::World world;
    world.init();

    PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
    PAW_EXPECT_NEAR(world.segmentLength(), paw::config::kSegmentLength, 1e-5f);
    PAW_EXPECT_EQ(world.recycledCount(), 0);

    verifyWorldContinuity(world, pawTestFailed_);

    // Posicoes iniciais de jogador (0.0) e tutora (+6.5) devem estar cobertas
    PAW_EXPECT_TRUE(world.isZCovered(0.0f));
    PAW_EXPECT_TRUE(world.isZCovered(paw::config::kInitialChaseDistance));
    PAW_EXPECT_FALSE(world.ownerOutsideActiveWorld());
}

PAW_TEST(World_PreservesBothOccupiedSegmentsDuringNormalChase) {
    paw::World world;
    world.init();

    // Testa com tres distancias realistas de perseguicao (6.5m, 16m, 30m)
    const float chaseDistances[3] = {6.5f, 16.0f, 30.0f};
    for (int d = 0; d < 3; ++d) {
        world.init();
        const float gap = chaseDistances[d];
        float playerZ = 0.0f;

        for (int step = 0; step < 600; ++step) {
            playerZ -= 0.25f;
            const float ownerZ = playerZ + gap;
            world.update(playerZ, ownerZ);

            PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
            PAW_EXPECT_TRUE(world.isZCovered(playerZ));
            PAW_EXPECT_TRUE(world.isZCovered(ownerZ));
            PAW_EXPECT_FALSE(world.ownerOutsideActiveWorld());
        }

        PAW_EXPECT_TRUE(world.recycledCount() > 0);
        verifyWorldContinuity(world, pawTestFailed_);
    }
}

PAW_TEST(World_HorizonSafeguardWhenOwnerIsExcessivelyDistant) {
    paw::World world;
    world.init();

    // Tutora parada muito atras (+50m) enquanto jogador corre -600m (sem teletransporte)
    const float frozenOwnerZ = 50.0f;
    float playerZ = 0.0f;

    for (int step = 0; step < 1200; ++step) {
        playerZ -= 0.5f;
        world.update(playerZ, frozenOwnerZ);

        // Quantidade constante, jogador sempre coberto e horizonte minimo garantido
        PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
        PAW_EXPECT_TRUE(world.isZCovered(playerZ));

        const float forwardRunway = playerZ - world.minFrontZ();
        PAW_EXPECT_TRUE(forwardRunway >= paw::config::kMinForwardRunway - 1e-3f);
    }

    // Reciclagem nao foi bloqueada indefinidamente e status da tutora foi sinalizado
    PAW_EXPECT_TRUE(world.recycledCount() >= 25);
    PAW_EXPECT_TRUE(world.ownerOutsideActiveWorld());
    verifyWorldContinuity(world, pawTestFailed_);
}

PAW_TEST(World_StabilityAfterManyRecyclingCycles) {
    paw::World world;
    world.init();

    float playerZ = 0.0f;
    int lastMinId = world.segmentAtOrder(0).id;

    // Avanca 2.700 metros (~150 ciclos completos de reciclagem)
    for (int step = 0; step < 9000; ++step) {
        playerZ -= 0.30f;
        const float ownerZ = playerZ + 8.5f;
        world.update(playerZ, ownerZ);

        if ((step % 500) == 0) {
            PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
            PAW_EXPECT_TRUE(world.isZCovered(playerZ));
            PAW_EXPECT_TRUE(world.isZCovered(ownerZ));
            verifyWorldContinuity(world, pawTestFailed_);
        }
    }

    PAW_EXPECT_TRUE(world.recycledCount() >= 140);
    PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
    PAW_EXPECT_TRUE(world.segmentAtOrder(0).id > lastMinId);

    // IDs estritamente crescentes de tras para frente
    for (int i = 0; i + 1 < world.segmentCount(); ++i) {
        PAW_EXPECT_TRUE(world.segmentAtOrder(i).id < world.segmentAtOrder(i + 1).id);
    }

    verifyWorldContinuity(world, pawTestFailed_);
}
