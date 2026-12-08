#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

#include "TestFramework.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "gameplay/Collision.h"
#include "gameplay/DogAI.h"
#include "gameplay/OwnerAI.h"
#include "gameplay/Player.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"

namespace {

using namespace paw;

// ============================================================================
// 1. Trampolim: ativacao por contato, aterrissagem, bloqueio por obstaculo,
//    trava anti-duplicacao, ativacao independente por entidade e animacao
// ============================================================================
PAW_TEST(Phase34_TrampolineActivationRulesLatchIndependenceAndObstacles) {
    // 1a. Ativacao automatica correndo sobre o trampolim (sem pressionar Espaco),
    //     sem disparo repetido e animacao de compressao/retorno consistente com pausa
    {
        Game game("");
        game.init(34001u);
        game.startGameWithSeed(GameMode::Escape, 34001u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 30.0f), config::kOwnerInitialSpeed);

        const Trampoline tramp = World::createCanonicalTrampoline(34101u, 0, -6.0f, 0.0f);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(tramp));

        int launchEvents = 0;
        float peakY = 0.0f;
        bool sawBounceAnimActive = false;
        bool sawBoostedState = false;
        bool landedBackOnGround = false;

        for (int step = 0; step < 160 && game.state() == GameState::Playing; ++step) {
            const bool wasBoosted = game.player().isBoostedJumping();
            game.fixedUpdate(config::kFixedTimeStep);
            if (!wasBoosted && game.player().isBoostedJumping()) {
                ++launchEvents;
                sawBoostedState = true;
                PAW_EXPECT_EQ(game.player().lastTrampolineId(), 34101u);
                PAW_EXPECT_TRUE(game.player().appliedBoostImpulse() > config::kJumpInitialVelocity);
            }
            if (game.player().position().y > peakY) {
                peakY = game.player().position().y;
            }
            // Verifica animacao de compressao do trampolim
            for (int s = 0; s < game.world().segmentCount(); ++s) {
                const Segment& seg = game.world().segmentAtOrder(s);
                for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                    if (seg.trampolines[t].id == 34101u && seg.trampolines[t].bounceAnimTimer > 0.0f) {
                        sawBounceAnimActive = true;
                    }
                }
            }
            if (sawBoostedState && game.player().isGrounded()) {
                landedBackOnGround = true;
                break;
            }
        }

        PAW_EXPECT_EQ(launchEvents, 1); // Sem impulsos repetidos no mesmo contato
        PAW_EXPECT_TRUE(sawBoostedState);
        PAW_EXPECT_TRUE(sawBounceAnimActive);
        PAW_EXPECT_TRUE(landedBackOnGround);
        PAW_EXPECT_TRUE(peakY > 4.20f && peakY < 4.90f); // >> salto normal (~1.77m)
        PAW_EXPECT_EQ(game.player().jumpOrigin(), JumpOrigin::None);
    }

    // 1b. Ativacao ao aterrissar do ar sobre o trampolim; ausencia de ativacao sem contato ou alto demais
    {
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34002u, GameMode::Escape);
        world.clearAllGameplayEntities();
        const Trampoline tramp = World::createCanonicalTrampoline(34102u, 0, -10.0f, 0.0f);
        PAW_EXPECT_TRUE(world.addManualTrampoline(tramp));

        TrampolineLaunchEvent ev;
        // Faixa adjacente (sem contato) -> NAO ativa
        PAW_EXPECT_FALSE(CollisionSystem::evaluateTrampolineContact(
            Vec3(config::laneToWorldX(1), 0.0f, -9.8f),
            Vec3(config::laneToWorldX(1), 0.0f, -10.0f),
            0.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
        // Muito acima da superficie (Y = 2.0m) -> NAO ativa
        PAW_EXPECT_FALSE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 2.2f, -9.8f),
            Vec3(0.0f, 2.0f, -10.0f),
            -2.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
        // Descida valida cruzando a lona elastica -> ATIVA!
        PAW_EXPECT_TRUE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 0.40f, -9.8f),
            Vec3(0.0f, 0.16f, -10.0f),
            -6.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
        PAW_EXPECT_TRUE(ev.launched);
        PAW_EXPECT_EQ(ev.trampolineId, 34102u);

        // Passo seguinte ainda sobre a lona (mesmo contato) -> bloqueado pela trava (sem acumulo)
        PAW_EXPECT_FALSE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 0.24f, -10.0f),
            Vec3(0.0f, 0.26f, -10.1f),
            0.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));

        // Entidade independente (OwnerAI) pode usar o MESMO trampolim mesmo enquanto Player esta travado!
        PAW_EXPECT_TRUE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 0.0f, -9.1f),
            Vec3(0.0f, 0.0f, -9.3f),
            0.0f, config::kOwnerHalfWidth, config::kOwnerHalfLength, config::kOwnerHeight,
            TrampolineEntitySlot::OwnerAI, world, ev
        ));
        PAW_EXPECT_TRUE(ev.launched);

        // Apos Player deixar a projecao horizontal da lona, a trava libera e um novo contato futuro volta a disparar
        PAW_EXPECT_FALSE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 1.5f, -12.0f),
            Vec3(0.0f, 1.6f, -12.2f),
            2.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
        PAW_EXPECT_TRUE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 0.36f, -10.0f),
            Vec3(0.0f, 0.18f, -10.0f),
            -5.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
    }

    // 1c. Ausencia de ativacao atraves de obstaculo solido bloqueando a entrada do trampolim
    {
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34003u, GameMode::Escape);
        world.clearAllGameplayEntities();
        const Trampoline tramp = World::createCanonicalTrampoline(34103u, 0, -10.0f, 0.0f);
        PAW_EXPECT_TRUE(world.addManualTrampoline(tramp));
        PAW_EXPECT_TRUE(world.addManualHighWall(34104u, 0, -8.8f)); // Muro bloqueando a entrada

        TrampolineLaunchEvent ev;
        PAW_EXPECT_FALSE(CollisionSystem::evaluateTrampolineContact(
            Vec3(0.0f, 0.0f, -8.2f),
            Vec3(0.0f, 0.0f, -9.2f),
            0.0f, config::kPlayerHalfWidth, config::kPlayerHalfLength, config::kPlayerNormalHeight,
            TrampolineEntitySlot::Player, world, ev
        ));
    }
}

