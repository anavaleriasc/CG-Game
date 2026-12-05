#include "TestFramework.h"

#include <cmath>

#include "core/Game.h"
#include "core/GameConfig.h"
#include "gameplay/DogAI.h"
#include "gameplay/Player.h"
#include "gameplay/World.h"

PAW_TEST(DogAI_IndependentPositionAndSpeedNoTeleport) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32001u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);

    const float initialGap = owner.position().z - dog.position().z;
    PAW_EXPECT_NEAR(initialGap, paw::config::kRescueInitialDistance, 1e-4f);

    const float dt = paw::config::kFixedTimeStep;
    const float maxStepZ = paw::config::kDogAbsoluteMaxSpeed * dt + 1e-3f;
    const float maxStepX = paw::config::kDogLaneSwitchSpeed * 1.55f * dt + 1e-3f;

    // Quando a tutora tropeca (-40%), a distancia abre porque o cachorro possui velocidade independente
    owner.applyMinorCollision();
    for (int i = 0; i < 60; ++i) {
        const paw::Vec3 prevDogPos = dog.position();
        owner.update(dt, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(dt, owner, world, 0.0f);
        world.update(owner.position().z, dog.position().z, 0.0f);

        PAW_EXPECT_TRUE(std::fabs(dog.position().z - prevDogPos.z) <= maxStepZ);
        PAW_EXPECT_TRUE(std::fabs(dog.position().x - prevDogPos.x) <= maxStepX);
    }

    const float gapAfterOwnerStumble = owner.position().z - dog.position().z;
    PAW_EXPECT_TRUE(gapAfterOwnerStumble > initialGap + 2.0f);
}

PAW_TEST(DogAI_RunningAndAvoidingViableLane) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32002u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);
    const float dogStartZ = dog.position().z;

    // Obstaculos bloqueando faixa -1 e 0 a 20m a frente -> fora do horizonte inicial
    const float obsZ = dogStartZ - 20.0f;
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            32101u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, -1, obsZ, paw::GameMode::Rescue
        )
    ));
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            32102u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, obsZ, paw::GameMode::Rescue
        )
    ));

    // No 1o passo, obstaculos estao alem do horizonte -> RUNNING sem onisciencia
    dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
    PAW_EXPECT_EQ(dog.state(), paw::DogState::Running);
    PAW_EXPECT_FALSE(dog.hasDetectedObstacle());

    bool enteredAvoiding = false;
    bool reachedSafeLane = false;
    for (int i = 0; i < 240; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
        if (dog.state() == paw::DogState::Avoiding) {
            enteredAvoiding = true;
        }
        if (dog.currentLane() == 1) {
            reachedSafeLane = true;
        }
    }

    PAW_EXPECT_TRUE(enteredAvoiding);
    PAW_EXPECT_TRUE(reachedSafeLane);
    PAW_EXPECT_EQ(dog.collisionCount(), 0);
    PAW_EXPECT_TRUE(dog.position().z < obsZ - 2.0f);
}

PAW_TEST(DogAI_OpportunisticNarrowPassageUsage) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32003u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);
    const float gateZ = dog.position().z - 8.0f;

    // Coloca NARROW_PASSAGE na faixa +1 a 8m a frente (dentro do horizonte quando o cachorro avanca)
    // enquanto a faixa 0 esta livre: a DogAI deve aproveitar a passagem exclusiva taticamente!
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            32103u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 1, gateZ, paw::GameMode::Rescue
        )
    ));

    bool passedThroughGateLane = false;
    for (int i = 0; i < 120; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
        if (std::fabs(dog.position().z - gateZ) < 1.2f && dog.currentLane() == 1) {
            passedThroughGateLane = true;
        }
    }

    PAW_EXPECT_TRUE(passedThroughGateLane);
    PAW_EXPECT_TRUE(dog.narrowPassageUses() >= 1);
    PAW_EXPECT_EQ(dog.collisionCount(), 0);
}

