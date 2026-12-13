#include "TestFramework.h"

#include <cmath>
#include <cstdio>
#include <fstream>

#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/HighScore.h"

PAW_TEST(Rescue_GameModeSelectionResetAndNoStateLeakage) {
    paw::Game game("");
    game.init(31001u);

    // Menu inicial com selecao de modos e subtelas
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Dog);

    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
    game.menuMoveSelection(1);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 1);

    // Inicia Modo Fuga e acumula energia/biscoitos/distancia
    game.startGame(paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Dog);
    PAW_EXPECT_NEAR(game.player().bounds().size().y, paw::config::kPlayerNormalHeight, 1e-4f);
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().addEnergy(80.0f);
    for (int i = 0; i < 60; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.distanceTraveled() > 5.0f);
    PAW_EXPECT_NEAR(game.player().energy(), 80.0f, 1e-4f);

    // Retorna ao Menu e inicia Modo Resgate: ZERO vazamento de estado do Modo Fuga!
    game.returnToMenu();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    game.startGame(paw::GameMode::Rescue);

    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Owner);
    PAW_EXPECT_NEAR(game.player().bounds().size().y, paw::config::kOwnerHeight, 1e-4f);
    PAW_EXPECT_NEAR(game.player().energy(), 0.0f, 1e-5f);
    PAW_EXPECT_FALSE(game.player().isMischiefReady());
    PAW_EXPECT_FALSE(game.activateMischiefMode()); // Modo Travessura nao existe no Modo Resgate
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.chaseDistance(), paw::config::kRescueInitialDistance, 1e-4f);

    // Reinicio preserva o modo atual (Rescue) e zera todos os acumuladores
    game.mutablePlayerForTest().addTreat();
    for (int i = 0; i < 30; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.reset();
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);
    PAW_EXPECT_NEAR(game.matchElapsedTime(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.chaseDistance(), paw::config::kRescueInitialDistance, 1e-4f);
}

PAW_TEST(Rescue_OwnerPlayerKinematicsLanesJumpAndSlide) {
    paw::Player owner;
    owner.resetAs(paw::CharacterType::Owner);

    // Dimensoes fisicas proprias da tutora (nunca reutiliza 0.65m / 0.32m do cachorro)
    PAW_EXPECT_NEAR(owner.bounds().size().y, paw::config::kOwnerHeight, 1e-4f);
    PAW_EXPECT_NEAR(owner.bounds().size().x, paw::config::kOwnerHalfWidth * 2.0f, 1e-4f);
    PAW_EXPECT_NEAR(owner.bounds().size().z, paw::config::kOwnerHalfLength * 2.0f, 1e-4f);

    // Corrida automatica em -Z a 8.0 m/s
    for (int i = 0; i < 60; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
    }
    PAW_EXPECT_NEAR(owner.position().z, -paw::config::kRescueOwnerInitialSpeed, 0.05f);

    // Mudanca de faixas com limites laterais [-1, +1]
    PAW_EXPECT_TRUE(owner.moveLeft());
    PAW_EXPECT_EQ(owner.targetLane(), -1);
    PAW_EXPECT_FALSE(owner.moveLeft()); // Limite esquerdo
    for (int i = 0; i < 20; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
    }
    PAW_EXPECT_EQ(owner.currentLane(), -1);
    PAW_EXPECT_TRUE(owner.moveRight());
    PAW_EXPECT_TRUE(owner.moveRight());
    PAW_EXPECT_FALSE(owner.moveRight()); // Limite direito (+1)

    // Salto sem salto duplo superando obstaculo baixo (0.72m)
    PAW_EXPECT_TRUE(owner.jump());
    PAW_EXPECT_FALSE(owner.jump());
    float maxY = 0.0f;
    for (int i = 0; i < 70; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
        if (owner.position().y > maxY) {
            maxY = owner.position().y;
        }
    }
    PAW_EXPECT_TRUE(maxY > paw::config::kLowObstacleHeight + 0.8f);
    PAW_EXPECT_TRUE(owner.isGrounded());

    // Deslizamento reduz altura da AABB para 0.92m e respeita teto
    PAW_EXPECT_TRUE(owner.startDuck());
    PAW_EXPECT_TRUE(owner.isDucking());
    PAW_EXPECT_NEAR(owner.bounds().size().y, paw::config::kOwnerSlideHeight, 1e-4f);
    for (int i = 0; i < 60; ++i) {
        owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, true);
    }
    PAW_EXPECT_TRUE(owner.isDucking()); // Preso sob teto suspenso
    owner.update(paw::config::kFixedTimeStep, paw::config::kRescueOwnerInitialSpeed, false);
    PAW_EXPECT_FALSE(owner.isDucking());
    PAW_EXPECT_NEAR(owner.bounds().size().y, paw::config::kOwnerHeight, 1e-4f);
}