// ============================================================================
// 2. Fisica do salto impulsionado: pico, gravidade, controle lateral, fast-fall,
//    ausencia de salto duplo, aterrissagem em caminhao e trampolim elevado
// ============================================================================
PAW_TEST(Phase34_BoostedJumpPhysicsLateralFastFallPlatformAndElevatedTrampoline) {
    // 2a. Controle lateral no ar, ausencia de salto duplo e aterrissagem sobre caminhao (2.25m)
    {
        Game game("");
        game.init(34010u);
        game.startGameWithSeed(GameMode::Escape, 34010u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        const float trampZ = -6.0f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const float truckZBack = launchZ - config::kPlayerInitialSpeed * 0.62f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34201u, 0, trampZ, 0.0f)
        ));
        // Caminhao na faixa adjacente (+1) para testar mudanca lateral durante o voo + pouso no teto!
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            34202u, 34203u, ObstacleVisualStyle::ParkedTruck, 1, truckZBack
        ));

        bool launched = false;
        bool doubleJumpRejected = false;
        bool switchedLaneInAir = false;
        bool landedOnTruck = false;
        float prevY = 0.0f;

        for (int step = 0; step < 160 && game.state() == GameState::Playing; ++step) {
            prevY = game.player().position().y;
            game.fixedUpdate(config::kFixedTimeStep);
            const float stepDy = std::fabs(game.player().position().y - prevY);
            PAW_EXPECT_TRUE(stepDy < 0.65f); // Sem teletransporte vertical

            if (!launched && game.player().isBoostedJumping()) {
                launched = true;
                PAW_EXPECT_FALSE(game.jumpPlayer()); // Sem salto duplo
                doubleJumpRejected = true;
                PAW_EXPECT_TRUE(game.movePlayerRight()); // Troca de faixa no ar para alinhar ao caminhao (+1)
            }
            if (launched && !game.player().isGrounded() && game.player().currentLane() == 1) {
                switchedLaneInAir = true;
            }
            if (launched && game.player().isGrounded() && game.player().supportSurfaceId() == 34203u) {
                landedOnTruck = true;
                PAW_EXPECT_NEAR(game.player().position().y, config::kTruckHeight, 0.02f);
                PAW_EXPECT_EQ(game.player().jumpOrigin(), JumpOrigin::None);
                break;
            }
        }

        PAW_EXPECT_TRUE(launched);
        PAW_EXPECT_TRUE(doubleJumpRejected);
        PAW_EXPECT_TRUE(switchedLaneInAir);
        PAW_EXPECT_TRUE(landedOnTruck);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
    }

    // 2b. Trampolim instalado sobre plataforma elevada (Reboque 0.78m) -> pico > 5.0m -> pouso no caminhao (2.25m)
    {
        Game game("");
        game.init(34011u);
        game.startGameWithSeed(GameMode::Escape, 34011u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            34210u, 34211u, ObstacleVisualStyle::LoadingTrailer, 0, -2.0f
        ));
        const float elevTrampZ = -5.6f;
        const float elevLaunchZ = elevTrampZ + config::kTrampolineLength * 0.48f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34212u, 0, elevTrampZ, config::kTrailerHeight)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            34213u, 34214u, ObstacleVisualStyle::ParkedTruck, 0, elevLaunchZ - config::kPlayerInitialSpeed * 0.68f
        ));

        game.mutablePlayerForTest().setGroundedSupportForTest(
            Vec3(0.0f, config::kTrailerHeight, -3.0f), 34211u, SurfaceType::FlatPlatform
        );

        float peakY = 0.0f;
        bool launchedFromPlatform = false;
        bool landedOnTruck = false;
        for (int step = 0; step < 180 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (!launchedFromPlatform && game.player().isBoostedJumping()) {
                launchedFromPlatform = true;
                PAW_EXPECT_TRUE(game.player().launchHeight() >= config::kTrailerHeight + config::kTrampolinePadHeight - 0.02f);
            }
            if (game.player().position().y > peakY) {
                peakY = game.player().position().y;
            }
            if (launchedFromPlatform && game.player().isGrounded() && game.player().supportSurfaceId() == 34214u) {
                landedOnTruck = true;
                break;
            }
        }

        PAW_EXPECT_TRUE(launchedFromPlatform);
        PAW_EXPECT_TRUE(peakY > 5.05f); // 0.78 + 0.24 + ~4.33 ~= 5.35m
        PAW_EXPECT_TRUE(landedOnTruck);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
    }
}

