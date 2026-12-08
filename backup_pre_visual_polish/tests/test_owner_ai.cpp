#include "TestFramework.h"

#include <cmath>

#include "core/Game.h"
#include "core/GameConfig.h"
#include "gameplay/OwnerAI.h"
#include "gameplay/Player.h"
#include "gameplay/World.h"

PAW_TEST(OwnerAI_IndependentPositionAndSpeedNoFixedDistance) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    paw::OwnerAI owner;
    owner.reset(player.position().z);

    const float initialGap = owner.position().z - player.position().z;
    PAW_EXPECT_NEAR(initialGap, paw::config::kInitialChaseDistance, 1e-4f);

    // 1. Ativa Modo Travessura no cachorro: distancia deve abrir (sem distancia fixa!)
    player.addEnergy(paw::config::kEnergyMax);
    PAW_EXPECT_TRUE(player.activateMischiefMode());
    for (int i = 0; i < 90; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        world.update(player.position().z, owner.position().z, 0.0f);
    }
    const float gapAfterBoost = owner.position().z - player.position().z;
    PAW_EXPECT_TRUE(gapAfterBoost > initialGap + 2.5f);

    // 2. Apos terminar o boost, aplica penalidade leve ao cachorro: tutora reduz a distancia autonomamente
    for (int i = 0; i < 200; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        world.update(player.position().z, owner.position().z, 0.0f);
    }
    const float gapBeforeStumble = owner.position().z - player.position().z;
    player.applyMinorCollision();
    for (int i = 0; i < 60; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        world.update(player.position().z, owner.position().z, 0.0f);
    }
    const float gapAfterStumble = owner.position().z - player.position().z;
    PAW_EXPECT_TRUE(gapAfterStumble < gapBeforeStumble - 1.5f);
}

PAW_TEST(OwnerAI_ChaseOnClearTrack) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    paw::OwnerAI owner;
    owner.reset(player.position().z);

    const float startZ = owner.position().z;
    for (int i = 0; i < 120; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        const bool captured = owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        PAW_EXPECT_FALSE(captured);
        PAW_EXPECT_EQ(owner.state(), paw::OwnerState::Chase);
        PAW_EXPECT_FALSE(owner.hasDetectedObstacle());
    }

    PAW_EXPECT_TRUE(owner.position().z < startZ - 12.0f);
    PAW_EXPECT_EQ(owner.currentLane(), 0);
}

PAW_TEST(OwnerAI_TransitionsChaseToAvoidWithinHorizon) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    // Obstaculo colocado a 18m a frente da tutora (fora do horizonte inicial ~9.1m)
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            8001u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -11.5f
        )
    ));

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -20.0f));

    paw::OwnerAI owner;
    owner.reset(0.0f); // Inicia em Z = +6.5 -> distancia ao obstaculo ~17.5m > horizonte

    // Primeiros passos: fora do horizonte -> CHASE e sem deteccao onisciente
    owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    PAW_EXPECT_EQ(owner.state(), paw::OwnerState::Chase);
    PAW_EXPECT_FALSE(owner.hasDetectedObstacle());

    bool enteredAvoid = false;
    bool sawObstacle = false;
    for (int i = 0; i < 200; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        if (owner.state() == paw::OwnerState::Avoid) {
            enteredAvoid = true;
        }
        if (owner.hasDetectedObstacle() && owner.detectedObstacleId() == 8001u) {
            sawObstacle = true;
        }
    }

    PAW_EXPECT_TRUE(enteredAvoid);
    PAW_EXPECT_TRUE(sawObstacle);
    PAW_EXPECT_EQ(owner.collisionCount(), 0);
}

