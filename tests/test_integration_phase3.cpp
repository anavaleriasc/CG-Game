#include "TestFramework.h"

#include <cmath>
#include <cstdio>

#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/HighScore.h"

namespace {

int nextSafeLaneAhead(const paw::Game& game) {
    const float playerZ = game.player().position().z;
    const paw::World& world = game.world();
    float bestDist = 1e9f;
    int bestSafeLane = game.player().targetLane();

    for (int s = 0; s < world.segmentCount(); ++s) {
        const paw::Segment& seg = world.segmentAtOrder(s);
        if (!seg.hasGameplayRows) {
            continue;
        }
        for (int r = 0; r < paw::config::kObstacleRowsPerSegment; ++r) {
            const float rowZ = seg.zBack - seg.length() * (r == 0 ? 0.25f : 0.75f);
            const float distAhead = playerZ - rowZ;
            if (distAhead >= -1.2f && distAhead < bestDist) {
                bestDist = distAhead;
                bestSafeLane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
            }
        }
    }
    return bestSafeLane;
}

void steerPlayerToSafeLane(paw::Game& game) {
    const int desired = nextSafeLaneAhead(game);
    if (game.player().targetLane() < desired) {
        game.movePlayerRight();
    } else if (game.player().targetLane() > desired) {
        game.movePlayerLeft();
    }
}

} // namespace

PAW_TEST(IntegrationPhase3_FullStateFlowMenuPlayingPausedGameOverMenu) {
    paw::Game game("");
    game.init(9301u);

    // 1. Inicia obrigatoriamente em Menu e ignora simulacao/controles de corrida
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);
    PAW_EXPECT_FALSE(game.showMenuInstructions());
    PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
    PAW_EXPECT_FALSE(game.movePlayerLeft());

    // Navegacao do Menu principal (5 opcoes na expansao final: Jogar, Instrucoes, Recordes, Conquistas, Sair)
    game.menuMoveSelection(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 1);
    game.toggleMenuInstructions();
    PAW_EXPECT_TRUE(game.showMenuInstructions());
    game.toggleMenuInstructions();
    PAW_EXPECT_FALSE(game.showMenuInstructions());
    game.menuMoveSelection(4); // 1 + 4 = 5 % 5 = 0
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);

    // 2. Menu -> Playing
    game.startGame();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_FALSE(game.showMenuInstructions());
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 1);
    PAW_EXPECT_TRUE(game.distanceTraveled() > 0.0f);

    // 3. Playing -> Paused -> Playing
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);
    PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

    // 4. Playing -> GameOver
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            9001u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0,
            game.player().position().z - 2.0f
        )
    ));
    for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);

    // 5. GameOver -> Playing (reinicio) -> Menu
    game.reset();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    game.returnToMenu();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.score(), 0);
}

PAW_TEST(IntegrationPhase3_ScoreFrozenAfterDefeat) {
    paw::Game game("");
    game.init(9302u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Corre alguns passos para acumular pontuacao > 0 antes da derrota
    for (int i = 0; i < 120; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.score() >= 10);

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            9002u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0,
            game.player().position().z - 2.5f
        )
    ));
    for (int i = 0; i < 60 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);

    const int frozenScore = game.score();
    const float frozenDist = game.distanceTraveled();
    const int frozenBiscuits = game.biscuitsCollected();
    const float frozenPlayerZ = game.player().position().z;
    const float frozenOwnerZ = game.owner().position().z;

    for (int i = 0; i < 60; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.score(), frozenScore);
    PAW_EXPECT_NEAR(game.distanceTraveled(), frozenDist, 1e-6f);
    PAW_EXPECT_EQ(game.biscuitsCollected(), frozenBiscuits);
    PAW_EXPECT_NEAR(game.player().position().z, frozenPlayerZ, 1e-6f);
    PAW_EXPECT_NEAR(game.owner().position().z, frozenOwnerZ, 1e-6f);
}

