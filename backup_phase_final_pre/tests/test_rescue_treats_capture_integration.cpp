#include "TestFramework.h"

#include <cmath>

#include "core/Game.h"
#include "core/GameConfig.h"

namespace {

int findNextSafeLaneForRescueOwner(const paw::Game& game) {
    const float ownerZ = game.player().position().z;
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
            // Margem traseira de 2.1m cobre o comprimento de carros estacionados (1.6m) + tutora (0.34m)
            const float distAhead = ownerZ - rowZ;
            if (distAhead >= -2.1f && distAhead < bestDist) {
                bestDist = distAhead;
                bestSafeLane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
            }
        }
    }
    return bestSafeLane;
}

void steerRescueOwnerIntelligently(paw::Game& game) {
    const float ownerZ = game.player().position().z;
    const float chaseDist = game.chaseDistance();

    const int safeLane = findNextSafeLaneForRescueOwner(game);
    int desiredLane = safeLane;
    if (chaseDist <= 2.5f) {
        const int dogLane = game.dogAI().targetLane();
        if (std::abs(dogLane - safeLane) <= 1 && std::abs(dogLane - game.player().currentLane()) <= 1) {
            bool dogLaneBlocked = false;
            const paw::World& world = game.world();
            for (int s = 0; s < world.segmentCount(); ++s) {
                const paw::Segment& seg = world.segmentAtOrder(s);
                for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                    const paw::Obstacle& obs = seg.obstacles[o];
                    if (obs.lane == dogLane) {
                        const float frontDist = ownerZ - obs.bounds.max.z;
                        const float rearDist = ownerZ - obs.bounds.min.z;
                        if (rearDist >= -1.0f && frontDist <= 10.0f) {
                            dogLaneBlocked = true;
                            break;
                        }
                    }
                }
                if (dogLaneBlocked) {
                    break;
                }
            }
            if (!dogLaneBlocked) {
                desiredLane = dogLane;
            }
        }
    }

    if (game.player().targetLane() < desiredLane) {
        game.movePlayerRight();
    } else if (game.player().targetLane() > desiredLane) {
        game.movePlayerLeft();
    }
}

} // namespace

PAW_TEST(Rescue_TreatsCollectionCapUsageRangeCooldownNoStackingPauseReset) {
    paw::Game game("");
    game.init(33001u);
    game.startGame(paw::GameMode::Rescue);
    game.mutableWorldForTest().clearAllGameplayEntities();

    // 1. Tentativa sem petiscos falha e nunca deixa inventario negativo
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);
    PAW_EXPECT_FALSE(game.offerTreat());
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);

    // 2. Coleta de 7 biscoitos: coleta unica por item, total = 7, inventario limitado a 5
    for (int i = 0; i < 7; ++i) {
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
            paw::World::createCanonicalBiscuit(static_cast<std::uint64_t>(33100 + i), 0, 0.45f, -2.0f - static_cast<float>(i) * 1.4f)
        ));
    }
    for (int i = 0; i < 120; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.treatsCollectedTotal(), 7);
    PAW_EXPECT_EQ(game.player().treatInventory(), paw::config::kRescueMaxTreats);

    // 3. Utilizacao fora do alcance (> 20m): NAO consome petisco!
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, game.player().position().z - 26.0f),
        paw::config::kDogInitialSpeed
    );
    PAW_EXPECT_FALSE(game.isDogWithinTreatRange());
    PAW_EXPECT_FALSE(game.offerTreat());
    PAW_EXPECT_EQ(game.player().treatInventory(), paw::config::kRescueMaxTreats);
    PAW_EXPECT_EQ(game.treatsUsedTotal(), 0);
    PAW_EXPECT_FALSE(game.dogAI().isAttracted());

    // 4. Utilizacao valida dentro de 20m: consome 1 petisco, inicia ATTRACTED e cooldown de 3s
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, game.player().position().z - 12.0f),
        paw::config::kDogInitialSpeed
    );
    PAW_EXPECT_TRUE(game.isDogWithinTreatRange());
    PAW_EXPECT_TRUE(game.offerTreat());
    PAW_EXPECT_EQ(game.player().treatInventory(), paw::config::kRescueMaxTreats - 1);
    PAW_EXPECT_EQ(game.treatsUsedTotal(), 1);
    PAW_EXPECT_TRUE(game.dogAI().isAttracted());
    PAW_EXPECT_EQ(game.dogAI().state(), paw::DogState::Attracted);
    PAW_EXPECT_NEAR(game.player().treatCooldownRemaining(), paw::config::kRescueTreatCooldown, 1e-4f);

    // 5. Bloqueio de efeitos simultaneos / cooldown
    PAW_EXPECT_FALSE(game.offerTreat());
    PAW_EXPECT_EQ(game.player().treatInventory(), paw::config::kRescueMaxTreats - 1);

    // 6. Pausa congela cooldown e timer de atracao
    game.fixedUpdate(paw::config::kFixedTimeStep);
    const float cdBeforePause = game.player().treatCooldownRemaining();
    const float attractBeforePause = game.dogAI().attractedTimeRemaining();
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);
    PAW_EXPECT_FALSE(game.offerTreat()); // Bloqueado na pausa
    for (int i = 0; i < 60; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
    }
    PAW_EXPECT_NEAR(game.player().treatCooldownRemaining(), cdBeforePause, 1e-6f);
    PAW_EXPECT_NEAR(game.dogAI().attractedTimeRemaining(), attractBeforePause, 1e-6f);

    // 7. Reinicializacao limpa petiscos, cooldown e atracao
    game.reset();
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);
    PAW_EXPECT_EQ(game.treatsCollectedTotal(), 0);
    PAW_EXPECT_EQ(game.treatsUsedTotal(), 0);
    PAW_EXPECT_NEAR(game.player().treatCooldownRemaining(), 0.0f, 1e-6f);
    PAW_EXPECT_FALSE(game.dogAI().isAttracted());
}