PAW_TEST(OwnerAI_SelectsViableSafeLane) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    // Bloqueia faixa -1 e faixa 0; apenas faixa +1 esta livre
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            8002u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, -1, -4.0f
        )
    ));
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            8003u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, -4.0f
        )
    ));

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(paw::config::laneToWorldX(1), 0.0f, -15.0f));

    paw::OwnerAI owner;
    owner.reset(0.0f); // Z = +6.5, faixa 0

    bool reachedRightLane = false;
    for (int i = 0; i < 120; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        if (owner.currentLane() == 1) {
            reachedRightLane = true;
        }
    }

    PAW_EXPECT_TRUE(reachedRightLane);
    PAW_EXPECT_EQ(owner.collisionCount(), 0);
    PAW_EXPECT_TRUE(owner.position().z < -5.0f);
}

PAW_TEST(OwnerAI_AntiOscillationLimitsLaneChanges) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    paw::OwnerAI owner;
    owner.reset(player.position().z);

    // 1. Pista limpa com cachorro fixo na faixa 0 -> zero oscilacao
    for (int i = 0; i < 180; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    }
    PAW_EXPECT_EQ(owner.laneChangeCount(), 0);

    // 2. Jogador muda rapidamente esquerda/centro/esquerda em 1s -> histerese limita oscilacao excessiva
    for (int i = 0; i < 60; ++i) {
        if (i == 0) player.moveLeft();
        if (i == 10) player.moveRight();
        if (i == 20) player.moveLeft();
        if (i == 30) player.moveRight();
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    }
    PAW_EXPECT_TRUE(owner.laneChangeCount() <= 4);
}

PAW_TEST(OwnerAI_AvoidsHighBlockingObstacle) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            8004u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -3.5f
        )
    ));

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -15.0f));

    paw::OwnerAI owner;
    owner.reset(0.0f);

    bool avoided = false;
    bool returnedToChase = false;
    for (int i = 0; i < 160; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        if (owner.state() == paw::OwnerState::Avoid) {
            avoided = true;
        }
        if (avoided && owner.position().z < -6.0f && owner.state() == paw::OwnerState::Chase) {
            returnedToChase = true;
        }
    }

    PAW_EXPECT_TRUE(avoided);
    PAW_EXPECT_TRUE(returnedToChase);
    PAW_EXPECT_EQ(owner.collisionCount(), 0);
}

PAW_TEST(OwnerAI_RecognizesAndAvoidsNarrowPassageByGeometry) {
    paw::Game game("");
    game.init(8101u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Passagem exclusiva na faixa 0 em Z = -6.0: cachorro passa reto (0.65m < 0.82m),
    // tutora (1.72m) reconhece geometricamente e desvia sem colidir.
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            8005u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -6.0f
        )
    ));

    bool ownerDetectedNarrow = false;
    bool ownerAvoided = false;
    bool ownerChangedLane = false;

    for (int i = 0; i < 160; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.owner().hasDetectedObstacle() &&
            game.owner().detectedObstacleType() == paw::ObstacleType::NarrowPassage) {
            ownerDetectedNarrow = true;
        }
        if (game.owner().state() == paw::OwnerState::Avoid) {
            ownerAvoided = true;
        }
        if (game.owner().currentLane() != 0) {
            ownerChangedLane = true;
        }
    }

    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.totalCollisions(), 0); // Cachorro passou reto ileso
    PAW_EXPECT_TRUE(ownerDetectedNarrow);
    PAW_EXPECT_TRUE(ownerAvoided);
    PAW_EXPECT_TRUE(ownerChangedLane);
    PAW_EXPECT_EQ(game.owner().collisionCount(), 0);
    PAW_EXPECT_TRUE(game.owner().position().z < -8.0f);
}

