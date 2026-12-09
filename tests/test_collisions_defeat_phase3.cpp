#include "TestFramework.h"

#include <cmath>

#include "core/Game.h"
#include "core/GameConfig.h"
#include "gameplay/World.h"

namespace {

void setupCleanPlayingGame(paw::Game& game, std::uint32_t seed = 3100u) {
    game.init(seed);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();
    // Afasta levemente a tutora quando o teste isola exclusivamente regras de colisao do Player
    game.mutableOwnerForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, 20.0f),
        paw::config::kOwnerInitialSpeed
    );
}

} // namespace

PAW_TEST(Phase3_MajorCollisionImmediateGameOver) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3101u);

    // Jogador integro (sem colisoes previas, energia cheia) atinge HIGH_BLOCKING -> Game Over imediato
    game.mutablePlayerForTest().addEnergy(paw::config::kEnergyMax);
    PAW_EXPECT_FALSE(game.player().isVulnerable());
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7001u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -4.0f
        )
    ));

    for (int i = 0; i < 60 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
    PAW_EXPECT_EQ(game.totalCollisions(), 1);
}

PAW_TEST(Phase3_FirstMinorCollisionLowAndOverheadNoDefeat) {
    // 1. LOW_JUMPABLE -> 1a colisao leve nao encerra partida
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3102u);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7002u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.5f
            )
        ));

        for (int i = 0; i < 40; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_TRUE(game.player().isRecovering());
    }

    // 2. OVERHEAD_DUCKABLE em pe -> 1a colisao leve nao encerra partida
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3103u);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7003u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -3.5f
            )
        ));

        for (int i = 0; i < 40; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_TRUE(game.player().isRecovering());
    }
}

PAW_TEST(Phase3_VulnerabilityAndPenaltyTimersAreIndependent) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3104u);

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7004u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -2.0f
        )
    ));

    // Avanca exatamente ate o passo da colisao
    int stepsToHit = 0;
    while (game.totalCollisions() == 0 && stepsToHit < 60) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        ++stepsToHit;
    }

    PAW_EXPECT_EQ(game.totalCollisions(), 1);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_TRUE(game.player().isRecovering());
    PAW_EXPECT_NEAR(game.player().penaltyTimeRemaining(), paw::config::kCollisionPenaltyDuration, 1e-4f);
    PAW_EXPECT_TRUE(game.player().isVulnerable());
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), paw::config::kVulnerabilityDuration, 1e-4f);

    // No passo seguinte, a velocidade ja reflete penalidade de -40% (multiplicador 0.60)
    game.fixedUpdate(paw::config::kFixedTimeStep);
    const float expectedPenalized = game.progressiveBaseSpeed() * paw::config::kCollisionSpeedMultiplier;
    PAW_EXPECT_NEAR(game.player().longitudinalSpeed(), expectedPenalized, 0.08f);

    // Apos 1.1s (66 passos), penalidade de 1.0s termina e velocidade normaliza,
    // mas a janela de vulnerabilidade de 5.0s continua ativa (~3.88s restantes)
    for (int i = 0; i < 66; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_FALSE(game.player().isRecovering());
    PAW_EXPECT_NEAR(game.player().longitudinalSpeed(), game.progressiveBaseSpeed(), 0.08f);
    PAW_EXPECT_TRUE(game.player().isVulnerable());
    PAW_EXPECT_TRUE(game.player().vulnerabilityTimeRemaining() > 3.5f);
    PAW_EXPECT_TRUE(game.player().vulnerabilityTimeRemaining() < 4.1f);
}

PAW_TEST(Phase3_SecondMinorCollisionDuringVulnerabilityTriggersGameOver) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3105u);

    // Dois obstaculos leves distintos separados por ~10m (~1.4s de corrida < 5.0s)
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7005u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.5f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7006u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -12.5f
        )
    ));

    bool sawVulnerableAfterFirst = false;
    for (int i = 0; i < 180 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.totalCollisions() == 1 && game.player().isVulnerable()) {
            sawVulnerableAfterFirst = true;
        }
    }

    PAW_EXPECT_TRUE(sawVulnerableAfterFirst);
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::RepeatedMinorCollision);
    PAW_EXPECT_NEAR(game.hudSnapshot().shieldSmokeIntensity, 1.0f, 1e-4f);
    PAW_EXPECT_EQ(game.world().activeObstacleCount(), 0);
    PAW_EXPECT_EQ(game.totalCollisions(), 2);
}