PAW_TEST(Rescue_OwnerCollisionsMajorMinorVulnerabilityAndNarrowGate) {
    // 1. HIGH_BLOCKING -> GameOver imediato (MajorCollision)
    {
        paw::Game game("");
        game.init(31002u);
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31101u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -3.5f, paw::GameMode::Rescue
            )
        ));
        for (int i = 0; i < 50 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
    }

    // 2. NARROW_PASSAGE -> Colisao GRAVE para a tutora MESMO DESLIZANDO (0.92m > 0.82m)!
    {
        paw::Game game("");
        game.init(31003u);
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31102u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -2.5f, paw::GameMode::Rescue
            )
        ));
        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer()); // Tutora deslizando (0.92m) ainda intercepta [0.82m, 2.05m]
        for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
    }

    // 3. OVERHEAD_DUCKABLE no Modo Resgate (vao 1.15m): passa deslizando (0.92m < 1.15m)
    {
        paw::Game game("");
        game.init(31004u);
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31103u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -2.5f, paw::GameMode::Rescue
            )
        ));
        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
        for (int i = 0; i < 45; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
    }

    // 4. 1a colisao leve -> vulneravel 5s; expiracao restaura tolerancia; 2a leve na janela -> GameOver
    {
        paw::Game game("");
        game.init(31005u);
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();
        // Afasta cachorro para nao interferir durante os 5s de teste de vulnerabilidade
        game.mutableDogAIForTest().setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -15.0f), paw::config::kRescueOwnerInitialSpeed);

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31104u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.0f, paw::GameMode::Rescue
            )
        ));
        for (int i = 0; i < 35 && game.totalCollisions() == 0; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_TRUE(game.player().isRecovering());

        // Avanca 5.1s (306 passos): tolerancia deve ser restaurada
        for (int i = 0; i < 306; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
            if (game.world().activeObstacleCount() > 0) {
                game.mutableWorldForTest().clearAllGameplayEntities();
            }
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_FALSE(game.player().isVulnerable());

        // Agora coloca dois obstaculos leves em sequencia (< 5s) -> 2a colisao encerra partida
        const float zNow = game.player().position().z;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31105u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, zNow - 2.0f, paw::GameMode::Rescue
            )
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                31106u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, zNow - 9.0f, paw::GameMode::Rescue
            )
        ));
        for (int i = 0; i < 120 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::RepeatedMinorCollision);
    }
}

PAW_TEST(Rescue_WorldRecyclingAndViableRoutesInBothModes) {
    const std::uint32_t seeds[2] = {20261208u, 424242u};
    bool sawNarrowPassage = false;
    bool sawRescueOverhead = false;

    for (int s = 0; s < 2; ++s) {
        paw::World world;
        world.init(
            paw::config::kSegmentCount,
            paw::config::kSegmentLength,
            paw::config::kInitialRearSegments,
            paw::config::kRecycleBehindMargin,
            paw::config::kMinForwardRunway,
            seeds[s],
            paw::GameMode::Rescue
        );

        int prevSafeLane = 0;
        float ownerZ = 0.0f;
        for (int cycle = 0; cycle < 150; ++cycle) {
            ownerZ -= paw::config::kSegmentLength;
            const float dogZ = ownerZ - 14.0f; // Cachorro a frente da tutora (-Z)
            const float diff = paw::clamp(static_cast<float>(cycle) / 150.0f, 0.0f, 1.0f);
            const int recycled = world.update(ownerZ, dogZ, diff);

            PAW_EXPECT_EQ(world.segmentCount(), paw::config::kSegmentCount);
            PAW_EXPECT_TRUE(world.isZCovered(ownerZ));
            PAW_EXPECT_TRUE(world.isZCovered(dogZ));
            PAW_EXPECT_FALSE(world.trailingEntityOutsideActiveWorld());

            // Verifica continuidade e viabilidade da rota segura para a Tutora (e Cachorro)
            for (int r = 0; r < recycled; ++r) {
                const paw::Segment& seg = world.segmentAtOrder(world.segmentCount() - recycled + r);
                if (!seg.hasGameplayRows) {
                    continue;
                }
                for (int row = 0; row < paw::config::kObstacleRowsPerSegment; ++row) {
                    const int safeLane = seg.rowSafeLanes[static_cast<std::size_t>(row)];
                    PAW_EXPECT_TRUE(std::abs(safeLane - prevSafeLane) <= 1);
                    const float rowZ = seg.zBack - seg.length() * (row == 0 ? 0.25f : 0.75f);

                    // Nenhum obstaculo (nem NARROW_PASSAGE!) ocupa a faixa segura da fileira
                    for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                        const paw::Obstacle& obs = seg.obstacles[o];
                        if (std::fabs(obs.position.z - rowZ) < 1.0f) {
                            PAW_EXPECT_TRUE(obs.lane != safeLane);
                        }
                        if (obs.type == paw::ObstacleType::NarrowPassage) {
                            sawNarrowPassage = true;
                            PAW_EXPECT_NEAR(obs.bounds.min.y, paw::config::kNarrowPassageClearanceY, 1e-4f);
                        }
                        if (obs.type == paw::ObstacleType::OverheadDuckable) {
                            sawRescueOverhead = true;
                            // No Modo Resgate, abertura suspensa precisa permitir deslizamento humano (0.92m < 1.15m)
                            PAW_EXPECT_NEAR(obs.bounds.min.y, paw::config::kRescueOverheadClearanceY, 1e-4f);
                            PAW_EXPECT_TRUE(obs.bounds.min.y > paw::config::kOwnerSlideHeight + 0.1f);
                        }
                    }
                    prevSafeLane = safeLane;
                }

                // Nenhum biscoito sobreposto a obstaculos solidos
                for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
                    for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                        PAW_EXPECT_FALSE(paw::intersects(seg.biscuits[b].bounds, seg.obstacles[o].bounds));
                    }
                }
            }

            // Continuidade entre segmentos adjacentes
            for (int i = 0; i + 1 < world.segmentCount(); ++i) {
                PAW_EXPECT_NEAR(world.segmentAtOrder(i).zFront, world.segmentAtOrder(i + 1).zBack, 1e-4f);
            }
        }
    }

    PAW_EXPECT_FALSE(sawNarrowPassage);
    PAW_EXPECT_TRUE(sawRescueOverhead);
}