PAW_TEST(OwnerAI_TransitionsToApproachWhenPlayerSlows) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    paw::OwnerAI owner;
    owner.reset(player.position().z);

    const float distBefore = owner.position().z - player.position().z;
    player.applyMinorCollision(); // -40% por 1.0s

    bool sawApproach = false;
    float maxOwnerSpeed = 0.0f;
    for (int i = 0; i < 60; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        const bool captured = owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
        PAW_EXPECT_FALSE(captured); // 1a colisao leve em d=6.5m nao deve causar captura inevitavel
        if (owner.state() == paw::OwnerState::Approach) {
            sawApproach = true;
        }
        if (owner.longitudinalSpeed() > maxOwnerSpeed) {
            maxOwnerSpeed = owner.longitudinalSpeed();
        }
    }

    const float distAfter = owner.position().z - player.position().z;
    PAW_EXPECT_TRUE(sawApproach);
    PAW_EXPECT_TRUE(maxOwnerSpeed > paw::config::kPlayerInitialSpeed + 0.5f);
    PAW_EXPECT_TRUE(distAfter < distBefore - 2.0f);
    PAW_EXPECT_TRUE(distAfter > paw::config::kCaptureDistance);
}

PAW_TEST(OwnerAI_PhysicalCollisionEntersRecoverWithoutPlayerGameOver) {
    paw::Game game("");
    game.init(8102u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Cercar as 3 faixas com NARROW_PASSAGE imediatamente a frente da tutora (Z = +3.5):
    // cachorro ja esta em Z=0 (a frente) e nunca toca nos portoes; tutora (Z=+6.5) colide fisicamente.
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            8006u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, -1, 3.5f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            8007u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, 3.5f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            8008u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 1, 3.5f
        )
    ));

    bool enteredRecover = false;
    float minSpeedDuringRecover = 999.0f;

    for (int i = 0; i < 60; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.owner().state() == paw::OwnerState::Recover) {
            enteredRecover = true;
            if (game.owner().longitudinalSpeed() < minSpeedDuringRecover) {
                minSpeedDuringRecover = game.owner().longitudinalSpeed();
            }
        }
    }

    PAW_EXPECT_TRUE(enteredRecover);
    PAW_EXPECT_EQ(game.owner().collisionCount(), 1); // Sem contagem duplicada no mesmo obstaculo
    PAW_EXPECT_TRUE(minSpeedDuringRecover <= game.progressiveBaseSpeed() * paw::config::kOwnerRecoverSpeedScale + 0.25f);
    // Colisao da tutora NUNCA causa Game Over para o jogador
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);
}

PAW_TEST(OwnerAI_RecoversAndResumesChaseOrAvoid) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    // Barreira nas 3 faixas logo a frente da tutora para forcar RECOVER
    for (int lane = -1; lane <= 1; ++lane) {
        PAW_EXPECT_TRUE(world.addManualObstacle(
            paw::World::createCanonicalObstacle(
                static_cast<std::uint64_t>(8010 + lane + 1),
                paw::ObstacleType::HighBlocking,
                paw::ObstacleVisualStyle::HighBarrier,
                lane,
                4.0f
            )
        ));
    }

    paw::Player player;
    player.reset();
    paw::OwnerAI owner;
    owner.reset(player.position().z);

    // Avanca ate entrar em RECOVER
    for (int i = 0; i < 40 && owner.state() != paw::OwnerState::Recover; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    }
    PAW_EXPECT_EQ(owner.state(), paw::OwnerState::Recover);
    PAW_EXPECT_TRUE(owner.recoverTimeRemaining() > 0.5f);

    // Avanca tempo suficiente (> 1.15s = ~75 passos) para concluir recuperacao e retomar CHASE
    for (int i = 0; i < 85; ++i) {
        player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
        owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    }

    PAW_EXPECT_TRUE(owner.state() != paw::OwnerState::Recover);
    PAW_EXPECT_EQ(owner.state(), paw::OwnerState::Chase);
    PAW_EXPECT_NEAR(owner.recoverTimeRemaining(), 0.0f, 1e-6f);
    PAW_EXPECT_TRUE(owner.longitudinalSpeed() > paw::config::kPlayerInitialSpeed * 0.85f);
}