PAW_TEST(IntegrationPhase3_AllThreeDefeatReasonsAndNewRecordPersistence) {
    const std::string hsPath = "build/test_phase3_hs_tmp.dat";
    std::remove(hsPath.c_str());

    // 1. MajorCollision com novo recorde salvo em disco imediatamente
    {
        paw::Game game(hsPath);
        game.init(9303u);
        game.startGame();
        game.mutableWorldForTest().clearAllGameplayEntities();

        for (int i = 0; i < 120; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                9010u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0,
                game.player().position().z - 2.0f
            )
        ));
        for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
        PAW_EXPECT_TRUE(game.isNewRecord());
        PAW_EXPECT_TRUE(game.highScore() >= 15);
    }

    // Verifica que o recorde foi persistido em disco automaticamente no GameOver
    paw::HighScore verifier(hsPath);
    const int savedBest = verifier.load();
    PAW_EXPECT_TRUE(savedBest >= 15);

    // 2. RepeatedMinorCollision com pontuacao menor -> isNewRecord == false e recorde preservado
    {
        paw::Game game(hsPath);
        game.init(9304u);
        game.startGame();
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(9011u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(9012u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -5.0f)
        ));
        for (int i = 0; i < 80 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::RepeatedMinorCollision);
        PAW_EXPECT_FALSE(game.isNewRecord());
        PAW_EXPECT_EQ(game.highScore(), savedBest);
    }

    // 3. OwnerCapture registrado corretamente
    {
        paw::Game game(hsPath);
        game.init(9305u);
        game.startGame();
        game.mutableWorldForTest().clearAllGameplayEntities();

        game.mutableOwnerForTest().setPositionAndSpeedForTest(
            paw::Vec3(0.0f, 0.0f, 1.4f),
            paw::config::kPlayerInitialSpeed + 2.0f
        );
        game.mutablePlayerForTest().applyMinorCollision();
        for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::OwnerCapture);
    }

    std::remove(hsPath.c_str());
}

PAW_TEST(IntegrationPhase3_CompleteResetClearsAllPhase3States) {
    paw::Game game("");
    game.init(9306u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Popula estados: energia, biscoito, vulnerabilidade e captura
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(9100u, 0, 0.36f, -1.5f)
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(9101u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.5f)
    ));
    game.mutableOwnerForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, 1.5f),
        paw::config::kPlayerInitialSpeed + 1.5f
    );

    for (int i = 0; i < 120 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);

    game.reset();
    const paw::DebugHudSnapshot snap = game.hudSnapshot();
    PAW_EXPECT_EQ(snap.gameState, paw::GameState::Playing);
    PAW_EXPECT_EQ(snap.gameOverReason, paw::GameOverReason::None);
    PAW_EXPECT_FALSE(snap.isNewRecord);
    PAW_EXPECT_EQ(snap.score, 0);
    PAW_EXPECT_EQ(snap.biscuitsCollected, 0);
    PAW_EXPECT_EQ(snap.totalCollisions, 0);
    PAW_EXPECT_FALSE(snap.playerVulnerable);
    PAW_EXPECT_FALSE(snap.playerRecovering);
    PAW_EXPECT_NEAR(snap.vulnerabilityTimeRemaining, 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(snap.penaltyTimeRemaining, 0.0f, 1e-6f);
    PAW_EXPECT_EQ(snap.ownerState, paw::OwnerState::Chase);
    PAW_EXPECT_NEAR(snap.chaseDistance, paw::config::kInitialChaseDistance, 1e-4f);
    PAW_EXPECT_EQ(game.owner().collisionCount(), 0);
    PAW_EXPECT_EQ(game.owner().laneChangeCount(), 0);
    PAW_EXPECT_FALSE(snap.ownerOutsideActiveWorld);
}