// ============================================================================
// 3. Muros altos (HIGH_WALL): colisao no chao, salto normal insuficiente,
//    passagem valida com trampolim, fast-fall insuficiente (zero invulnerabilidade),
//    colisao lateral e deteccao swept em velocidade maxima
// ============================================================================
PAW_TEST(Phase34_HighWallCollisionsNormalFailBoostedPassFastFallFailAndLateral) {
    // 3a. Correndo no chao contra HighWall -> MajorCollision (GameOver)
    {
        Game game("");
        game.init(34020u);
        game.startGameWithSeed(GameMode::Escape, 34020u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 30.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34301u, 0, -4.5f));

        for (int i = 0; i < 80 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), GameOverReason::MajorCollision);
    }

    // 3b. Salto convencional (~1.77m) nao supera HighWall (2.60m) -> MajorCollision
    {
        Game game("");
        game.init(34021u);
        game.startGameWithSeed(GameMode::Escape, 34021u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 30.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34302u, 0, -5.0f));

        for (int i = 0; i < 90 && game.state() == GameState::Playing; ++i) {
            if (i == 12) {
                PAW_EXPECT_TRUE(game.jumpPlayer());
            }
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), GameOverReason::MajorCollision);
    }

    // 3c. Salto impulsionado com distancia validada ultrapassa completamente o muro sem penalidade
    {
        Game game("");
        game.init(34022u);
        game.startGameWithSeed(GameMode::Escape, 34022u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        const float trampZ = -5.0f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const SurfaceSystem::WallClearanceWindow win = SurfaceSystem::computeBoostedWallClearance(
            config::kTrampolinePadHeight, config::kTrampolineBoostVelocity, config::kGravity,
            config::kHighWallHeight, config::kHighWallThickness, config::kPlayerHalfLength,
            config::kPlayerInitialSpeed * 0.6f, config::kPlayerInitialSpeed * 1.3f, config::kPlayerInitialSpeed
        );
        PAW_EXPECT_TRUE(win.valid);
        const float wallZ = launchZ - win.optimalWallDist;

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34303u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34304u, 0, wallZ));

        bool passedWall = false;
        bool landedAfterWall = false;
        for (int i = 0; i < 160 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().position().z < wallZ - 1.0f) {
                passedWall = true;
            }
            if (passedWall && game.player().isGrounded()) {
                landedAfterWall = true;
                break;
            }
        }
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(passedWall);
        PAW_EXPECT_TRUE(landedAfterWall);
    }

    // 3d-i. Fast-fall precoce logo apos decolar NAO deve disparar rebote duplo no mesmo trampolim
    //       e faz o personagem colidir normalmente contra o muro (MajorCollision -> GameOver)
    {
        Game game("");
        game.init(34023u);
        game.startGameWithSeed(GameMode::Escape, 34023u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        const float trampZ = -5.0f;
        const float wallZ = -8.6f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34305u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34306u, 0, wallZ));

        bool fastFallTriggered = false;
        int launchCount = 0;
        for (int i = 0; i < 120 && game.state() == GameState::Playing; ++i) {
            const bool wasBoosted = game.player().isBoostedJumping();
            game.fixedUpdate(config::kFixedTimeStep);
            if (!wasBoosted && game.player().isBoostedJumping()) {
                ++launchCount;
            }
            if (!fastFallTriggered && game.player().isBoostedJumping() && game.player().timeSinceLaunch() >= 0.08f) {
                PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
                fastFallTriggered = true;
            }
        }
        PAW_EXPECT_TRUE(fastFallTriggered);
        PAW_EXPECT_EQ(launchCount, 1); // Sem rebote duplo no mesmo trampolim ao acionar fast-fall
        PAW_EXPECT_EQ(game.state(), GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), GameOverReason::MajorCollision);
    }

    // 3d-ii. Fast-fall em pleno voo (apos deixar o trampolim) impacta a face do muro ainda no ar
    //        (isBoostedJumping == true) -> comprova AUSENCIA de invulnerabilidade artificial (Secoes 12 e 13)
    {
        Game game("");
        game.init(34025u);
        game.startGameWithSeed(GameMode::Escape, 34025u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        const float trampZ = -5.0f;
        const float wallZ = -8.6f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34308u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34309u, 0, wallZ));

        bool fastFallTriggered = false;
        bool impactedWhileBoostedAirborne = false;
        for (int i = 0; i < 120 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (!fastFallTriggered && game.player().isBoostedJumping() && game.player().timeSinceLaunch() >= 0.28f) {
                PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
                fastFallTriggered = true;
            }
            if (game.state() == GameState::GameOver && game.player().isBoostedJumping() && game.player().position().y > 0.05f) {
                impactedWhileBoostedAirborne = true;
            }
        }
        PAW_EXPECT_TRUE(fastFallTriggered);
        PAW_EXPECT_TRUE(impactedWhileBoostedAirborne);
        PAW_EXPECT_EQ(game.state(), GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), GameOverReason::MajorCollision);
    }

    // 3e. Colisao lateral contra a face lateral do HighWall -> rebote leve (Minor), sem atravessar
    {
        Game game("");
        game.init(34024u);
        game.startGameWithSeed(GameMode::Escape, 34024u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 30.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34307u, 0, -8.0f, ObstacleVisualStyle::BrickWall, 2.60f, 2.60f));

        game.mutablePlayerForTest().setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -7.2f));
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int i = 0; i < 25; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_EQ(game.player().currentLane(), -1);
    }
}