PAW_TEST(Rescue_ManualCaptureValidationAndObstacleBlocking) {
    paw::Game game("");
    game.init(33002u);
    game.startGame(paw::GameMode::Rescue);
    game.mutableWorldForTest().clearAllGameplayEntities();

    // 1. Fora de alcance longitudinal -> nao captura
    game.mutableDogAIForTest().setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -3.5f), 7.8f);
    PAW_EXPECT_FALSE(game.canCaptureDogNow());
    PAW_EXPECT_FALSE(game.attemptManualCapture());
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

    // 2. Faixa distinta (|dx| = 2.2m > 0.78m) -> nao captura
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(paw::config::laneToWorldX(1), 0.0f, -0.8f), 7.8f
    );
    PAW_EXPECT_FALSE(game.canCaptureDogNow());
    PAW_EXPECT_FALSE(game.attemptManualCapture());

    // 3. Separacao vertical incompativel (tutora no alto do salto) -> nao captura
    game.mutablePlayerForTest().setPositionForTest(paw::Vec3(0.0f, 1.40f, 0.0f));
    game.mutableDogAIForTest().setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -0.8f), 7.8f);
    PAW_EXPECT_FALSE(game.canCaptureDogNow());
    PAW_EXPECT_FALSE(game.attemptManualCapture());
    game.mutablePlayerForTest().setPositionForTest(paw::Vec3(0.0f, 0.0f, 0.0f));

    // 4. Bloqueio por obstaculo solido entre tutora e cachorro (inclusive portao NARROW_PASSAGE)
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            33201u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -0.7f, paw::GameMode::Rescue
        )
    ));
    game.mutableDogAIForTest().setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -1.3f), 7.8f);
    bool blockedByObs = false;
    PAW_EXPECT_FALSE(game.canCaptureDogNow(&blockedByObs));
    PAW_EXPECT_TRUE(blockedByObs);
    PAW_EXPECT_FALSE(game.attemptManualCapture());

    // Remove obstaculo, testa bloqueio durante recuperacao de tropeco
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().applyCollisionPenalty();
    PAW_EXPECT_FALSE(game.canCaptureDogNow());
    PAW_EXPECT_FALSE(game.attemptManualCapture());

    // 5. Captura valida -> Victory acionada exatamente uma vez e congelamento total apos vitoria
    game.reset();
    game.mutableWorldForTest().clearAllGameplayEntities();
    for (int i = 0; i < 30; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 1.1f),
        7.8f
    );
    PAW_EXPECT_TRUE(game.canCaptureDogNow());
    PAW_EXPECT_TRUE(game.attemptManualCapture());
    PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
    PAW_EXPECT_EQ(game.dogAI().state(), paw::DogState::Caught);

    // Segunda chamada nao dispara vitoria novamente
    PAW_EXPECT_FALSE(game.attemptManualCapture());

    // Temporizadores e distancia congelam apos vitoria
    const float frozenTime = game.matchElapsedTime();
    const float frozenDist = game.distanceTraveled();
    for (int i = 0; i < 60; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_NEAR(game.matchElapsedTime(), frozenTime, 1e-6f);
    PAW_EXPECT_NEAR(game.distanceTraveled(), frozenDist, 1e-6f);
}