PAW_TEST(DogAI_EscapingBurstBoundedDurationAndCooldown) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32004u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);

    // Coloca tutora proxima (<= 5.5m) para acionar ESCAPING
    dog.setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -4.5f), paw::config::kDogInitialSpeed);

    bool sawEscaping = false;
    float maxEscapeSpeed = 0.0f;
    // Roda 1.0s (dentro do surto de 1.6s)
    for (int i = 0; i < 60; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
        if (dog.state() == paw::DogState::Escaping) {
            sawEscaping = true;
        }
        if (dog.longitudinalSpeed() > maxEscapeSpeed) {
            maxEscapeSpeed = dog.longitudinalSpeed();
        }
    }
    PAW_EXPECT_TRUE(sawEscaping);
    PAW_EXPECT_TRUE(maxEscapeSpeed > paw::config::kDogInitialSpeed + 0.8f);

    // Apos mais 1.2s (total 2.2s > 1.6s): surto deve encerrar e entrar em cooldown obrigatorio!
    for (int i = 0; i < 72; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
    }
    PAW_EXPECT_FALSE(dog.isEscapingBurstActive());
    PAW_EXPECT_TRUE(dog.escapeCooldownRemaining() > 5.0f);
    PAW_EXPECT_TRUE(dog.state() != paw::DogState::Escaping);
    PAW_EXPECT_NEAR(dog.longitudinalSpeed(), paw::config::kDogInitialSpeed, 0.25f);
}

PAW_TEST(DogAI_AttractedPreservedDuringObstacleAvoidanceAndRecoversSpeed) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32005u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);
    const float obsZ = dog.position().z - 11.5f;

    // Obstaculo alto na faixa 0 a 11.5m a frente (> horizonte inicial):
    // primeiro o cachorro desacelera em ATTRACTED (-35%) e entao desvia preservando a reducao
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            32105u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, obsZ, paw::GameMode::Rescue
        )
    ));

    // Ativa atracao por petisco (2.0s, -35% velocidade)
    PAW_EXPECT_TRUE(dog.applyTreatAttraction(paw::config::kRescueTreatAttractDuration));
    PAW_EXPECT_FALSE(dog.applyTreatAttraction(paw::config::kRescueTreatAttractDuration)); // Sem acumulacao
    PAW_EXPECT_EQ(dog.state(), paw::DogState::Attracted);

    bool sawAvoidingWhileAttracted = false;
    bool returnedToAttractedAfterAvoid = false;
    const float expectedAttractedSpeed = paw::config::kDogInitialSpeed * paw::config::kRescueTreatSpeedFactor;

    // Avanca 1.8s (108 passos): cachorro desacelera, desvia preservando timer e reducao, e volta a ATTRACTED
    for (int i = 0; i < 108; ++i) {
        const float prevAttractTimer = dog.attractedTimeRemaining();
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);

        PAW_EXPECT_TRUE(dog.isAttracted());
        PAW_EXPECT_TRUE(dog.attractedTimeRemaining() < prevAttractTimer);
        if (dog.state() == paw::DogState::Avoiding) {
            sawAvoidingWhileAttracted = true;
            // Mesmo desviando, velocidade respeita reducao de atracao (-35%)
            PAW_EXPECT_TRUE(dog.longitudinalSpeed() <= expectedAttractedSpeed + 0.35f);
        }
        if (sawAvoidingWhileAttracted && dog.state() == paw::DogState::Attracted) {
            returnedToAttractedAfterAvoid = true;
        }
    }

    PAW_EXPECT_TRUE(sawAvoidingWhileAttracted);
    PAW_EXPECT_TRUE(returnedToAttractedAfterAvoid);
    PAW_EXPECT_EQ(dog.collisionCount(), 0);

    // Apos concluir os 2.0s de atracao (+1.0s para acelerar de volta): retorna ao normal
    for (int i = 0; i < 90; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
    }
    PAW_EXPECT_FALSE(dog.isAttracted());
    PAW_EXPECT_EQ(dog.state(), paw::DogState::Running);
    PAW_EXPECT_NEAR(dog.longitudinalSpeed(), paw::config::kDogInitialSpeed, 0.15f);
}