// ============================================================================
// 4. Biscoitos durante salto impulsionado: coleta 3D no arco, bloqueio no chao
//    e ausencia de coleta atraves de muro solido (Fuga e Resgate)
// ============================================================================
PAW_TEST(Phase34_ElevatedBiscuitsArcCollectionAndWallIsolation) {
    // 4a. Coleta no ar sobre muro durante salto impulsionado (Modo Fuga: pontos + energia)
    {
        Game game("");
        game.init(34030u);
        game.startGameWithSeed(GameMode::Escape, 34030u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        const float trampZ = -5.0f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const float wallZ = launchZ - 3.30f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34401u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34402u, 0, wallZ));

        // Biscoito posicionado exatamente sobre a trajetoria real no apice acima do muro
        const float tMid = 0.42f;
        const float arcY = SurfaceSystem::sampleBallisticHeight(
            config::kTrampolinePadHeight, config::kTrampolineBoostVelocity, config::kGravity, tMid
        ) + 0.36f;
        const float arcZ = launchZ - config::kPlayerInitialSpeed * tMid;
        PAW_EXPECT_TRUE(arcY > config::kHighWallHeight + 0.8f);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
            World::createCanonicalBiscuit(34403u, 0, arcY, arcZ)
        ));

        for (int i = 0; i < 140 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_EQ(game.biscuitsCollected(), 1);
        PAW_EXPECT_NEAR(game.player().energy(), config::kEnergyPerBiscuit, 1e-4f);
    }

    // 4b. Personagem correndo no chao NAO coleta biscoito alto do arco; nem coleta atraves de muro
    {
        Game game("");
        game.init(34031u);
        game.startGameWithSeed(GameMode::Escape, 34031u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 35.0f), config::kOwnerInitialSpeed);

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
            World::createCanonicalBiscuit(34404u, 0, 3.80f, -6.0f)
        ));
        for (int i = 0; i < 90; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.biscuitsCollected(), 0);

        // Teste direto de bloqueio de coleta atraves de muro solido
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34032u, GameMode::Escape);
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualHighWall(34405u, 0, -8.0f));
        // Biscoito colado logo atras do muro, alcanavel pelo raio de pickup mas separado pela parede
        PAW_EXPECT_TRUE(world.addManualBiscuit(World::createCanonicalBiscuit(34406u, 0, 0.35f, -8.45f)));

        CollisionSystem col;
        CollisionFrameResult res;
        const AABB prevB = AABB::fromCenterExtents(Vec3(0.0f, 0.325f, -7.40f), Vec3(0.30f, 0.325f, 0.58f));
        const AABB currB = AABB::fromCenterExtents(Vec3(0.0f, 0.325f, -7.65f), Vec3(0.30f, 0.325f, 0.58f));
        col.evaluatePlayerStep(prevB, currB, currB, world, res, CharacterType::Dog);
        PAW_EXPECT_EQ(res.biscuitsCollected, 0);
    }
}