PAW_TEST(IntegrationPhase3_EquivalenceAcross30_60_120FPSWithOwnerAI) {
    struct RunSummary {
        float playerZ;
        float ownerZ;
        float chaseDist;
        int score;
        int biscuits;
        paw::GameState finalState;
    };

    auto runAtDt = [](float frameDt) -> RunSummary {
        paw::Game g("");
        g.init(20261208u);
        g.startGame();

        const float duration = 6.0f;
        float elapsed = 0.0f;
        while (elapsed + 1e-6f < duration && g.state() == paw::GameState::Playing) {
            steerPlayerToSafeLane(g);
            const float dt = (elapsed + frameDt <= duration) ? frameDt : (duration - elapsed);
            g.advanceFrame(dt);
            elapsed += dt;
        }

        RunSummary out;
        out.playerZ = g.player().position().z;
        out.ownerZ = g.owner().position().z;
        out.chaseDist = g.chaseDistance();
        out.score = g.score();
        out.biscuits = g.biscuitsCollected();
        out.finalState = g.state();
        return out;
    };

    const RunSummary r30 = runAtDt(1.0f / 30.0f);
    const RunSummary r60 = runAtDt(1.0f / 60.0f);
    const RunSummary r120 = runAtDt(1.0f / 120.0f);

    PAW_EXPECT_EQ(r30.finalState, paw::GameState::Playing);
    PAW_EXPECT_EQ(r60.finalState, paw::GameState::Playing);
    PAW_EXPECT_EQ(r120.finalState, paw::GameState::Playing);

    const float posTol = paw::config::kPlayerMaxBaseSpeed * paw::config::kFixedTimeStep * 2.5f;
    PAW_EXPECT_NEAR(r30.playerZ, r60.playerZ, posTol);
    PAW_EXPECT_NEAR(r120.playerZ, r60.playerZ, posTol);
    PAW_EXPECT_NEAR(r30.ownerZ, r60.ownerZ, posTol * 1.5f);
    PAW_EXPECT_NEAR(r120.ownerZ, r60.ownerZ, posTol * 1.5f);
    PAW_EXPECT_NEAR(r30.chaseDist, r60.chaseDist, 0.75f);
    PAW_EXPECT_NEAR(r120.chaseDist, r60.chaseDist, 0.75f);
    PAW_EXPECT_TRUE(std::abs(r30.score - r60.score) <= 2);
    PAW_EXPECT_TRUE(std::abs(r120.score - r60.score) <= 2);
}

PAW_TEST(IntegrationPhase3_SafeWorldRecyclingWithBothPlayerAndOwner) {
    paw::Game game("");
    game.init(9307u);
    game.startGame();

    // 90 segundos (5.400 passos fixos) com Player seguindo rota segura e OwnerAI autonoma
    for (int step = 0; step < 5400; ++step) {
        steerPlayerToSafeLane(game);
        game.fixedUpdate(paw::config::kFixedTimeStep);

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.world().segmentCount(), paw::config::kSegmentCount);
        PAW_EXPECT_TRUE(game.world().isZCovered(game.player().position().z));
        PAW_EXPECT_TRUE(game.world().isZCovered(game.owner().position().z));
        PAW_EXPECT_FALSE(game.world().ownerOutsideActiveWorld());
    }

    PAW_EXPECT_TRUE(game.world().recycledCount() >= 40);
    PAW_EXPECT_TRUE(game.owner().laneChangeCount() > 0);
}