PAW_TEST(Rescue_IndependentRecordsPreserveLegacyHighScoreAndBestTime) {
    const std::string escapePath = "build/test_31_escape_hs.dat";
    const std::string rescuePath = "build/test_31_rescue_rec.dat";
    std::remove(escapePath.c_str());
    std::remove(rescuePath.c_str());

    // Pre-popula arquivo legado do Modo Fuga (simulando highscore.dat existente)
    {
        std::ofstream legacy(escapePath.c_str(), std::ios::trunc);
        legacy << "4124\n";
    }

    // 1. Modo Resgate inicia sem recorde e preserva 4124 no Modo Fuga
    {
        paw::Game game(escapePath, rescuePath);
        game.init(31010u);
        PAW_EXPECT_EQ(game.highScore(), 4124);
        PAW_EXPECT_FALSE(game.hasRescueRecord());

        // Derrota no Modo Resgate NUNCA cria/atualiza recorde de melhor tempo
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableDogAIForTest().setPositionAndSpeedForTest(paw::Vec3(0.0f, 0.0f, -45.0f), 8.0f);
        game.fixedUpdate(paw::config::kFixedTimeStep);
        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::DogEscaped);
        PAW_EXPECT_FALSE(game.hasRescueRecord());
        PAW_EXPECT_FALSE(game.isNewRecord());

        // Vitoria valida no Modo Resgate registra primeiro melhor tempo
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();
        for (int i = 0; i < 60; ++i) { // ~1.0s
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        game.mutableDogAIForTest().setPositionAndSpeedForTest(
            paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 1.0f),
            7.8f
        );
        PAW_EXPECT_TRUE(game.attemptManualCapture());
        PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
        PAW_EXPECT_TRUE(game.hasRescueRecord());
        PAW_EXPECT_TRUE(game.isNewRecord());
        const float firstBest = game.rescueBestTime();
        PAW_EXPECT_NEAR(firstBest, 1.0f, 0.05f);

        // Segunda vitoria mais lenta (~2.0s) NAO sobrescreve melhor tempo
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();
        for (int i = 0; i < 120; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        game.mutableDogAIForTest().setPositionAndSpeedForTest(
            paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 1.0f),
            7.8f
        );
        PAW_EXPECT_TRUE(game.attemptManualCapture());
        PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
        PAW_EXPECT_FALSE(game.isNewRecord());
        PAW_EXPECT_NEAR(game.rescueBestTime(), firstBest, 1e-4f);

        // Terceira vitoria mais rapida (~0.5s) ATUALIZA o melhor tempo
        game.startGame(paw::GameMode::Rescue);
        game.mutableWorldForTest().clearAllGameplayEntities();
        for (int i = 0; i < 30; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        game.mutableDogAIForTest().setPositionAndSpeedForTest(
            paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 1.0f),
            7.8f
        );
        PAW_EXPECT_TRUE(game.attemptManualCapture());
        PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
        PAW_EXPECT_TRUE(game.isNewRecord());
        PAW_EXPECT_NEAR(game.rescueBestTime(), 0.5f, 0.05f);
    }

    // 2. Recarregamento do disco confirma persistencia independente e legado intacto
    {
        paw::HighScore hs(escapePath);
        paw::RescueRecord rr(rescuePath);
        PAW_EXPECT_EQ(hs.load(), 4124);
        PAW_EXPECT_TRUE(rr.load());
        PAW_EXPECT_TRUE(rr.hasRecord());
        PAW_EXPECT_NEAR(rr.bestTimeSeconds(), 0.5f, 0.05f);
    }

    // 3. Arquivo corrompido do Modo Resgate recupera graciosamente para "sem recorde"
    {
        std::ofstream corrupt(rescuePath.c_str(), std::ios::trunc);
        corrupt << "lixo_corrompido_abc\n";
    }
    {
        paw::RescueRecord rr(rescuePath);
        PAW_EXPECT_FALSE(rr.load());
        PAW_EXPECT_FALSE(rr.hasRecord());
    }

    std::remove(escapePath.c_str());
    std::remove(rescuePath.c_str());
}