PAW_TEST(DogAI_OwnCollisionPenaltyIndependentAndCaughtState) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32006u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);
    const float wallZ = dog.position().z - 3.0f;

    // Cerca as 3 faixas a 3m a frente para forcar colisao fisica da DogAI
    for (int lane = -1; lane <= 1; ++lane) {
        PAW_EXPECT_TRUE(world.addManualObstacle(
            paw::World::createCanonicalObstacle(
                static_cast<std::uint64_t>(32200 + lane + 1),
                paw::ObstacleType::HighBlocking,
                paw::ObstacleVisualStyle::HighBarrier,
                lane,
                wallZ,
                paw::GameMode::Rescue
            )
        ));
    }

    bool sawRecover = false;
    for (int i = 0; i < 60; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
        if (dog.isRecoveringFromCollision()) {
            sawRecover = true;
        }
    }

    PAW_EXPECT_TRUE(sawRecover);
    PAW_EXPECT_EQ(dog.collisionCount(), 1); // Deduplicado por dogAiHitTriggered

    // Transicao para CAUGHT encerra movimento
    dog.markCaught();
    PAW_EXPECT_EQ(dog.state(), paw::DogState::Caught);
    const float zAtCaught = dog.position().z;
    dog.update(paw::config::kFixedTimeStep, owner, world, 0.0f);
    PAW_EXPECT_NEAR(dog.position().z, zAtCaught, 1e-6f);
    PAW_EXPECT_NEAR(dog.longitudinalSpeed(), 0.0f, 1e-6f);
}

PAW_TEST(DogAI_OwnerNeverOvertakesDogEvenWhenAttractedOrRecovering) {
    paw::World world;
    world.init(
        paw::config::kSegmentCount, paw::config::kSegmentLength, paw::config::kInitialRearSegments,
        paw::config::kRecycleBehindMargin, paw::config::kMinForwardRunway, 32007u, paw::GameMode::Rescue
    );
    world.clearAllGameplayEntities();

    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);
    paw::DogAI dog;
    dog.reset(owner.position().z);

    // 1. Aproxima o cachorro perto da tutora em faixa adjacente e ativa ATTRACTED (-35% vel):
    //    a tutora encosta no alcance de captura, mas NUNCA ultrapassa o cachorro!
    dog.setPositionAndSpeedForTest(
        paw::Vec3(paw::config::laneToWorldX(1), 0.0f, owner.position().z - 2.0f),
        paw::config::kDogInitialSpeed
    );
    PAW_EXPECT_TRUE(dog.applyTreatAttraction(paw::config::kRescueTreatAttractDuration));

    const float dt = paw::config::kFixedTimeStep;
    const float maxStepZ = paw::config::kDogAbsoluteMaxSpeed * dt + 1e-3f;

    for (int i = 0; i < 180; ++i) {
        const float prevDogZ = dog.position().z;
        owner.update(dt, paw::config::kRescueOwnerMaxBaseSpeed, false);
        dog.update(dt, owner, world, 0.5f);
        world.update(owner.position().z, dog.position().z, 0.5f);

        const float chaseDist = owner.position().z - dog.position().z;
        PAW_EXPECT_TRUE(chaseDist >= paw::config::kRescueMinChaseDistance - 1e-4f);
        PAW_EXPECT_TRUE(std::fabs(dog.position().z - prevDogZ) <= maxStepZ);
    }

    // 2. Forca colisao fisica da DogAI logo a frente da tutora em velocidade maxima:
    //    mesmo em recuperacao de colisao, o cachorro permanece a frente da tutora (zero ultrapassagem).
    world.clearAllGameplayEntities();
    dog.setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, owner.position().z - 2.2f),
        paw::config::kDogInitialSpeed
    );
    const float wallZ = dog.position().z - 1.4f;
    for (int lane = -1; lane <= 1; ++lane) {
        PAW_EXPECT_TRUE(world.addManualObstacle(
            paw::World::createCanonicalObstacle(
                static_cast<std::uint64_t>(32300 + lane + 1),
                paw::ObstacleType::HighBlocking,
                paw::ObstacleVisualStyle::HighBarrier,
                lane,
                wallZ,
                paw::GameMode::Rescue
            )
        ));
    }

    bool observedCollision = false;
    for (int i = 0; i < 90; ++i) {
        const float prevDogZ = dog.position().z;
        owner.update(dt, paw::config::kRescueOwnerMaxBaseSpeed, false);
        dog.update(dt, owner, world, 1.0f);
        if (dog.isRecoveringFromCollision()) {
            observedCollision = true;
        }
        const float chaseDist = owner.position().z - dog.position().z;
        PAW_EXPECT_TRUE(chaseDist >= paw::config::kRescueMinChaseDistance - 1e-4f);
        PAW_EXPECT_TRUE(std::fabs(dog.position().z - prevDogZ) <= maxStepZ);
    }
    PAW_EXPECT_TRUE(observedCollision);
}