PAW_TEST(OwnerAI_CaptureWithFull3DAlignment) {
    paw::Game game("");
    game.init(8103u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Posiciona tutora bem proxima, alinhada na mesma faixa e com cachorro no chao
    game.mutableOwnerForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, 1.5f),
        paw::config::kPlayerInitialSpeed + 2.0f
    );
    game.mutablePlayerForTest().applyMinorCollision();

    for (int i = 0; i < 30 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::OwnerCapture);
    PAW_EXPECT_EQ(game.owner().state(), paw::OwnerState::Capture);
}

PAW_TEST(OwnerAI_NoCaptureAcrossDifferentLanes) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(paw::config::laneToWorldX(0), 0.0f, -10.0f));

    paw::OwnerAI owner;
    owner.reset(player.position().z);
    // Mesmo Z (dz = 0.2m <= 1.35m), porem na faixa direita (+1 => |dx| = 2.2m > 0.72m)
    owner.setPositionAndSpeedForTest(
        paw::Vec3(paw::config::laneToWorldX(1), 0.0f, -9.8f),
        paw::config::kPlayerInitialSpeed
    );

    PAW_EXPECT_FALSE(owner.isWithinCaptureEnvelope(player));

    // Mesmo avancando 1 passo fixo sem cruzar lateralmente, nao ocorre captura
    player.update(paw::config::kFixedTimeStep, paw::config::kPlayerInitialSpeed, false);
    const bool captured = owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    PAW_EXPECT_FALSE(captured);
    PAW_EXPECT_TRUE(owner.state() != paw::OwnerState::Capture);
}

PAW_TEST(OwnerAI_NoCaptureWithSufficientVerticalSeparation) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    // Jogador no alto do salto (Y = 1.50m > kCaptureHeightTolerance = 0.95m)
    player.setPositionForTest(paw::Vec3(0.0f, 1.50f, -10.0f));

    paw::OwnerAI owner;
    owner.reset(player.position().z);
    // Mesma faixa (dx = 0) e Z praticamente coincidente (dz = 0.3m)
    owner.setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, -9.7f),
        paw::config::kPlayerInitialSpeed
    );

    PAW_EXPECT_FALSE(owner.isWithinCaptureEnvelope(player));

    // Enquanto permanecer acima de kCaptureHeightTolerance nao ha captura
    const bool captured = owner.update(paw::config::kFixedTimeStep, player, world, paw::config::kPlayerInitialSpeed);
    PAW_EXPECT_FALSE(captured);
    PAW_EXPECT_TRUE(owner.state() != paw::OwnerState::Capture);
}

PAW_TEST(OwnerAI_NoTeleportationPerStep) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    // Obstaculo para acionar tambem AVOID durante o monitoramento passo a passo
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            8020u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, -14.0f
        )
    ));

    paw::Player player;
    player.reset();
    player.addEnergy(paw::config::kEnergyMax);
    player.activateMischiefMode();

    paw::OwnerAI owner;
    owner.reset(player.position().z);

    const float dt = paw::config::kFixedTimeStep;
    const float maxStepZ = paw::config::kOwnerAbsoluteMaxSpeed * dt + 1e-3f;
    // Pico da derivada de smoothstep(t) e 1.5x a velocidade media de troca de faixa
    const float maxStepX = paw::config::kOwnerLaneSwitchSpeed * 1.55f * dt + 1e-3f;

    for (int i = 0; i < 360; ++i) {
        const paw::Vec3 prevOwnerPos = owner.position();
        player.update(dt, paw::config::kPlayerMaxBaseSpeed, false);
        owner.update(dt, player, world, paw::config::kPlayerMaxBaseSpeed);
        world.update(player.position().z, owner.position().z, 1.0f);

        const float dz = std::fabs(owner.position().z - prevOwnerPos.z);
        const float dx = std::fabs(owner.position().x - prevOwnerPos.x);
        PAW_EXPECT_TRUE(dz <= maxStepZ);
        PAW_EXPECT_TRUE(dx <= maxStepX);
    }
}