PAW_TEST(Phase3_VulnerabilityExpirationRestoresTolerance) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3106u);

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7007u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::SmallCrate, 0, -2.0f
        )
    ));

    // Atinge o primeiro obstaculo leve
    for (int i = 0; i < 40 && game.totalCollisions() == 0; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.totalCollisions(), 1);
    PAW_EXPECT_TRUE(game.player().isVulnerable());

    // Avanca 299 passos (~4.983s): ainda deve estar vulneravel imediatamente antes do limite de 5.0s
    for (int i = 0; i < 299; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.player().isVulnerable());
    PAW_EXPECT_TRUE(game.player().vulnerabilityTimeRemaining() > 0.0f);

    // Mais 2 passos (~5.017s total): vulnerabilidade expira e feedback de recuperacao dispara
    game.fixedUpdate(paw::config::kFixedTimeStep);
    game.fixedUpdate(paw::config::kFixedTimeStep);
    PAW_EXPECT_FALSE(game.player().isVulnerable());
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), 0.0f, 1e-6f);
    PAW_EXPECT_TRUE(game.player().recoveryFeedbackTimer() > 0.0f);

    // Posiciona segundo obstaculo leve logo a frente: deve contar como NOVA 1a colisao leve (sem Game Over)
    const float secondZ = game.player().position().z - 2.5f;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7008u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, secondZ
        )
    ));

    for (int i = 0; i < 40 && game.totalCollisions() < 2; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.totalCollisions(), 2);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
    PAW_EXPECT_TRUE(game.player().isVulnerable());
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), paw::config::kVulnerabilityDuration, 1e-4f);
}

PAW_TEST(Phase3_MajorCollisionDuringVulnerabilityReportsMajor) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3107u);

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7009u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.5f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7010u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::LargeTrashBin, 0, -10.0f
        )
    ));

    for (int i = 0; i < 150 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
    PAW_EXPECT_EQ(game.totalCollisions(), 2);
}

PAW_TEST(Phase3_ContinuousOverlapSameMinorObstacleCountedOnce) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3108u);

    // Banco/barreira suspensa com extensao longitudinal: jogador permanece sobreposto por varios passos
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7011u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::GardenBench, 0, -4.0f
        )
    ));

    // Atravessa completamente o obstaculo (~1.5s = 90 passos)
    for (int i = 0; i < 90; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    // Deduplicacao por ID impede dupla contagem da mesma interseccao continua
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.totalCollisions(), 1);
    PAW_EXPECT_TRUE(game.player().isVulnerable());
}

PAW_TEST(Phase3_TwoDistinctMinorObstaclesSameStepTriggersGameOver) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3109u);

    // Dois obstaculos leves com IDs distintos na mesma posicao Z para colidirem no mesmo passo
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7012u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.0f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7013u, paw::ObstacleType::OverheadDuckable, paw::ObstacleVisualStyle::OverheadBarrier, 0, -3.0f
        )
    ));

    for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::RepeatedMinorCollision);
    PAW_EXPECT_NEAR(game.hudSnapshot().shieldSmokeIntensity, 1.0f, 1e-4f);
    PAW_EXPECT_EQ(game.world().activeObstacleCount(), 0);
    PAW_EXPECT_EQ(game.totalCollisions(), 2);
}

PAW_TEST(Phase3_SimultaneousMajorAndMinorPrioritizesMajor) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3110u);

    // Coloca um obstaculo leve e um obstaculo grave coincidentes no mesmo passo
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7014u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.0f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7015u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, -3.0f
        )
    ));

    for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    // Prioridade deterministica: Major prevalece sobre Minor
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::MajorCollision);
}

PAW_TEST(Phase3_NarrowPassageSafePassAndUpperBarMinorHit) {
    // 1. Passagem normal pelo vao inferior (0.65m < 0.82m) -> zero colisao
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3111u);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7016u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -4.0f
            )
        ));

        for (int i = 0; i < 60; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_FALSE(game.player().isVulnerable());
    }

    // 2. Saltar contra a viga superior solida [0.82m, 2.05m] -> colisao leve (nao grave imediata)
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3112u);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7017u, paw::ObstacleType::NarrowPassage, paw::ObstacleVisualStyle::DogGatePassage, 0, -3.2f
            )
        ));

        PAW_EXPECT_TRUE(game.jumpPlayer());
        for (int i = 0; i < 45; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
    }
}