PAW_TEST(IntegrationPhase3_ProlongedMultiSeedStability) {
    const std::uint32_t seeds[3] = {101u, 20261208u, 998877u};

    for (int s = 0; s < 3; ++s) {
        paw::Game game("");
        game.init(seeds[s]);
        game.startGame();

        bool ownerSawAvoid = false;
        for (int step = 0; step < 3600; ++step) { // 60 segundos por semente
            steerPlayerToSafeLane(game);
            if (game.player().isMischiefReady()) {
                game.activateMischiefMode();
            }
            game.fixedUpdate(paw::config::kFixedTimeStep);

            PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
            if (game.owner().state() == paw::OwnerState::Avoid) {
                ownerSawAvoid = true;
            }
            if ((step % 300) == 0) {
                PAW_EXPECT_TRUE(paw::isFiniteFloat(game.player().position().z));
                PAW_EXPECT_TRUE(paw::isFiniteFloat(game.owner().position().z));
                PAW_EXPECT_EQ(game.world().segmentCount(), paw::config::kSegmentCount);
                PAW_EXPECT_TRUE(
                    game.world().activeObstacleCount() <=
                    paw::config::kSegmentCount * paw::config::kMaxObstaclesPerSegment
                );
                PAW_EXPECT_FALSE(game.world().ownerOutsideActiveWorld());
            }
        }

        PAW_EXPECT_TRUE(ownerSawAvoid);
        PAW_EXPECT_TRUE(game.distanceTraveled() > 450.0f);
        PAW_EXPECT_TRUE(game.world().recycledCount() >= 25);
    }
}

PAW_TEST(IntegrationPhase3_CleanRunnerSurvivesProlongedChase) {
    paw::Game game("");
    game.init(9308u);
    game.startGame();

    float minChaseDistance = 999.0f;
    for (int step = 0; step < 5400; ++step) { // 90 segundos de fuga limpa
        steerPlayerToSafeLane(game);
        game.fixedUpdate(paw::config::kFixedTimeStep);

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
        if (game.chaseDistance() < minChaseDistance) {
            minChaseDistance = game.chaseDistance();
        }
    }

    // Jogador em rota segura jamais e capturado injustamente
    PAW_EXPECT_TRUE(minChaseDistance > paw::config::kCaptureDistance + 0.5f);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);
}

PAW_TEST(IntegrationPhase3_SingleMinorCollisionAllowsEscape) {
    // Testa tanto no inicio (8 m/s) quanto em ritmo intermediario (~12 m/s)
    const int warmupSteps[2] = {0, 1800};
    for (int c = 0; c < 2; ++c) {
        paw::Game game("");
        game.init(static_cast<std::uint32_t>(9310 + c));
        game.startGame();

        if (warmupSteps[c] > 0) {
            // Simula ~30s de corrida limpa seguindo rota segura para elevar velocidade progressiva (~12 m/s)
            for (int i = 0; i < warmupSteps[c]; ++i) {
                steerPlayerToSafeLane(game);
                game.fixedUpdate(paw::config::kFixedTimeStep);
            }
            PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
            PAW_EXPECT_TRUE(game.progressiveBaseSpeed() > 11.0f);
        }

        // Limpa trecho a frente para isolar exatamente uma unica colisao leve e a reacao da OwnerAI
        game.mutableWorldForTest().clearAllGameplayEntities();
        // Aguarda breve estabilizacao lateral (0.5s) para que cachorro e tutora estejam alinhados
        for (int i = 0; i < 30; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        const int lane = game.player().currentLane();
        const float gapBefore = game.chaseDistance();
        const float obsZ = game.player().position().z - 2.5f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                static_cast<std::uint64_t>(9400 + c),
                paw::ObstacleType::LowJumpable,
                paw::ObstacleVisualStyle::Cone,
                lane,
                obsZ
            )
        ));

        bool sawApproach = false;
        float minGapDuringStumble = gapBefore;

        // 4 segundos apos o obstaculo: tutora se aproxima (gera tensao), mas jogador consegue escapar
        for (int i = 0; i < 240; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
            PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
            if (game.owner().state() == paw::OwnerState::Approach) {
                sawApproach = true;
            }
            if (game.chaseDistance() < minGapDuringStumble) {
                minGapDuringStumble = game.chaseDistance();
            }
            // Apos a colisao unica, limpa eventuais segmentos recem-reciclados para isolar o teste
            if (game.totalCollisions() >= 1 && game.world().activeObstacleCount() > 1) {
                game.mutableWorldForTest().clearAllGameplayEntities();
            }
        }

        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(sawApproach);
        PAW_EXPECT_TRUE(minGapDuringStumble < gapBefore - 1.5f);
        PAW_EXPECT_TRUE(minGapDuringStumble > paw::config::kCaptureDistance);
    }
}