// ============================================================================
// 5. Geracao procedural: todos os padroes 3.4 A-F, distancias fisicamente validas,
//    rotas alternativas, ambos os modos e reciclagem prolongada
// ============================================================================
PAW_TEST(Phase34_ProceduralPatternsValidDistancesBothModesAndProlongedRecycling) {
    const std::uint32_t seeds[4] = {20261208u, 7711u, 343434u, 90909u};
    const GameMode modes[2] = {GameMode::Escape, GameMode::Rescue};
    std::set<int> observedPatterns;
    int totalTrampolines = 0;
    int totalWalls = 0;
    int totalLinkedPairsValidated = 0;

    for (int m = 0; m < 2; ++m) {
        const GameMode mode = modes[m];
        for (int sIdx = 0; sIdx < 4; ++sIdx) {
            World world;
            world.init(
                config::kSegmentCount,
                config::kSegmentLength,
                config::kInitialRearSegments,
                config::kRecycleBehindMargin,
                config::kMinForwardRunway,
                seeds[sIdx],
                mode
            );

            int prevSegId = -1;
            int lastWallSegId = -100;
            int prevSafeLane = 0;
            bool hasPrevRow = false;
            std::set<std::uint64_t> seenTrampIds;

            for (int iter = 0; iter < 320; ++iter) {
                const float z = -6.0f * static_cast<float>(iter);
                const float diff = clamp(static_cast<float>(iter) / 140.0f, 0.0f, 1.0f);
                world.update(z, z + 6.5f, diff);

                for (int i = 0; i < world.segmentCount(); ++i) {
                    const Segment& seg = world.segmentAtOrder(i);
                    if (seg.id <= prevSegId) {
                        continue;
                    }
                    prevSegId = seg.id;
                    observedPatterns.insert(static_cast<int>(seg.verticalPattern));

                    // Conectividade de faixa segura terrestre |Delta lane| <= 1
                    if (seg.hasGameplayRows) {
                        for (int r = 0; r < config::kObstacleRowsPerSegment; ++r) {
                            const int lane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
                            PAW_EXPECT_TRUE(lane >= config::kMinLaneIndex && lane <= config::kMaxLaneIndex);
                            if (hasPrevRow) {
                                PAW_EXPECT_TRUE(std::abs(lane - prevSafeLane) <= 1);
                            }
                            prevSafeLane = lane;
                            hasPrevRow = true;
                        }
                    }

                    // Valida cada trampolim gerado e seu muro associado (se presente)
                    for (std::size_t t = 0; t < seg.trampolines.size(); ++t) {
                        const Trampoline& tramp = seg.trampolines[t];
                        ++totalTrampolines;
                        PAW_EXPECT_TRUE(tramp.active);
                        PAW_EXPECT_TRUE(tramp.boostVelocity > config::kJumpInitialVelocity);
                        PAW_EXPECT_FALSE(tramp.playerContactLatched);
                        PAW_EXPECT_FALSE(tramp.ownerAiContactLatched);
                        PAW_EXPECT_FALSE(tramp.dogAiContactLatched);
                        PAW_EXPECT_NEAR(tramp.bounceAnimTimer, 0.0f, 1e-6f);
                        PAW_EXPECT_TRUE(seenTrampIds.insert(tramp.id).second);
                        // Trampolim nunca ocupa a faixa terrestre segura garantida
                        if (seg.hasGameplayRows) {
                            PAW_EXPECT_TRUE(tramp.lane != seg.rowSafeLanes[0]);
                        }
                        if (tramp.associatedWallId != 0) {
                            const float launchZ = tramp.position.z + tramp.length * 0.48f;
                            const float wallDist = launchZ - tramp.associatedWallZ;
                            PAW_EXPECT_TRUE(wallDist >= 2.2f && wallDist <= 9.5f);
                            ++totalLinkedPairsValidated;
                        }
                    }

                    // Valida muros altos, espacamento minimo entre muros e ausencia de biscoitos dentro de muros
                    bool segmentHasWall = false;
                    for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
                        const Obstacle& obs = seg.obstacles[o];
                        if (obs.type == ObstacleType::HighWall) {
                            segmentHasWall = true;
                            ++totalWalls;
                            PAW_EXPECT_TRUE(obs.bounds.max.y > 2.20f);
                            if (seg.hasGameplayRows) {
                                PAW_EXPECT_TRUE(obs.lane != seg.rowSafeLanes[0]);
                            }
                            for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
                                PAW_EXPECT_FALSE(intersects(obs.bounds, seg.biscuits[b].bounds));
                            }
                        }
                    }
                    if (segmentHasWall) {
                        PAW_EXPECT_TRUE((seg.id - lastWallSegId) > config::kMinSegmentsBetweenHighWalls);
                        lastWallSegId = seg.id;
                    }
                }
            }
            PAW_EXPECT_TRUE(world.recycledCount() >= 90);
        }
    }

    PAW_EXPECT_TRUE(totalTrampolines >= 40);
    PAW_EXPECT_TRUE(totalWalls >= 20);
    PAW_EXPECT_TRUE(totalLinkedPairsValidated >= 20);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineIntro)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineRewardArc)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineToTruck)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineWallToPlatform)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineRouteChoice)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TrampolineElevated)) > 0);
}