PAW_TEST(Phase33_SmoothSlideAnimationBlendBothModesAndJumpCancel) {
    // 1. Modo Resgate (Tutora): rampa suave de entrada/saida sem alterar altura fisica AABB
    {
        paw::Game game("");
        game.init(33120u);
        game.startGameWithSeed(paw::GameMode::Rescue, 33120u);
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_NEAR(game.ownerRenderState().slideBlend, 0.0f, 1e-5f);
        PAW_EXPECT_NEAR(game.ownerRenderState().slideElapsed, 0.0f, 1e-5f);

        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
        PAW_EXPECT_TRUE(game.player().isDucking());
        PAW_EXPECT_NEAR(game.player().currentHeight(), paw::config::kOwnerSlideHeight, 1e-5f);

        // Apos 2 passos (~33ms): transicao parcial suave (0 < slideBlend < 1)
        for (int i = 0; i < 2; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        const float midIn = game.ownerRenderState().slideBlend;
        PAW_EXPECT_TRUE(midIn > 0.1f && midIn < 0.9f);
        PAW_EXPECT_TRUE(game.ownerRenderState().slideElapsed > 0.02f);

        // Apos 6 passos adicionais (~133ms total): atinge postura completa 1.0
        for (int i = 0; i < 6; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_NEAR(game.ownerRenderState().slideBlend, 1.0f, 1e-5f);
        PAW_EXPECT_TRUE(game.ownerRenderState().sliding);

        // Ao expirar o slide, ergue-se suavemente de volta ate 0.0
        while (game.player().isDucking()) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        const float justEnded = game.ownerRenderState().slideBlend;
        PAW_EXPECT_TRUE(justEnded > 0.2f && justEnded <= 1.0f);

        for (int i = 0; i < 15; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_NEAR(game.ownerRenderState().slideBlend, 0.0f, 1e-5f);
        PAW_EXPECT_NEAR(game.ownerRenderState().slideElapsed, 0.0f, 1e-5f);

        // Cancelar slide com salto reduz slideBlend rapidamente
        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
        for (int i = 0; i < 8; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_NEAR(game.ownerRenderState().slideBlend, 1.0f, 1e-5f);
        PAW_EXPECT_TRUE(game.jumpPlayer());
        for (int i = 0; i < 5; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_NEAR(game.ownerRenderState().slideBlend, 0.0f, 1e-5f);
    }

    // 2. Modo Fuga (Poodle): DogRenderState recebe slideBlend e slideElapsed suaves e zera em reset
    {
        paw::Game game("");
        game.init(33121u);
        game.startGameWithSeed(paw::GameMode::Escape, 33121u);
        game.mutableWorldForTest().clearAllGameplayEntities();

        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
        PAW_EXPECT_NEAR(game.player().currentHeight(), paw::config::kPlayerDuckHeight, 1e-5f);
        for (int i = 0; i < 8; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_NEAR(game.dogRenderState().slideBlend, 1.0f, 1e-5f);
        PAW_EXPECT_TRUE(game.dogRenderState().slideElapsed > 0.10f);

        game.reset();
        PAW_EXPECT_NEAR(game.dogRenderState().slideBlend, 0.0f, 1e-5f);
        PAW_EXPECT_NEAR(game.dogRenderState().slideElapsed, 0.0f, 1e-5f);
    }
}