PAW_TEST(Phase3_MischiefDestroysObstaclesWithoutDefeat) {
    // Colisao grave durante Modo Travessura destroi o obstaculo sem Game Over.
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3113u);
        game.mutablePlayerForTest().addEnergy(paw::config::kEnergyMax);
        PAW_EXPECT_TRUE(game.activateMischiefMode());
        PAW_EXPECT_TRUE(game.player().isMischiefActive());

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7018u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, -4.5f
            )
        ));

        for (int i = 0; i < 60 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_TRUE(game.eventLog().countForRun(paw::GameplayEventType::ObjectDestroyed) >= 1);
    }

    // Colisoes leves consecutivas durante Modo Travessura nao quebram a corrida.
    {
        paw::Game game("");
        setupCleanPlayingGame(game, 3114u);
        game.mutablePlayerForTest().addEnergy(paw::config::kEnergyMax);
        PAW_EXPECT_TRUE(game.activateMischiefMode());
        PAW_EXPECT_TRUE(game.player().isMischiefActive());

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7019u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -3.0f
            )
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                7020u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::SmallCrate, 0, -11.0f
            )
        ));

        for (int i = 0; i < 120 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_TRUE(game.eventLog().countForRun(paw::GameplayEventType::ObjectDestroyed) >= 2);
    }
}

PAW_TEST(Phase3_PauseFreezesAllPhase3Timers) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3115u);

    game.mutablePlayerForTest().addEnergy(paw::config::kEnergyMax);
    PAW_EXPECT_TRUE(game.activateMischiefMode());
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7021u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.5f
        )
    ));

    // Avanca ate destruir o obstaculo: Travessura nao aplica penalidade nem vulnerabilidade.
    for (int i = 0; i < 50 && game.eventLog().countForRun(paw::GameplayEventType::ObjectDestroyed) == 0; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.fixedUpdate(paw::config::kFixedTimeStep);

    PAW_EXPECT_TRUE(game.player().isMischiefActive());
    PAW_EXPECT_FALSE(game.player().isRecovering());
    PAW_EXPECT_FALSE(game.player().isVulnerable());

    const float mischiefBefore = game.player().mischiefTimeRemaining();
    const float penaltyBefore = game.player().penaltyTimeRemaining();
    const float vulnBefore = game.player().vulnerabilityTimeRemaining();
    const float zBefore = game.player().position().z;

    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);
    for (int i = 0; i < 120; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(paw::config::kFixedTimeStep), 0);
    }

    PAW_EXPECT_NEAR(game.player().mischiefTimeRemaining(), mischiefBefore, 1e-6f);
    PAW_EXPECT_NEAR(game.player().penaltyTimeRemaining(), penaltyBefore, 1e-6f);
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), vulnBefore, 1e-6f);
    PAW_EXPECT_NEAR(game.player().position().z, zBefore, 1e-6f);

    // Retoma e verifica que os timers voltam a decrescer normalmente
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    game.advanceFrame(paw::config::kFixedTimeStep);
    PAW_EXPECT_TRUE(game.player().mischiefTimeRemaining() < mischiefBefore);
    PAW_EXPECT_NEAR(game.player().penaltyTimeRemaining(), penaltyBefore, 1e-6f);
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), vulnBefore, 1e-6f);
}

PAW_TEST(Phase3_ResetClearsAllCollisionAndDefeatStates) {
    paw::Game game("");
    setupCleanPlayingGame(game, 3116u);

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7022u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, -2.5f
        )
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            7023u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::LowFence, 0, -9.0f
        )
    ));

    for (int i = 0; i < 150 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::RepeatedMinorCollision);
    PAW_EXPECT_NEAR(game.hudSnapshot().shieldSmokeIntensity, 1.0f, 1e-4f);
    PAW_EXPECT_EQ(game.world().activeObstacleCount(), 0);

    game.reset();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);
    PAW_EXPECT_FALSE(game.player().isVulnerable());
    PAW_EXPECT_NEAR(game.player().vulnerabilityTimeRemaining(), 0.0f, 1e-6f);
    PAW_EXPECT_FALSE(game.player().isRecovering());
    PAW_EXPECT_NEAR(game.player().penaltyTimeRemaining(), 0.0f, 1e-6f);
    PAW_EXPECT_NEAR(game.player().recoveryFeedbackTimer(), 0.0f, 1e-6f);
    PAW_EXPECT_FALSE(game.isNewRecord());
}