// ============================================================================
// 6. Inteligencias Artificiais: OwnerAI e DogAI reconhecem HighWall, desviam
//    por rota segura, respondem fisicamente a trampolins e respeitam bloqueio de captura
// ============================================================================
PAW_TEST(Phase34_AIHighWallAvoidanceTrampolineBounceAndCaptureBlocked) {
    // 6a. OwnerAI desvia de HighWall isolado sem colidir
    {
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34040u, GameMode::Escape);
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualHighWall(34501u, 0, -18.0f));

        Player dog;
        dog.resetAs(CharacterType::Dog);
        OwnerAI owner;
        owner.reset(0.0f);
        owner.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -4.0f), 9.0f);

        bool detectedWall = false;
        for (int step = 0; step < 150; ++step) {
            dog.setPositionForTest(Vec3(0.0f, 0.0f, owner.position().z - 12.0f));
            owner.update(config::kFixedTimeStep, dog, world, 9.0f);
            if (owner.hasDetectedObstacle() && owner.detectedObstacleType() == ObstacleType::HighWall) {
                detectedWall = true;
            }
        }
        PAW_EXPECT_TRUE(detectedWall);
        PAW_EXPECT_EQ(owner.collisionCount(), 0);
        PAW_EXPECT_TRUE(owner.laneChangeCount() >= 1);
    }

    // 6b. DogAI desvia de HighWall isolado sem colidir
    {
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34041u, GameMode::Rescue);
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualHighWall(34502u, 0, -24.0f));

        Player ownerPlayer;
        ownerPlayer.resetAs(CharacterType::Owner);
        DogAI dogAI;
        dogAI.reset(0.0f);
        dogAI.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -12.0f), 8.25f);

        bool detectedWall = false;
        for (int step = 0; step < 160; ++step) {
            ownerPlayer.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, dogAI.position().z + 12.0f));
            dogAI.update(config::kFixedTimeStep, ownerPlayer, world, 0.0f);
            if (dogAI.hasDetectedObstacle() && dogAI.detectedObstacleType() == ObstacleType::HighWall) {
                detectedWall = true;
            }
        }
        PAW_EXPECT_TRUE(detectedWall);
        PAW_EXPECT_EQ(dogAI.collisionCount(), 0);
        PAW_EXPECT_TRUE(dogAI.laneChangeCount() >= 1);
    }

    // 6c. Resposta fisica real de OwnerAI e DogAI ao pisarem legitimamente em um trampolim
    {
        World world;
        world.init(10, 18.0f, 2, 8.0f, 72.0f, 34042u, GameMode::Escape);
        world.clearAllGameplayEntities();
        PAW_EXPECT_TRUE(world.addManualTrampoline(World::createCanonicalTrampoline(34503u, 0, -10.0f, 0.0f)));

        Player dog;
        dog.resetAs(CharacterType::Dog);
        OwnerAI owner;
        owner.reset(0.0f);
        owner.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -7.5f), 9.0f);

        float ownerPeakY = 0.0f;
        for (int step = 0; step < 110; ++step) {
            dog.setPositionForTest(Vec3(0.0f, 0.0f, owner.position().z - 12.0f));
            owner.update(config::kFixedTimeStep, dog, world, 9.0f);
            if (owner.position().y > ownerPeakY) {
                ownerPeakY = owner.position().y;
            }
        }
        PAW_EXPECT_TRUE(ownerPeakY > 4.0f);

        // Mesmo trampolim agora lanca a DogAI de forma independente!
        Player ownerPlayer;
        ownerPlayer.resetAs(CharacterType::Owner);
        DogAI dogAI;
        dogAI.reset(0.0f);
        dogAI.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -7.5f), 8.25f);

        float dogPeakY = 0.0f;
        for (int step = 0; step < 110; ++step) {
            ownerPlayer.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, dogAI.position().z + 12.0f));
            dogAI.update(config::kFixedTimeStep, ownerPlayer, world, 0.0f);
            if (dogAI.position().y > dogPeakY) {
                dogPeakY = dogAI.position().y;
            }
        }
        PAW_EXPECT_TRUE(dogPeakY > 4.0f);
    }

    // 6d. Captura bloqueada atraves de HighWall (Modo Resgate e Modo Fuga)
    {
        Game game("");
        game.init(34043u);
        game.startGameWithSeed(GameMode::Rescue, 34043u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34504u, 0, -12.0f));
        game.mutablePlayerForTest().setPositionForTest(Vec3(0.0f, 0.0f, -11.4f));
        game.mutableDogAIForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -12.6f), 8.0f);
        bool blockedByObs = false;
        PAW_EXPECT_FALSE(game.canCaptureDogNow(&blockedByObs));
        PAW_EXPECT_TRUE(blockedByObs);
        PAW_EXPECT_FALSE(game.attemptManualCapture());
    }
}