PAW_TEST(Rescue_DefeatConditionsDogEscapedAndDeterministicPriority) {
    paw::Game game("");
    game.init(33003u);
    game.startGame(paw::GameMode::Rescue);
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Cachorro ultrapassa 40m -> GameOver com DogEscaped
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, -(paw::config::kRescueMaxEscapeDistance + 1.0f)),
        paw::config::kDogInitialSpeed
    );
    game.fixedUpdate(paw::config::kFixedTimeStep);

    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::DogEscaped);

    // Tentativa de captura posterior a derrota JAMAIS converte derrota em vitoria
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 0.8f),
        0.0f
    );
    PAW_EXPECT_FALSE(game.attemptManualCapture());
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);

    // Tempo e distancia congelam apos derrota
    const float frozenTime = game.matchElapsedTime();
    const float frozenDist = game.distanceTraveled();
    for (int i = 0; i < 30; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
    }
    PAW_EXPECT_NEAR(game.matchElapsedTime(), frozenTime, 1e-6f);
    PAW_EXPECT_NEAR(game.distanceTraveled(), frozenDist, 1e-6f);
}

PAW_TEST(IntegrationPhase31_RealChaseCaptureWithoutTreatsAndWithTreats) {
    // Simulacao REAL de perseguicao (ZERO alteracao artificial de posicao!):
    // Tutora segue rota segura, desvia de obstaculos e pressiona F quando entra no alcance real.
    auto runRealChase = [](bool useTreats, float& outCaptureTime, int& outTreatsUsed) -> bool {
        paw::Game g("");
        g.init(20261208u);
        g.startGame(paw::GameMode::Rescue);

        for (int step = 0; step < 5400 && g.state() == paw::GameState::Playing; ++step) {
            steerRescueOwnerIntelligently(g);

            if (useTreats && g.player().canUseTreat() && g.isDogWithinTreatRange() &&
                !g.dogAI().isAttracted() && g.chaseDistance() > 2.5f) {
                g.offerTreat();
            }

            if (g.canCaptureDogNow()) {
                if (g.attemptManualCapture()) {
                    outCaptureTime = g.matchElapsedTime();
                    outTreatsUsed = g.treatsUsedTotal();
                    return true;
                }
            }

            g.fixedUpdate(paw::config::kFixedTimeStep);
            if (g.state() == paw::GameState::Playing) {
                if (g.chaseDistance() < paw::config::kRescueMinChaseDistance - 1e-4f) {
                    return false; // Violacao: tutora ultrapassou o cachorro
                }
            }
        }
        return false;
    };

    float timeNoTreats = 0.0f;
    int treatsUsedA = 0;
    const bool wonWithoutTreats = runRealChase(false, timeNoTreats, treatsUsedA);

    float timeWithTreats = 0.0f;
    int treatsUsedB = 0;
    const bool wonWithTreats = runRealChase(true, timeWithTreats, treatsUsedB);

    // Estrategia sem petiscos consegue vencer por habilidade (nao e impossivel nem automatica)
    PAW_EXPECT_TRUE(wonWithoutTreats);
    PAW_EXPECT_EQ(treatsUsedA, 0);
    PAW_EXPECT_TRUE(timeNoTreats > 10.0f && timeNoTreats < 90.0f);

    // Estrategia usando petiscos tambem vence e reduz significativamente o tempo de captura
    // sem tornar a captura instantanea/trivial
    PAW_EXPECT_TRUE(wonWithTreats);
    PAW_EXPECT_TRUE(treatsUsedB >= 1);
    PAW_EXPECT_TRUE(timeWithTreats > 4.0f);
    PAW_EXPECT_TRUE(timeWithTreats < timeNoTreats - 3.0f);
}

