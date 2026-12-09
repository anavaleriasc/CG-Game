#include "TestFramework.h"

#include "core/Game.h"
#include "gameplay/Collision.h"
#include "gameplay/Player.h"
#include "gameplay/World.h"

PAW_TEST(Collision_SeparatedOverlappingAndBoundaryTouch3D) {
    const paw::AABB boxA(paw::Vec3(0.0f, 0.0f, -2.0f), paw::Vec3(1.0f, 1.0f, -1.0f));
    const paw::AABB boxOverlap(paw::Vec3(0.5f, 0.5f, -1.5f), paw::Vec3(1.5f, 1.5f, -0.5f));
    const paw::AABB boxSeparatedY(paw::Vec3(0.0f, 1.05f, -2.0f), paw::Vec3(1.0f, 2.0f, -1.0f));
    const paw::AABB boxTouchZ(paw::Vec3(0.0f, 0.0f, -1.0f), paw::Vec3(1.0f, 1.0f, 0.0f));

    PAW_EXPECT_TRUE(paw::testAABBOverlap3D(boxA, boxOverlap));
    PAW_EXPECT_FALSE(paw::testAABBOverlap3D(boxA, boxSeparatedY));
    PAW_EXPECT_TRUE(paw::testAABBOverlap3D(boxA, boxTouchZ));
}

PAW_TEST(Collision_DuringLaneSwitch) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    // Obstaculo alto na faixa direita (+1) em Z = -5.0
    const paw::Obstacle obs = paw::World::createCanonicalObstacle(
        101u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 1, -5.0f
    );
    PAW_EXPECT_TRUE(world.addManualObstacle(obs));

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -3.5f));
    player.moveRight();

    paw::CollisionSystem collision;
    paw::CollisionFrameResult result;
    int hits = 0;

    for (int i = 0; i < 30; ++i) {
        const paw::AABB prev = player.bounds();
        player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
        collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
        hits += static_cast<int>(result.enteredObstacles.size());
    }

    PAW_EXPECT_EQ(hits, 1);
}

PAW_TEST(Collision_JumpOverLowObstacleAndInsufficientJump) {
    // 1. Salto bem-sucedido supera obstaculo baixo sem colisao
    {
        paw::World world;
        world.init();
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualObstacle(paw::World::createCanonicalObstacle(
            201u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -5.0f
        )));

        paw::Player player;
        player.reset();
        player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -2.2f));
        PAW_EXPECT_TRUE(player.jump());

        paw::CollisionSystem collision;
        paw::CollisionFrameResult result;
        int hits = 0;
        for (int i = 0; i < 50; ++i) {
            const paw::AABB prev = player.bounds();
            player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
            collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
            hits += static_cast<int>(result.enteredObstacles.size());
        }
        PAW_EXPECT_EQ(hits, 0);
    }

    // 2. Salto tardio/insuficiente resulta em colisao
    {
        paw::World world;
        world.init();
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualObstacle(paw::World::createCanonicalObstacle(
            202u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -5.0f
        )));

        paw::Player player;
        player.reset();
        player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -4.3f));
        PAW_EXPECT_TRUE(player.jump()); // Muito proximo -> altura insuficiente ao cruzar Z=-5

        paw::CollisionSystem collision;
        paw::CollisionFrameResult result;
        int hits = 0;
        for (int i = 0; i < 20; ++i) {
            const paw::AABB prev = player.bounds();
            player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
            collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
            hits += static_cast<int>(result.enteredObstacles.size());
        }
        PAW_EXPECT_EQ(hits, 1);
    }
}

PAW_TEST(Collision_DuckUnderOverheadAndStandingCollision) {
    // 1. Passagem agachada sob obstaculo suspenso (sem colisao e com teto detectado)
    {
        paw::World world;
        world.init();
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualObstacle(paw::World::createCanonicalObstacle(
            301u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -5.0f
        )));

        paw::Player player;
        player.reset();
        player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -3.5f));
        PAW_EXPECT_TRUE(player.startDuck());

        paw::CollisionSystem collision;
        paw::CollisionFrameResult result;
        int hits = 0;
        bool sawCeilingBlocked = false;
        for (int i = 0; i < 35; ++i) {
            const paw::AABB prev = player.bounds();
            const bool ceiling = collision.isCeilingBlocked(player.standingBounds(), world);
            player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, ceiling);
            collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
            hits += static_cast<int>(result.enteredObstacles.size());
            if (result.ceilingBlocked) {
                sawCeilingBlocked = true;
            }
        }
        PAW_EXPECT_EQ(hits, 0);
        PAW_EXPECT_TRUE(sawCeilingBlocked);
    }

    // 2. Sem agachar, colide com o obstaculo suspenso
    {
        paw::World world;
        world.init();
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualObstacle(paw::World::createCanonicalObstacle(
            302u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -5.0f
        )));

        paw::Player player;
        player.reset();
        player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -3.5f));

        paw::CollisionSystem collision;
        paw::CollisionFrameResult result;
        int hits = 0;
        for (int i = 0; i < 35; ++i) {
            const paw::AABB prev = player.bounds();
            player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
            collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
            hits += static_cast<int>(result.enteredObstacles.size());
        }
        PAW_EXPECT_EQ(hits, 1);
    }
}