PAW_TEST(IntegrationPhase3_RepeatedMischiefModeActivationsWithOwnerAI) {
    paw::Game game("");
    game.init(9320u);
    game.startGame();

    int activations = 0;
    float maxChaseGap = 0.0f;
    const float maxStepZ = paw::config::kOwnerAbsoluteMaxSpeed * paw::config::kFixedTimeStep + 1e-3f;

    // 60 segundos com multiplas ativacoes do Modo Travessura
    for (int step = 0; step < 3600; ++step) {
        steerPlayerToSafeLane(game);

        // Garante recarga regular para exercitar >= 3 ativacoes do Modo Travessura
        if (!game.player().isMischiefActive() && (step % 720) == 60) {
            game.mutablePlayerForTest().addEnergy(paw::config::kEnergyMax);
        }
        if (game.player().isMischiefReady()) {
            if (game.activateMischiefMode()) {
                ++activations;
            }
        }

        const float prevOwnerZ = game.owner().position().z;
        game.fixedUpdate(paw::config::kFixedTimeStep);

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_FALSE(game.world().ownerOutsideActiveWorld());
        PAW_EXPECT_TRUE(std::fabs(game.owner().position().z - prevOwnerZ) <= maxStepZ);

        if (game.chaseDistance() > maxChaseGap) {
            maxChaseGap = game.chaseDistance();
        }
    }

    PAW_EXPECT_TRUE(activations >= 4);
    // Modo Travessura abriu distancia, e politica gradual da OwnerAI impediu afastamento excessivo do pool
    PAW_EXPECT_TRUE(maxChaseGap > paw::config::kInitialChaseDistance + 6.0f);
    PAW_EXPECT_TRUE(maxChaseGap < 65.0f);
}

