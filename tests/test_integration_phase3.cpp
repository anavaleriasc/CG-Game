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

    // Navegacao do Menu principal (4 opcoes na Fase 3.1: Jogar, Instrucoes, Recordes, Sair)
    game.menuMoveSelection(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 1);
    game.toggleMenuInstructions();
    PAW_EXPECT_TRUE(game.showMenuInstructions());
    game.toggleMenuInstructions();
    PAW_EXPECT_FALSE(game.showMenuInstructions());
    game.menuMoveSelection(3); // 1 + 3 = 4 % 4 = 0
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