PAW_TEST(Collision_NarrowPassageAllowsDogAndBlocksOwnerByGeometry) {
    const paw::Obstacle gate = paw::World::createCanonicalObstacle(
        401u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -10.0f
    );

    paw::Player dog;
    dog.reset();
    dog.setPositionForTest(paw::Vec3(0.0f, 0.0f, -10.0f));

    // AABB da tutora (altura 1.72m) na mesma posicao
    const paw::AABB ownerBox = paw::AABB::fromCenterExtents(
        paw::Vec3(0.0f, paw::config::kOwnerHeight * 0.5f, -10.0f),
        paw::Vec3(paw::config::kOwnerHalfWidth, paw::config::kOwnerHeight * 0.5f, paw::config::kOwnerHalfLength)
    );

    // Cachorro passa livremente pela abertura inferior; tutora colide fisicamente
    PAW_EXPECT_FALSE(paw::testAABBOverlap3D(dog.bounds(), gate.bounds));
    PAW_EXPECT_TRUE(paw::testAABBOverlap3D(ownerBox, gate.bounds));
}

PAW_TEST(Collision_SinglePenaltyPerEventEntryExitAndMaxSpeedAntiTunneling) {
    // 1. Penalidade aplicada apenas uma vez ao atravessar carro longo em multiplos passos
    {
        paw::World world;
        world.init();
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualObstacle(paw::World::createCanonicalObstacle(
            501u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -8.0f
        )));

        paw::Player player;
        player.reset();
        player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -5.0f));

        paw::CollisionSystem collision;
        paw::CollisionFrameResult result;
        int enteredEvents = 0;
        int exitedEvents = 0;

        for (int i = 0; i < 80; ++i) {
            const paw::AABB prev = player.bounds();
            player.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
            collision.evaluatePlayerStep(prev, player.bounds(), player.standingBounds(), world, result);
            if (!result.enteredObstacles.empty()) {
                player.applyCollisionPenalty();
                enteredEvents += static_cast<int>(result.enteredObstacles.size());
            }
            exitedEvents += static_cast<int>(result.exitedObstacleIds.size());
        }

        PAW_EXPECT_EQ(enteredEvents, 1);
        PAW_EXPECT_EQ(exitedEvents, 1);
    }

    // 2. Prevencao de tunneling em velocidade maxima (e extrema: 60 m/s contra barreira fina)
    {
        const paw::Obstacle thinFence = paw::World::createCanonicalObstacle(
            502u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -10.0f
        );

        // Salto direto de Z=-8.5 para Z=-11.5 em um unico passo (atravessando Z=-10.0 inteiro)
        const paw::AABB prevBox = paw::AABB::fromCenterExtents(
            paw::Vec3(0.0f, 0.325f, -8.5f),
            paw::Vec3(paw::config::kPlayerHalfWidth, 0.325f, paw::config::kPlayerHalfLength)
        );
        const paw::AABB currBox = paw::AABB::fromCenterExtents(
            paw::Vec3(0.0f, 0.325f, -11.5f),
            paw::Vec3(paw::config::kPlayerHalfWidth, 0.325f, paw::config::kPlayerHalfLength)
        );

        // Overlap estatico puro perderia a colisao; Swept AABB 3D detecta com precisao
        PAW_EXPECT_FALSE(paw::testAABBOverlap3D(prevBox, thinFence.bounds));
        PAW_EXPECT_FALSE(paw::testAABBOverlap3D(currBox, thinFence.bounds));
        float toi = -1.0f;
        PAW_EXPECT_TRUE(paw::testSweptAABB3D(prevBox, currBox, thinFence.bounds, &toi));
        PAW_EXPECT_TRUE(toi >= 0.0f && toi <= 1.0f);
    }
}