// ============================================================================
// 7. Integracao completa: Fuga (normal, Travessura e pos-penalidade), Resgate,
//    pausa/reset no voo, F5, camera suave, equivalencia 30/60/120 FPS e recordes
// ============================================================================
PAW_TEST(Phase34_FullIntegrationBothModesMischiefRecoverPauseResetF5CameraAndFPS) {
    // 7a. Sequencia completa Trampolim + Muro no Modo Fuga em: Normal, Modo Travessura (+30%) e Penalidade (-40%)
    for (int variant = 0; variant < 3; ++variant) {
        Game game("");
        game.init(34050u + static_cast<std::uint32_t>(variant));
        game.startGameWithSeed(GameMode::Escape, 34050u + static_cast<std::uint32_t>(variant));
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 40.0f), config::kOwnerInitialSpeed);

        const float trampZ = -5.0f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const SurfaceSystem::WallClearanceWindow win = SurfaceSystem::computeBoostedWallClearance(
            config::kTrampolinePadHeight, config::kTrampolineBoostVelocity, config::kGravity,
            config::kHighWallHeight, config::kHighWallThickness, config::kPlayerHalfLength,
            config::kPlayerInitialSpeed * config::kCollisionSpeedMultiplier,
            config::kPlayerInitialSpeed * config::kMischiefSpeedMultiplier,
            config::kPlayerInitialSpeed
        );
        PAW_EXPECT_TRUE(win.valid);
        const float wallZ = launchZ - win.optimalWallDist;

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34601u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34602u, 0, wallZ));

        if (variant == 1) {
            game.mutablePlayerForTest().addEnergy(100.0f);
            PAW_EXPECT_TRUE(game.activateMischiefMode());
        } else if (variant == 2) {
            game.mutablePlayerForTest().applyCollisionPenalty();
        }

        bool clearedWall = false;
        for (int i = 0; i < 180 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().position().z < wallZ - 1.0f && game.player().isGrounded()) {
                clearedWall = true;
                break;
            }
        }
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(clearedWall);
    }

    // 7b. Sequencia completa no Modo Resgate (Tutora) + coleta de petisco no ar + camera suave
    {
        Game game("");
        game.init(34055u);
        game.startGameWithSeed(GameMode::Rescue, 34055u);
        game.mutableWorldForTest().clearAllGameplayEntities();

        const float trampZ = -5.0f;
        const float launchZ = trampZ + config::kTrampolineLength * 0.48f;
        const SurfaceSystem::WallClearanceWindow win = SurfaceSystem::computeBoostedWallClearance(
            config::kTrampolinePadHeight, config::kTrampolineBoostVelocity, config::kGravity,
            config::kHighWallHeight, config::kHighWallThickness, config::kOwnerHalfLength,
            config::kRescueOwnerInitialSpeed * config::kCollisionSpeedMultiplier,
            config::kRescueOwnerInitialSpeed * 1.05f,
            config::kRescueOwnerInitialSpeed
        );
        PAW_EXPECT_TRUE(win.valid);
        const float wallZ = launchZ - win.optimalWallDist;

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
            World::createCanonicalTrampoline(34610u, 0, trampZ, 0.0f)
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34611u, 0, wallZ));
        const float treatY = SurfaceSystem::sampleBallisticHeight(
            config::kTrampolinePadHeight, config::kTrampolineBoostVelocity, config::kGravity, 0.42f
        ) + 0.68f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
            World::createCanonicalBiscuit(34612u, 0, treatY, launchZ - config::kRescueOwnerInitialSpeed * 0.42f)
        ));

        const float camBaseY = game.camera().position().y;
        const float camFovInitial = game.camera().fovY();
        float maxCamY = camBaseY;
        bool clearedWall = false;

        for (int i = 0; i < 160 && game.state() == GameState::Playing; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
            PAW_EXPECT_NEAR(game.camera().fovY(), camFovInitial, 1e-5f); // Sem salto brusco de FOV
            if (game.camera().position().y > maxCamY) {
                maxCamY = game.camera().position().y;
            }
            if (game.player().position().z < wallZ - 1.0f && game.player().isGrounded()) {
                clearedWall = true;
                break;
            }
        }
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_TRUE(clearedWall);
        PAW_EXPECT_EQ(game.player().treatInventory(), 1);
        PAW_EXPECT_TRUE(maxCamY > camBaseY + 1.2f); // Camera acompanhou suavemente o lancamento
    }

    // 7c. Pausa e reinicializacao durante salto impulsionado + cenario deterministico F5
    {
        Game game("");
        game.init(34056u);
        game.startGameWithSeed(GameMode::Escape, 34056u);
        game.setTrampolineDebugCourseEnabled(true);
        PAW_EXPECT_TRUE(game.isTrampolineDebugCourseEnabled());
        PAW_EXPECT_FALSE(game.isVerticalDebugCourseEnabled());
        PAW_EXPECT_TRUE(game.world().activeTrampolineCount() >= 1);
        PAW_EXPECT_TRUE(game.world().activeHighWallCount() >= 1);

        // Avanca ate decolar no primeiro trampolim da pista F5
        bool inBoost = false;
        for (int i = 0; i < 240 && !inBoost; ++i) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().isBoostedJumping()) {
                inBoost = true;
            }
        }
        PAW_EXPECT_TRUE(inBoost);

        // Pausa congela posicao, velocidade vertical e tempo desde lancamento
        game.togglePause();
        PAW_EXPECT_EQ(game.state(), GameState::Paused);
        const Vec3 pausedPos = game.player().position();
        const float pausedVy = game.player().verticalVelocity();
        const float pausedLaunchT = game.player().timeSinceLaunch();
        PAW_EXPECT_EQ(game.advanceFrame(0.05f), 0);
        PAW_EXPECT_NEAR(game.player().position().y, pausedPos.y, 1e-6f);
        PAW_EXPECT_NEAR(game.player().verticalVelocity(), pausedVy, 1e-6f);
        PAW_EXPECT_NEAR(game.player().timeSinceLaunch(), pausedLaunchT, 1e-6f);

        // Reinicializacao durante voo limpa estado vertical e retorna ao chao
        game.reset();
        PAW_EXPECT_EQ(game.state(), GameState::Playing);
        PAW_EXPECT_TRUE(game.player().isGrounded());
        PAW_EXPECT_EQ(game.player().jumpOrigin(), JumpOrigin::None);
        PAW_EXPECT_NEAR(game.player().position().y, 0.0f, 1e-6f);
        game.setTrampolineDebugCourseEnabled(false);
    }

    // 7d. Equivalencia entre 30 / 60 / 120 FPS durante salto impulsionado sobre muro
    {
        const float frameDts[3] = {1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 120.0f};
        float finalZ[3] = {0.0f, 0.0f, 0.0f};
        float finalY[3] = {0.0f, 0.0f, 0.0f};
        int finalBisc[3] = {0, 0, 0};

        for (int r = 0; r < 3; ++r) {
            Game game("");
            game.init(34057u);
            game.startGameWithSeed(GameMode::Escape, 34057u);
            game.mutableWorldForTest().clearAllGameplayEntities();
            game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 40.0f), config::kOwnerInitialSpeed);
            PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
                World::createCanonicalTrampoline(34630u, 0, -5.0f, 0.0f)
            ));
            PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualHighWall(34631u, 0, -7.4f));

            const float dt = frameDts[r];
            const int frames = static_cast<int>(std::floor(2.0f / dt + 0.5f));
            for (int f = 0; f < frames; ++f) {
                game.advanceFrame(dt);
            }
            PAW_EXPECT_EQ(game.state(), GameState::Playing);
            finalZ[r] = game.player().position().z;
            finalY[r] = game.player().position().y;
            finalBisc[r] = game.biscuitsCollected();
        }

        PAW_EXPECT_NEAR(finalZ[0], finalZ[1], 0.01f);
        PAW_EXPECT_NEAR(finalZ[1], finalZ[2], 0.01f);
        PAW_EXPECT_NEAR(finalY[0], finalY[1], 0.01f);
        PAW_EXPECT_NEAR(finalY[1], finalY[2], 0.01f);
        PAW_EXPECT_EQ(finalBisc[0], finalBisc[1]);
        PAW_EXPECT_EQ(finalBisc[1], finalBisc[2]);
    }
}

} // namespace