PAW_TEST(IntegrationPhase3_GameOverPickupAnimationAdvancesVisuallyWhileGameplayStaysFrozen) {
    paw::Game game("");
    game.init(9340u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Colisao frontal grave aciona GameOver no Modo Fuga
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            9341u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -3.0f
        )
    ));
    for (int i = 0; i < 60 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_TRUE(game.isGameOverCaptureCutsceneActive());

    const int frozenScore = game.score();
    const float frozenPlayerZ = game.player().position().z;
    const float frozenOwnerZ = game.owner().position().z;

    bool sawRunApproach = false;
    bool sawScoopCrouch = false;
    bool sawDogLiftedIntoArms = false;

    // Simula 2.2s de frames de apresentacao: 0 passos de gameplay, animacao visual evolui ate o colo
    for (int f = 0; f < 132; ++f) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        const paw::OwnerRenderState ownerVis = game.ownerRenderState();
        const paw::DogRenderState dogVis = game.dogRenderState();

        PAW_EXPECT_TRUE(ownerVis.pickupAnimActive);
        if (ownerVis.approaching && !dogVis.heldByOwner) {
            sawRunApproach = true;
        }
        if (ownerVis.pickupCrouchY > 0.14f && ownerVis.pickupBendDegrees < -35.0f) {
            sawScoopCrouch = true;
        }
        if (dogVis.heldByOwner && dogVis.position.y >= game.player().supportHeight() + 0.80f &&
            ownerVis.pickupArmPitch >= 78.0f && dogVis.heldYawDegrees >= 75.0f) {
            sawDogLiftedIntoArms = true;
        }
    }

    PAW_EXPECT_TRUE(sawRunApproach);
    PAW_EXPECT_TRUE(sawScoopCrouch);
    PAW_EXPECT_TRUE(sawDogLiftedIntoArms);

    // Estado logico permanece 100% congelado
    PAW_EXPECT_EQ(game.score(), frozenScore);
    PAW_EXPECT_NEAR(game.player().position().z, frozenPlayerZ, 1e-6f);
    PAW_EXPECT_NEAR(game.owner().position().z, frozenOwnerZ, 1e-6f);

    // Reset limpa completamente o relogio e os flags da animacao
    game.reset();
    PAW_EXPECT_NEAR(game.gameOverAnimTime(), 0.0f, 1e-6f);
    PAW_EXPECT_FALSE(game.dogRenderState().heldByOwner);
    PAW_EXPECT_FALSE(game.ownerRenderState().pickupAnimActive);

    // Mesma animacao de pegada e camera no Modo Resgate (Vitoria ao capturar o cachorro com [F])
    game.startGameWithSeed(paw::GameMode::Rescue, 9342u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    for (int i = 0; i < 6; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, game.player().position().z - 1.15f),
        paw::config::kDogInitialSpeed
    );
    PAW_EXPECT_TRUE(game.attemptManualCapture());
    PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
    PAW_EXPECT_TRUE(game.isCapturePickupCutsceneActive());

    const float frozenRescueTime = game.matchElapsedTime();
    const float frozenOwnerRescueZ = game.player().position().z;
    const float frozenDogRescueZ = game.dogAI().position().z;
    bool rescueSawScoop = false;
    bool rescueSawHeld = false;

    for (int f = 0; f < 132; ++f) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        const paw::OwnerRenderState ownerVis = game.ownerRenderState();
        const paw::DogRenderState dogVis = game.dogRenderState();
        PAW_EXPECT_TRUE(ownerVis.pickupAnimActive);
        if (ownerVis.pickupCrouchY > 0.14f && ownerVis.pickupBendDegrees < -35.0f) {
            rescueSawScoop = true;
        }
        if (dogVis.heldByOwner && dogVis.position.y >= 0.80f && ownerVis.pickupArmPitch >= 78.0f) {
            rescueSawHeld = true;
        }
    }

    PAW_EXPECT_TRUE(rescueSawScoop);
    PAW_EXPECT_TRUE(rescueSawHeld);
    PAW_EXPECT_NEAR(game.matchElapsedTime(), frozenRescueTime, 1e-6f);
    PAW_EXPECT_NEAR(game.player().position().z, frozenOwnerRescueZ, 1e-6f);
    PAW_EXPECT_NEAR(game.dogAI().position().z, frozenDogRescueZ, 1e-6f);
}