PAW_TEST(IntegrationPhase31_FullDefeatModeSwitchingMultiSeedAndFPS) {
    // 1. Partida completa do Modo Resgate terminando em derrota real (DogEscaped)
    {
        paw::Game g("");
        g.init(33010u);
        g.startGame(paw::GameMode::Rescue);
        g.mutableWorldForTest().clearAllGameplayEntities();

        // Aplica penalidades sucessivas de tropeco de forma controlada (com recuperacao entre elas)
        // para que o cachorro realmente abra vantagem fisica alem de 40m
        for (int step = 0; step < 3600 && g.state() == paw::GameState::Playing; ++step) {
            if ((step % 90) == 0) {
                g.mutablePlayerForTest().applyCollisionPenalty();
            }
            if (g.world().activeObstacleCount() > 0) {
                g.mutableWorldForTest().clearAllGameplayEntities();
            }
            g.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(g.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(g.gameOverReason(), paw::GameOverReason::DogEscaped);
    }

    // 2. Trocas consecutivas Fuga -> Resgate -> Fuga -> Resgate sem vazamento
    {
        paw::Game g("");
        g.init(33011u);
        for (int round = 0; round < 2; ++round) {
            g.startGame(paw::GameMode::Escape);
            PAW_EXPECT_EQ(g.controlledCharacter(), paw::CharacterType::Dog);
            for (int i = 0; i < 60; ++i) {
                g.fixedUpdate(paw::config::kFixedTimeStep);
            }
            g.returnToMenu();

            g.startGame(paw::GameMode::Rescue);
            PAW_EXPECT_EQ(g.controlledCharacter(), paw::CharacterType::Owner);
            PAW_EXPECT_NEAR(g.distanceTraveled(), 0.0f, 1e-5f);
            PAW_EXPECT_EQ(g.score(), 0);
            PAW_EXPECT_EQ(g.player().treatInventory(), 0);
            for (int i = 0; i < 60; ++i) {
                g.fixedUpdate(paw::config::kFixedTimeStep);
            }
            g.returnToMenu();
        }
    }

    // 3. Multiplas sementes prolongadas no Modo Resgate (reciclagem cobrindo ambas as entidades)
    const std::uint32_t seeds[3] = {101u, 20261208u, 777555u};
    for (int s = 0; s < 3; ++s) {
        paw::Game g("");
        g.init(seeds[s]);
        g.startGame(paw::GameMode::Rescue);

        for (int step = 0; step < 1800 && g.state() == paw::GameState::Playing; ++step) {
            steerRescueOwnerIntelligently(g);
            g.fixedUpdate(paw::config::kFixedTimeStep);
            PAW_EXPECT_EQ(g.world().segmentCount(), paw::config::kSegmentCount);
            PAW_EXPECT_TRUE(g.world().isZCovered(g.player().position().z));
            PAW_EXPECT_TRUE(g.world().isZCovered(g.dogAI().position().z));
        }
        PAW_EXPECT_TRUE(g.world().recycledCount() >= 8);
    }

    // 4. Equivalencia entre 30, 60 e 120 FPS no Modo Resgate
    struct RescueFpsOut {
        float ownerZ;
        float dogZ;
        float elapsed;
    };
    auto simAt = [](float frameDt) -> RescueFpsOut {
        paw::Game g("");
        g.init(20261208u);
        g.startGame(paw::GameMode::Rescue);
        const float duration = 5.0f;
        float t = 0.0f;
        while (t + 1e-6f < duration && g.state() == paw::GameState::Playing) {
            steerRescueOwnerIntelligently(g);
            const float dt = (t + frameDt <= duration) ? frameDt : (duration - t);
            g.advanceFrame(dt);
            t += dt;
        }
        RescueFpsOut out;
        out.ownerZ = g.player().position().z;
        out.dogZ = g.dogAI().position().z;
        out.elapsed = g.matchElapsedTime();
        return out;
    };

    const RescueFpsOut r30 = simAt(1.0f / 30.0f);
    const RescueFpsOut r60 = simAt(1.0f / 60.0f);
    const RescueFpsOut r120 = simAt(1.0f / 120.0f);

    const float posTol = paw::config::kRescueOwnerMaxBaseSpeed * paw::config::kFixedTimeStep * 2.5f;
    PAW_EXPECT_NEAR(r30.ownerZ, r60.ownerZ, posTol);
    PAW_EXPECT_NEAR(r120.ownerZ, r60.ownerZ, posTol);
    PAW_EXPECT_NEAR(r30.dogZ, r60.dogZ, posTol * 1.5f);
    PAW_EXPECT_NEAR(r120.dogZ, r60.dogZ, posTol * 1.5f);
    PAW_EXPECT_NEAR(r30.elapsed, r60.elapsed, 0.05f);
    PAW_EXPECT_NEAR(r120.elapsed, r60.elapsed, 0.05f);
}