PAW_TEST(OwnerAI_ExcessiveDistanceGradualCatchupWithoutTeleport) {
    paw::World world;
    world.init();
    world.clearAllGameplayEntities();

    paw::Player player;
    player.reset();
    player.setPositionForTest(paw::Vec3(0.0f, 0.0f, -45.0f));

    paw::OwnerAI owner;
    owner.reset(0.0f);
    owner.setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, 0.0f), paw::config::kPlayerInitialSpeed);

    const float initialGap = owner.position().z - player.position().z; // 45.0m
    const float dt = paw::config::kFixedTimeStep;
    const float maxStepZ = paw::config::kOwnerAbsoluteMaxSpeed * dt + 1e-3f;

    // 4 segundos de corrida limpa: tutora acelera gradualmente e encurta a distancia sem teletransporte
    for (int i = 0; i < 240; ++i) {
        const float prevZ = owner.position().z;
        player.update(dt, paw::config::kPlayerInitialSpeed, false);
        owner.update(dt, player, world, paw::config::kPlayerInitialSpeed);
        PAW_EXPECT_TRUE(std::fabs(owner.position().z - prevZ) <= maxStepZ);
        PAW_EXPECT_TRUE(owner.longitudinalSpeed() <= paw::config::kOwnerAbsoluteMaxSpeed + 1e-4f);
    }

    const float finalGap = owner.position().z - player.position().z;
    PAW_EXPECT_TRUE(finalGap < initialGap - 10.0f);
    PAW_EXPECT_TRUE(finalGap > 15.0f); // Nao teletransportou instantaneamente para perto do jogador
}

PAW_TEST(OwnerAI_ApproachesIntoCameraViewOnWeakCollisionAndRecedesAfterRecovery) {
    paw::Game game("");
    game.init(8150u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Posiciona a tutora mais distante (10m atras, fora da camera) e insere um cone leve
    game.mutableOwnerForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, 10.0f),
        paw::config::kOwnerInitialSpeed
    );
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            8151u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.0f
        )
    ));

    bool ownerEnteredVisibleFrustum = false;
    bool stayedVisibleAtMidVulnerability = false;
    const float maxStepZ = paw::config::kOwnerAbsoluteMaxSpeed * paw::config::kFixedTimeStep + 1e-3f;

    // 3.5 segundos apos inicio: apos a colisao leve, tutora se aproxima sem teletransporte
    // e aparece claramente a frente da lente da camera 3a pessoa, sem capturar injustamente
    for (int step = 0; step < 210; ++step) {
        const float prevOwnerZ = game.owner().position().z;
        game.fixedUpdate(paw::config::kFixedTimeStep);
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_TRUE(std::fabs(game.owner().position().z - prevOwnerZ) <= maxStepZ);

        // Verifica projecao geometrica real dentro do frustum vertical da camera 3a pessoa
        const paw::Vec3& eye = game.camera().position();
        const paw::Vec3& ownerPos = game.owner().position();
        const float distFromEye = eye.z - ownerPos.z;
        if (distFromEye > 2.2f && game.chaseDistance() <= 3.10f) {
            ownerEnteredVisibleFrustum = true;
            if (step >= 150) {
                stayedVisibleAtMidVulnerability = true;
            }
        }
        PAW_EXPECT_TRUE(game.chaseDistance() > paw::config::kCaptureDistance);
    }

    PAW_EXPECT_TRUE(ownerEnteredVisibleFrustum);
    PAW_EXPECT_TRUE(stayedVisibleAtMidVulnerability);

    // Avanca mais 6 segundos: vulnerabilidade de 5s expira e tutora volta a afastar-se gradualmente
    for (int step = 0; step < 360; ++step) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    }
    PAW_EXPECT_FALSE(game.player().isVulnerable());
    PAW_EXPECT_EQ(game.owner().state(), paw::OwnerState::Chase);
    PAW_EXPECT_TRUE(game.chaseDistance() > 3.5f);
}