PAW_TEST(IntegrationPhase3_RescueGameOverCutscenesCollisionAndDogEscaped) {
    paw::Game game("");
    game.init(9345u);

    // 1. Modo Resgate — Game Over por colisao grave: tombo sentado + estrelas de tontura + Poodle fugindo
    game.startGameWithSeed(paw::GameMode::Rescue, 9345u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            93451u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -3.0f, paw::GameMode::Rescue
        )
    ));
    for (int i = 0; i < 60 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
    PAW_EXPECT_TRUE(game.isRescueGameOverCutsceneActive());
    PAW_EXPECT_TRUE(game.isEndCutsceneActive());
    PAW_EXPECT_TRUE(game.hudSnapshot().gameOverCaptureCutsceneActive);

    const float frozenTime = game.matchElapsedTime();
    const float frozenOwnerZ = game.player().position().z;
    const float frozenDogZ = game.dogAI().position().z;

    bool sawTumbleHop = false;
    bool sawSeatedDizzy = false;
    bool sawDogRunningAwayVisually = false;

    for (int f = 0; f < 120; ++f) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        const paw::OwnerRenderState ownerVis = game.ownerRenderState();
        const paw::DogRenderState dogVis = game.dogRenderState();
        PAW_EXPECT_TRUE(ownerVis.defeatAnimActive);
        PAW_EXPECT_TRUE(ownerVis.defeatSeated);

        if (ownerVis.position.y > game.player().supportHeight() + 0.08f) {
            sawTumbleHop = true;
        }
        if (ownerVis.defeatSitBlend >= 0.99f && ownerVis.dizzyActive && ownerVis.defeatArmPitch >= 120.0f) {
            sawSeatedDizzy = true;
        }
        if (dogVis.position.z < frozenDogZ - 4.0f && dogVis.escaping) {
            sawDogRunningAwayVisually = true;
        }
    }

    PAW_EXPECT_TRUE(sawTumbleHop);
    PAW_EXPECT_TRUE(sawSeatedDizzy);
    PAW_EXPECT_TRUE(sawDogRunningAwayVisually);
    PAW_EXPECT_NEAR(game.matchElapsedTime(), frozenTime, 1e-6f);
    PAW_EXPECT_NEAR(game.player().position().z, frozenOwnerZ, 1e-6f);
    PAW_EXPECT_NEAR(game.dogAI().position().z, frozenDogZ, 1e-6f);

    // 2. Modo Resgate — Game Over por DogEscaped (> 40m): postura ofegante + gesto frustrado
    game.startGameWithSeed(paw::GameMode::Rescue, 9346u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, game.player().position().z - (paw::config::kRescueMaxEscapeDistance + 2.0f)),
        paw::config::kDogInitialSpeed
    );
    game.fixedUpdate(paw::config::kFixedTimeStep);
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::DogEscaped);
    PAW_EXPECT_TRUE(game.isRescueGameOverCutsceneActive());

    bool sawExasperatedArmsUp = false;
    bool sawSlumpedHeadShake = false;
    for (int f = 0; f < 120; ++f) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        const paw::OwnerRenderState ownerVis = game.ownerRenderState();
        PAW_EXPECT_TRUE(ownerVis.defeatAnimActive);
        PAW_EXPECT_FALSE(ownerVis.defeatSeated);
        PAW_EXPECT_FALSE(ownerVis.dizzyActive);

        if (ownerVis.defeatArmPitch > 100.0f) {
            sawExasperatedArmsUp = true;
        }
        if (f > 90 && ownerVis.defeatBendDegrees < -15.0f && std::fabs(ownerVis.defeatHeadYaw) > 1.0f) {
            sawSlumpedHeadShake = true;
        }
    }

    PAW_EXPECT_TRUE(sawExasperatedArmsUp);
    PAW_EXPECT_TRUE(sawSlumpedHeadShake);

    game.reset();
    PAW_EXPECT_FALSE(game.ownerRenderState().defeatAnimActive);
    PAW_EXPECT_FALSE(game.ownerRenderState().dizzyActive);
    PAW_EXPECT_NEAR(game.gameOverAnimTime(), 0.0f, 1e-6f);
}

PAW_TEST(IntegrationPhase3_IntroCutsceneTimelineBothModesAndSkip) {
    paw::Game game("", "");
    game.init(9401u);

    // 1. Entrada via confirmDogSelection(true) no Modo Fuga entra em IntroCutscene
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);

    game.confirmDogSelection(true);
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    PAW_EXPECT_TRUE(game.isIntroCutsceneActive());
    PAW_EXPECT_TRUE(game.hudSnapshot().introCutsceneActive);
    PAW_EXPECT_NEAR(game.introAnimTime(), 0.0f, 1e-6f);

    // Durante a cutscene de abertura, comandos de gameplay ficam bloqueados
    PAW_EXPECT_FALSE(game.movePlayerLeft());
    PAW_EXPECT_FALSE(game.jumpPlayer());
    PAW_EXPECT_FALSE(game.activateMischiefMode());

    bool sawPhase1Leash = false;
    bool sawPhase2CloseButterfly = false;
    bool sawPhase2DogHop = false;
    bool sawPhase2LeashDetached = false;
    paw::DogRenderState nearEndDog;
    paw::OwnerRenderState nearEndOwner;

    const float dt = 0.025f;
    // 206 * 0.025 = 5.15s (< kIntroCutsceneDuration = 5.20s)
    for (int step = 0; step < 206; ++step) {
        PAW_EXPECT_EQ(game.advanceFrame(dt), 0);
        PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
        PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-6f);
        PAW_EXPECT_NEAR(game.matchElapsedTime(), 0.0f, 1e-6f);
        PAW_EXPECT_EQ(game.score(), 0);

        const float t = game.introAnimTime();
        const paw::DogRenderState dogVis = game.dogRenderState();
        const paw::OwnerRenderState ownerVis = game.ownerRenderState();
        const paw::IntroStimulusRenderState stim = game.introStimulusRenderState();

        if (stim.visible) {
            PAW_EXPECT_TRUE((stim.position - dogVis.position).length() > 0.20f);
        }
        if (t < paw::config::kIntroPhase1WalkEnd && dogVis.leashVisible && ownerVis.leashVisible) {
            sawPhase1Leash = true;
            PAW_EXPECT_TRUE(ownerVis.introWalkAnimActive);
        }
        if (t >= paw::config::kIntroPhase1WalkEnd && t < paw::config::kIntroPhase2AttentionEnd) {
            const float distToDog = (stim.position - dogVis.position).length();
            if (stim.visible && distToDog > 0.25f && distToDog < 1.80f) {
                sawPhase2CloseButterfly = true;
            }
        }
        if (t >= paw::config::kIntroPhase2AttentionEnd && t < paw::config::kIntroPhase2BreakEnd) {
            if (dogVis.position.y > 0.15f) {
                sawPhase2DogHop = true;
            }
            if (!dogVis.leashVisible && !ownerVis.leashVisible) {
                sawPhase2LeashDetached = true;
            }
        }
        if (step == 205) {
            nearEndDog = dogVis;
            nearEndOwner = ownerVis;
        }
    }

    PAW_EXPECT_TRUE(sawPhase1Leash);
    PAW_EXPECT_TRUE(sawPhase2CloseButterfly);
    PAW_EXPECT_TRUE(sawPhase2DogHop);
    PAW_EXPECT_TRUE(sawPhase2LeashDetached);
    PAW_EXPECT_NEAR(nearEndDog.position.x, 0.0f, 0.10f);
    PAW_EXPECT_NEAR(nearEndDog.position.z, 0.0f, 0.25f);
    PAW_EXPECT_NEAR(nearEndOwner.position.x, 0.0f, 0.10f);
    PAW_EXPECT_NEAR(nearEndOwner.position.z, paw::config::kInitialChaseDistance, 0.25f);

    // Completar kIntroCutsceneDuration (5.20s) transita automaticamente para Playing
    PAW_EXPECT_EQ(game.advanceFrame(dt), 0);
    PAW_EXPECT_EQ(game.advanceFrame(dt), 0);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_FALSE(game.isIntroCutsceneActive());
    PAW_EXPECT_TRUE(game.advanceFrame(paw::config::kFixedTimeStep) >= 1);
    PAW_EXPECT_TRUE(game.distanceTraveled() > 0.0f);

    // 2. Modo Resgate com startGameWithIntro + skipIntroCutscene()
    game.startGameWithIntro(paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    PAW_EXPECT_FALSE(game.attemptManualCapture());

    for (int step = 0; step < 206; ++step) {
        PAW_EXPECT_EQ(game.advanceFrame(dt), 0);
        PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    }
    const paw::DogRenderState rescueDogVis = game.dogRenderState();
    const paw::OwnerRenderState rescueOwnerVis = game.ownerRenderState();
    PAW_EXPECT_NEAR(rescueDogVis.position.z, -paw::config::kRescueInitialDistance, 0.35f);
    PAW_EXPECT_NEAR(rescueOwnerVis.position.z, 0.0f, 0.25f);

    game.skipIntroCutscene();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(game.matchElapsedTime(), 0.0f, 1e-6f);

    // skipIntroCutscene fora de IntroCutscene deve ser no-op seguro
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);
    game.skipIntroCutscene();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);
}
