#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "TestFramework.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/GameplayEvents.h"
#include "core/Progression.h"
#include "gameplay/ComboSystem.h"
#include "gameplay/Collision.h"
#include "gameplay/DogAI.h"
#include "gameplay/Player.h"
#include "gameplay/SpeedComposer.h"
#include "gameplay/World.h"

namespace {

std::string makeTempPath(const char* name) {
    return std::string("build/") + name;
}

void removeTempFile(const std::string& path) {
    std::remove(path.c_str());
}

} // namespace

PAW_TEST(FinalExpansion_ScentPullsIn3DUntilHitboxCollection) {
    paw::Game game("", "", "");
    game.init(20261209u);
    game.startGameWithSeed(paw::GameMode::Escape, 20261209u);
    game.skipOnboarding();
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperScent);
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(99112u, 1, 2.0f, -2.0f)));
    const int before = game.biscuitsCollected();
    const int soundsBefore = game.soundEvents().emittedCount(paw::SoundId::CookieCollect);
    game.fixedUpdate(paw::config::kFixedTimeStep);
    bool found = false;
    for (const paw::Segment& segment : game.world().segments()) {
        for (const paw::Biscuit& biscuit : segment.biscuits) {
            if (biscuit.id != 99112u) continue;
            found = true;
            PAW_EXPECT_TRUE(biscuit.beingPulled);
            PAW_EXPECT_FALSE(biscuit.collected);
            PAW_EXPECT_TRUE(biscuit.position.y < 2.0f);
        }
    }
    PAW_EXPECT_TRUE(found);
    PAW_EXPECT_EQ(game.biscuitsCollected(), before);
    for (int step = 0; step < 30; ++step) {
        const int previousCount = game.biscuitsCollected();
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.biscuitsCollected() > previousCount) {
            for (const paw::Segment& segment : game.world().segments()) {
                for (const paw::Biscuit& biscuit : segment.biscuits) {
                    if (biscuit.id == 99112u) {
                        PAW_EXPECT_TRUE(biscuit.collected);
                        PAW_EXPECT_TRUE(game.player().bounds().intersects(biscuit.bounds));
                    }
                }
            }
        }
    }
    PAW_EXPECT_EQ(game.biscuitsCollected(), before + 1);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::CookieCollect), soundsBefore + 1);
}

PAW_TEST(FinalExpansion_ScentVisibilityFlagClearsWhenEffectEnds) {
    paw::Game game("build/test_scent_visibility_score.dat",
                   "build/test_scent_visibility_rescue.dat",
                   "build/test_scent_visibility_achievements.dat");
    game.init(20261209u);
    game.startGameWithSeed(paw::GameMode::Escape, 20261209u);
    game.skipOnboarding();
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperScent);
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(99111u, 1, 3.0f, -2.0f)));
    game.fixedUpdate(paw::config::kFixedTimeStep);
    bool pulled = false;
    for (const paw::Segment& segment : game.world().segments()) {
        for (const paw::Biscuit& biscuit : segment.biscuits) {
            if (biscuit.id == 99111u) pulled = biscuit.beingPulled;
        }
    }
    PAW_EXPECT_TRUE(pulled);
    game.mutablePlayerForTest().reset();
    game.fixedUpdate(paw::config::kFixedTimeStep);
    for (const paw::Segment& segment : game.world().segments()) {
        for (const paw::Biscuit& biscuit : segment.biscuits) {
            PAW_EXPECT_FALSE(biscuit.beingPulled);
        }
    }
}

PAW_TEST(FinalExpansion_ButterflyIntroCutsceneFourStagesAndSafety) {
    paw::Game game("", "", "");
    game.init(8101u);

    game.startGameWithSeedAndIntro(paw::GameMode::Escape, 8101u);
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    PAW_EXPECT_NEAR(paw::config::kIntroCutsceneDuration, 5.20f, 1e-4f);

    bool sawWalkLeash = false;
    bool sawCloseButterflyStage = false;
    bool sawBreakawayReaction = false;
    bool sawTrackBlendStage = false;

    const float dt = 0.05f;
    for (int step = 0; step < 103; ++step) { // 5.15s < 5.20s
        game.advanceFrame(dt);
        PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
        const float t = game.introAnimTime();
        const paw::DogRenderState dog = game.dogRenderState();
        const paw::OwnerRenderState owner = game.ownerRenderState();
        const paw::IntroStimulusRenderState stim = game.introStimulusRenderState();

        if (t < paw::config::kIntroPhase1WalkEnd && dog.leashVisible && owner.leashVisible) {
            sawWalkLeash = true;
        }
        if (t >= paw::config::kIntroPhase1WalkEnd && t < paw::config::kIntroPhase2AttentionEnd) {
            const float d = (stim.position - dog.position).length();
            if (stim.visible && d < 1.50f) {
                sawCloseButterflyStage = true;
            }
        }
        if (t >= paw::config::kIntroPhase2AttentionEnd && t < paw::config::kIntroPhase2BreakEnd) {
            if (!dog.leashVisible && !owner.leashVisible) {
                sawBreakawayReaction = true;
            }
        }
        if (t >= paw::config::kIntroPhase2BreakEnd) {
            sawTrackBlendStage = true;
        }
    }

    PAW_EXPECT_TRUE(sawWalkLeash);
    PAW_EXPECT_TRUE(sawCloseButterflyStage);
    PAW_EXPECT_TRUE(sawBreakawayReaction);
    PAW_EXPECT_TRUE(sawTrackBlendStage);

    // Concluir 5.20s entra suavemente em Playing e reiniciar durante cutscene nao trava estado
    game.advanceFrame(0.10f);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

    game.startGameWithIntro(paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    game.returnToMenu();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
}

PAW_TEST(FinalExpansion_GuidedOnboardingSlowPaceProgressionAndSkip) {
    paw::Game game("", "", "");
    game.init(8102u);

    game.startGameWithSeed(paw::GameMode::Escape, 8102u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.enableOnboardingForRun(true);

    PAW_EXPECT_TRUE(game.isOnboardingActive());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::MoveLanes));
    PAW_EXPECT_NEAR(game.onboardingSpeedScale(), paw::config::kOnboardingSlowSpeedFactor, 1e-4f);
    PAW_EXPECT_TRUE(game.onboardingSpeedScale() < 1.0f);

    game.advanceFrame(paw::config::kFixedTimeStep);
    const float slowSpeed = game.player().longitudinalSpeed();
    PAW_EXPECT_TRUE(slowSpeed < paw::config::kPlayerInitialSpeed);

    // Avanca passo a passo com um comando por situacao
    PAW_EXPECT_TRUE(game.movePlayerRight());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::Jump));

    PAW_EXPECT_TRUE(game.jumpPlayer());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::DuckOrSlide));

    // Permite concluir agachamento quando estiver no chao
    for (int i = 0; i < 60 && !game.player().isGrounded(); ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::ModeAbility));

    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            71210u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier,
            game.player().currentLane(), game.player().position().z - 1.2f,
            paw::GameMode::Escape)));

    for (int i = 0; i < 330; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.isOnboardingActive());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::ModeAbility));
    PAW_EXPECT_NEAR(game.onboardingSpeedScale(), paw::config::kOnboardingSlowSpeedFactor, 1e-4f);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

    // Ativar habilidade conclui o passo guiado e rampa suavemente de volta para 1.0x
    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_TRUE(game.activateMischiefMode());
    PAW_EXPECT_EQ(static_cast<int>(game.onboardingStep()),
                  static_cast<int>(paw::OnboardingStep::Completed));
    for (int i = 0; i < 160; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_FALSE(game.isOnboardingActive());
    PAW_EXPECT_NEAR(game.onboardingSpeedScale(), 1.0f, 1e-4f);

    // Tambem deve aceitar skip direto por [TAB] no Modo Resgate
    game.startGameWithSeed(paw::GameMode::Rescue, 8102u);
    game.enableOnboardingForRun(true);
    PAW_EXPECT_TRUE(game.isOnboardingActive());
    game.skipOnboarding();
    PAW_EXPECT_FALSE(game.isOnboardingActive());
    PAW_EXPECT_NEAR(game.onboardingSpeedScale(), 1.0f, 1e-4f);
}

PAW_TEST(FinalExpansion_OnboardingPreventsCollisionDefeatInBothModes) {
    for (int modeIndex = 0; modeIndex < 2; ++modeIndex) {
        paw::Game game("", "", "");
        game.init(static_cast<std::uint32_t>(8120 + modeIndex));
        const paw::GameMode mode = (modeIndex == 0)
            ? paw::GameMode::Escape
            : paw::GameMode::Rescue;
        game.startGameWithSeed(mode, static_cast<std::uint32_t>(8120 + modeIndex));
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.enableOnboardingForRun(true);

        const float obstacleZ = game.player().position().z - 1.2f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            paw::World::createCanonicalObstacle(
                static_cast<std::uint64_t>(71200 + modeIndex),
                paw::ObstacleType::HighBlocking,
                paw::ObstacleVisualStyle::HighBarrier,
                0,
                obstacleZ,
                mode)));

        for (int step = 0; step < 30; ++step) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }

        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_TRUE(game.isOnboardingActive());
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::None);
    }
}

PAW_TEST(FinalExpansion_SpeedComposerBoundsAndNonStackingSlows) {
    paw::PlayerSpeedInput pIn;
    pIn.progressiveBaseSpeed = 50.0f; // Acima do teto
    pIn.maxBaseSpeed = paw::config::kPlayerMaxBaseSpeed;
    pIn.mischiefActive = true;
    pIn.mudSlowActive = true;
    pIn.sprinklerSlowActive = true;
    const float maxBound = paw::SpeedComposer::composePlayerSpeed(pIn);
    PAW_EXPECT_TRUE(maxBound <= paw::config::kPlayerMaxBaseSpeed * paw::config::kMischiefSpeedMultiplier + 1e-4f);
    PAW_EXPECT_TRUE(maxBound >= paw::config::kMinEffectivePlayerSpeed);

    // Para DogAI, atracao por Petisco [E], Brinquedo [T] e Chamado [Q] NAO empilham multiplicativamente
    paw::DogAISpeedInput dTreatOnly;
    dTreatOnly.difficultyFactor = 0.0f;
    dTreatOnly.treatAttracted = true;
    const float speedTreat = paw::SpeedComposer::composeDogAISpeed(dTreatOnly);

    paw::DogAISpeedInput dAllThree = dTreatOnly;
    dAllThree.favoriteToyAttracted = true;
    dAllThree.calledHesitating = true;
    const float speedAllThree = paw::SpeedComposer::composeDogAISpeed(dAllThree);

    // Deve prevalecer o fator mais intenso (kDogCalledSpeedFactor = 0.55 vs 0.65), jamais 0.65 * 0.65 * 0.55
    PAW_EXPECT_TRUE(speedAllThree >= paw::config::kMinEffectiveDogSpeed);
    PAW_EXPECT_TRUE(speedAllThree <= speedTreat + 1e-4f);
    PAW_EXPECT_TRUE(speedAllThree > paw::config::kDogInitialSpeed * 0.45f);
}

PAW_TEST(FinalExpansion_ProtectiveCollarSuperJumpBootsAndSuperScent) {
    paw::Game game("", "", "");
    game.init(8103u);
    game.startGameWithSeed(paw::GameMode::Escape, 8103u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    // 1. A coleira deixa os obstaculos ativos ate um impacto fatal.
    const paw::Vec3 playerPos = game.player().position();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualPowerUp(
        paw::World::createCanonicalPowerUp(
            70002u, paw::PowerUpType::ProtectiveCollar, 0, 0.52f,
            playerPos.z - 0.4f)));

    const float obsZ = game.player().position().z - 7.0f;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            70001u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::HighBarrier, 0, obsZ, paw::GameMode::Escape)));

    const auto keepOwnerFar = [&game]() {
        const paw::Vec3 pos = game.player().position();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(
            paw::Vec3(pos.x, pos.y, pos.z + 100.0f), 0.0f);
    };
    for (int i = 0; i < 30; ++i) {
        keepOwnerFar();
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_TRUE(game.player().isProtectiveCollarActive());
    PAW_EXPECT_FALSE(game.world().isSuppressingObstacles());
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::PowerUpCollected), 1);
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::PowerUpExpired), 0);
    PAW_EXPECT_TRUE(game.world().activeObstacleCount() > 0);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);

    for (int i = 0; i < 120 && game.world().activeObstacleCount() > 0; ++i) {
        keepOwnerFar();
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_FALSE(game.player().isProtectiveCollarActive());
    PAW_EXPECT_NEAR(game.hudSnapshot().shieldSmokeIntensity, 1.0f, 1e-4f);
    PAW_EXPECT_FALSE(game.world().isSuppressingObstacles());
    PAW_EXPECT_EQ(game.world().activeObstacleCount(), 0);
    PAW_EXPECT_TRUE(game.totalCollisions() > 0);

    // 2. Superpulo (Botinhas): impulso maior e termino no ar sem corte abrupto
    game.startGameWithSeed(paw::GameMode::Escape, 8103u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(game.jumpPlayer());
    float normalApex = 0.0f;
    for (int i = 0; i < 80; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.player().position().y > normalApex) {
            normalApex = game.player().position().y;
        }
    }

    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperJumpBoots);
    PAW_EXPECT_TRUE(game.player().isSuperJumpActive());
    // Deixa restarem ~0.17s de Superpulo antes do salto para expirar em pleno voo sem corte abrupto
    for (int i = 0; i < 470; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.player().isSuperJumpActive());
    PAW_EXPECT_TRUE(game.jumpPlayer());
    float boostedApex = 0.0f;
    for (int i = 0; i < 90; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
        if (game.player().position().y > boostedApex) {
            boostedApex = game.player().position().y;
        }
    }
    PAW_EXPECT_FALSE(game.player().isSuperJumpActive());
    PAW_EXPECT_TRUE(boostedApex > normalApex * 1.18f);
    PAW_EXPECT_TRUE(game.player().isGrounded());

    // 3. Superfaro: puxa biscoito desobstruido ate 4.6m horizontalmente e respeita oclusao solida
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperScent);
    const paw::Vec3 pPos = game.player().position();
    const int adjLane = (game.player().currentLane() == 0) ? 1 : 0;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(70002u, adjLane, 0.50f, pPos.z - 2.6f)));

    const int beforeBiscuits = game.biscuitsCollected();
    for (int i = 0; i < 40; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.biscuitsCollected(), beforeBiscuits + 1);

    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperScent);
    PAW_EXPECT_TRUE(game.movePlayerLeft());
    for (int i = 0; i < 30; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    const int oppositeLane = (game.player().currentLane() < 0) ? 1 : -1;
    const paw::Vec3 crossLanePos = game.player().position();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(70006u, oppositeLane, 0.50f, crossLanePos.z - 0.2f)));
    const int beforeCrossLaneBiscuits = game.biscuitsCollected();
    for (int i = 0; i < 40; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.biscuitsCollected(), beforeCrossLaneBiscuits + 1);

    // Garante que CollisionSystem bloqueia puxada atraves de HighWall solido
    paw::CollisionSystem colSys;
    paw::World wallWorld;
    wallWorld.init(8103u);
    wallWorld.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(wallWorld.addManualObstacle(
        paw::World::createCanonicalObstacle(
            70005u, paw::ObstacleType::HighWall, paw::ObstacleVisualStyle::BrickWall, 0, -3.0f, paw::GameMode::Escape)));
    PAW_EXPECT_TRUE(colSys.hasSolidObstacleBetween(
        paw::Vec3(0.0f, 0.45f, -1.5f), paw::Vec3(0.0f, 0.45f, -4.5f), wallWorld));
}

PAW_TEST(FinalExpansion_ProtectiveCollarDoesNotSuppressMinorCollisions) {
    paw::Game game("", "", "");
    game.init(8108u);
    game.startGameWithSeed(paw::GameMode::Escape, 8108u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::ProtectiveCollar);

    paw::Obstacle obstacle = paw::World::createCanonicalObstacle(
        70501u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0,
        game.player().position().z - 7.0f, paw::GameMode::Escape);
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(obstacle));

    for (int step = 0; step < 30; ++step) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.player().isProtectiveCollarActive());
    PAW_EXPECT_FALSE(game.world().isSuppressingObstacles());
    PAW_EXPECT_TRUE(game.world().activeObstacleCount() > 0);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);

    for (int step = 0; step < 120 && !game.player().isVulnerable(); ++step) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_TRUE(game.player().isProtectiveCollarActive());
    PAW_EXPECT_FALSE(game.world().isSuppressingObstacles());
    PAW_EXPECT_TRUE(game.player().isVulnerable());
    PAW_EXPECT_TRUE(game.player().penaltyTimeRemaining() > 0.0f);
    PAW_EXPECT_TRUE(game.player().longitudinalSpeed() < game.player().baseSpeed());
    PAW_EXPECT_TRUE(game.totalCollisions() > 0);
    PAW_EXPECT_TRUE(game.world().activeObstacleCount() > 0);
}

PAW_TEST(FinalExpansion_ComboSystemTiersTimeoutAndEvents) {
    paw::ComboSystem combo;
    PAW_EXPECT_EQ(combo.multiplier(), 1);
    for (int i = 0; i < 5; ++i) {
        combo.registerValidAction();
    }
    PAW_EXPECT_EQ(combo.multiplier(), 2);
    for (int i = 0; i < 5; ++i) {
        combo.registerValidAction();
    }
    PAW_EXPECT_EQ(combo.multiplier(), 3);
    for (int i = 0; i < 10; ++i) {
        combo.registerValidAction();
    }
    PAW_EXPECT_EQ(combo.multiplier(), 4);
    PAW_EXPECT_EQ(combo.maxMultiplier(), 4);

    // Decai apos janela de inatividade (8s)
    combo.update(paw::config::kComboInactivityTimeout + 0.1f);
    PAW_EXPECT_EQ(combo.multiplier(), 1);
    PAW_EXPECT_EQ(combo.actionCount(), 0);

    // Verifica que mudanca de faixa + salto de obstaculo gera eventos unicos no Game
    paw::Game game("", "", "");
    game.init(8104u);
    game.startGameWithSeed(paw::GameMode::Escape, 8104u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    const float pz = game.player().position().z;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            70100u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::Cone, 0, pz - 1.8f, paw::GameMode::Escape)));
    PAW_EXPECT_TRUE(game.movePlayerRight());
    for (int i = 0; i < 35; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::ObstacleCleared), 1);
    PAW_EXPECT_EQ(game.comboSystem().actionCount(), 1);
}

PAW_TEST(FinalExpansion_RescueFeedbackMatchesSelectedDogGender) {
    paw::Game femaleGame("", "", "");
    femaleGame.init(8110u);
    PAW_EXPECT_TRUE(femaleGame.selectDogBreed(paw::DogBreed::Beagle));
    femaleGame.startGameWithSeed(paw::GameMode::Rescue, 8110u);
    PAW_EXPECT_TRUE(femaleGame.mutablePlayerForTest().addTreat());
    PAW_EXPECT_TRUE(femaleGame.offerTreat());
    const std::string femaleFeedback(femaleGame.hudSnapshot().rescueFeedbackMessage);
    PAW_EXPECT_TRUE(femaleFeedback.find("Mel esta atraida") != std::string::npos);

    paw::Game maleGame("", "", "");
    maleGame.init(8111u);
    PAW_EXPECT_TRUE(maleGame.selectDogBreed(paw::DogBreed::Husky));
    maleGame.startGameWithSeed(paw::GameMode::Rescue, 8111u);
    PAW_EXPECT_TRUE(maleGame.mutablePlayerForTest().addTreat());
    PAW_EXPECT_TRUE(maleGame.offerTreat());
    const std::string maleFeedback(maleGame.hudSnapshot().rescueFeedbackMessage);
    PAW_EXPECT_TRUE(maleFeedback.find("Thor esta atraido") != std::string::npos);
}

PAW_TEST(FinalExpansion_RescueFavoriteToyCallByNameAndCurvedDogAI) {
    paw::Game game("", "", "");
    game.init(8105u);
    game.startGameWithSeed(paw::GameMode::Rescue, 8105u);
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Brinquedo favorito [T] + Chamado pelo nome [Q]
    PAW_EXPECT_TRUE(game.mutablePlayerForTest().addFavoriteToy());
    PAW_EXPECT_TRUE(game.mutablePlayerForTest().addFavoriteToy());
    PAW_EXPECT_EQ(game.player().favoriteToyInventory(), 2);
    PAW_EXPECT_TRUE(game.useFavoriteToy());
    PAW_EXPECT_EQ(game.player().favoriteToyInventory(), 1);
    PAW_EXPECT_TRUE(game.dogAI().isFavoriteToyAttracted());
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::FavoriteToyUsed), 1);

    // No inicio (16m > 12m), chamado fica fora de alcance; apos aproximar com brinquedo ativo (< 12m), dispara [Q]
    PAW_EXPECT_FALSE(game.isDogWithinCallRange());
    PAW_EXPECT_FALSE(game.callDogByName());
    for (int i = 0; i < 120; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.isDogWithinCallRange());
    PAW_EXPECT_TRUE(game.callDogByName());
    PAW_EXPECT_TRUE(game.dogAI().isCalledHesitating());
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::DogCalled), 1);
    // Cooldown impede disparo repetido imediato
    PAW_EXPECT_FALSE(game.callDogByName());

    // Curva S suave da DogAI mantendo passo lateral dentro do limite fisico
    paw::DogAI dog;
    dog.reset(0.0f);
    paw::World world;
    world.init(8105u);
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualObstacle(
        paw::World::createCanonicalObstacle(
            70200u, paw::ObstacleType::HighBlocking, paw::ObstacleVisualStyle::ParkedCar, 0, -16.0f, paw::GameMode::Rescue)));
    float maxYaw = 0.0f;
    float maxDxPerStep = 0.0f;
    float prevX = dog.position().x;
    for (int i = 0; i < 40; ++i) {
        dog.update(paw::config::kFixedTimeStep, game.player(), world, 0.25f, 1.0f);
        const float dx = std::fabs(dog.position().x - prevX);
        if (dx > maxDxPerStep) {
            maxDxPerStep = dx;
        }
        prevX = dog.position().x;
        if (std::fabs(dog.yawDegrees()) > maxYaw) {
            maxYaw = std::fabs(dog.yawDegrees());
        }
    }
    PAW_EXPECT_TRUE(maxYaw > 2.0f);
    PAW_EXPECT_TRUE(maxDxPerStep <= paw::config::kDogLaneSwitchSpeed * 1.55f * paw::config::kFixedTimeStep + 1e-3f);
}

PAW_TEST(FinalExpansion_DestructiblesDynamicPropsAndWorldEvents) {
    paw::Game game("", "", "");
    game.init(8106u);
    game.startGameWithSeed(paw::GameMode::Escape, 8106u);
    game.mutableWorldForTest().clearAllGameplayEntities();

    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_TRUE(game.activateMischiefMode());
    PAW_EXPECT_EQ(game.eventLog().countForRun(paw::GameplayEventType::MischiefActivated), 1);

    const float pz = game.player().position().z;
    paw::Obstacle box = paw::World::createCanonicalObstacle(
        70301u, paw::ObstacleType::LowJumpable, paw::ObstacleVisualStyle::CardboardBox, 0, pz - 1.5f, paw::GameMode::Escape);
    box.destructible = true;
    box.hasHiddenBiscuit = true;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(box));

    // Muros altos tambem sao destruidos durante o Modo Travessura.
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            70302u, paw::ObstacleType::HighWall, paw::ObstacleVisualStyle::BrickWall, 0, pz - 6.0f, paw::GameMode::Escape)));

    for (int i = 0; i < 16; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_TRUE(game.eventLog().countForRun(paw::GameplayEventType::ObjectDestroyed) >= 1);

    for (int i = 0; i < 40 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_TRUE(game.eventLog().countForRun(paw::GameplayEventType::ObjectDestroyed) >= 2);
    bool wallDestroyed = false;
    const std::vector<paw::Segment>& segments = game.world().segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        for (std::size_t o = 0; o < segments[s].obstacles.size(); ++o) {
            if (segments[s].obstacles[o].id == 70302u) {
                wallDestroyed = segments[s].obstacles[o].destroyed;
            }
        }
    }
    PAW_EXPECT_TRUE(wallDestroyed);

    // Verifica obstaculos dinamicos essenciais (MudPuddle reduz vel, TimedGate cicla entre aberto e fechado)
    game.startGameWithSeed(paw::GameMode::Escape, 8107u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    const float pz2 = game.player().position().z;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualDynamicProp(
        paw::World::createCanonicalDynamicProp(70401u, paw::DynamicPropType::MudPuddle, 0, pz2 - 1.4f)));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualDynamicProp(
        paw::World::createCanonicalDynamicProp(70403u, paw::DynamicPropType::TimedGate, -1, pz2 - 5.0f)));
    for (int i = 0; i < 16; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.player().mudSlowTimeRemaining() > 0.0f);

    paw::World ballWorld;
    ballWorld.init(10, paw::config::kSegmentLength,
                   paw::config::kInitialRearSegments, paw::config::kRecycleBehindMargin,
                   paw::config::kMinForwardRunway, 8108u, paw::GameMode::Escape);
    for (std::size_t s = 0; s < ballWorld.segments().size(); ++s) {
        for (std::size_t d = 0;
             d < ballWorld.segments()[s].dynamicProps.size(); ++d) {
            PAW_EXPECT_FALSE(
                ballWorld.segments()[s].dynamicProps[d].type ==
                paw::DynamicPropType::RollingBall);
            PAW_EXPECT_FALSE(
                ballWorld.segments()[s].dynamicProps[d].type ==
                paw::DynamicPropType::WaterSprinkler);
        }
    }
    ballWorld.clearAllGameplayEntities();
    paw::DynamicProp disabledBall = paw::World::createCanonicalDynamicProp(
        70402u, paw::DynamicPropType::RollingBall, 1, -3.5f);
    PAW_EXPECT_TRUE(disabledBall.destroyed);
    PAW_EXPECT_FALSE(disabledBall.activeHazard);
    disabledBall.destroyed = false;
    disabledBall.activeHazard = true;
    disabledBall.position.z = -0.5f;
    disabledBall.bounds = paw::AABB::fromCenterExtents(
        paw::Vec3(0.0f, 0.34f, -0.5f), paw::Vec3(0.34f, 0.34f, 0.34f));
    PAW_EXPECT_TRUE(ballWorld.addManualDynamicProp(disabledBall));

    paw::CollisionSystem collision;
    paw::CollisionFrameResult collisionResult;
    const paw::AABB previousPlayerBounds = paw::AABB::fromCenterExtents(
        paw::Vec3(0.0f, 0.325f, 0.0f), paw::Vec3(0.35f, 0.325f, 0.45f));
    const paw::AABB currentPlayerBounds = paw::AABB::fromCenterExtents(
        paw::Vec3(0.0f, 0.325f, -1.0f), paw::Vec3(0.35f, 0.325f, 0.45f));
    collision.evaluatePlayerStep(
        previousPlayerBounds, currentPlayerBounds, currentPlayerBounds,
        ballWorld, collisionResult, paw::CharacterType::Dog);
    PAW_EXPECT_TRUE(collisionResult.enteredObstacles.empty());

    ballWorld.updateDynamicProps(paw::config::kFixedTimeStep);
    bool ballDisabledByUpdate = false;
    for (std::size_t s = 0; s < ballWorld.segments().size(); ++s) {
        for (std::size_t d = 0; d < ballWorld.segments()[s].dynamicProps.size(); ++d) {
            const paw::DynamicProp& prop = ballWorld.segments()[s].dynamicProps[d];
            if (prop.id == disabledBall.id) {
                ballDisabledByUpdate = prop.destroyed && !prop.activeHazard;
            }
        }
    }
    PAW_EXPECT_TRUE(ballDisabledByUpdate);

    // Evento leve CookieFestival atua somente em segmentos reciclados/futuros sem alterar os atuais
    const int beforeSegCount = static_cast<int>(game.world().segments().size());
    const int firstSegIdBefore = game.world().segments()[0].id;
    game.mutableWorldForTest().setActiveWorldEvent(paw::WorldEventType::CookieFestival);
    PAW_EXPECT_EQ(static_cast<int>(game.world().segments().size()), beforeSegCount);
    PAW_EXPECT_EQ(game.world().segments()[0].id, firstSegIdBefore);
}

PAW_TEST(FinalExpansion_MischiefDisablesDestroyedVehicleAndRampSurfaces) {
    paw::Game game("", "", "");
    game.init(8109u);
    game.startGameWithSeed(paw::GameMode::Escape, 8109u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_TRUE(game.activateMischiefMode());

    const float startZ = game.player().position().z;
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
        70601u, 70602u, paw::ObstacleVisualStyle::ParkedTruck, 0, startZ - 3.0f));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualRamp(
        70603u, 0, startZ - 13.0f, 2.0f, 1.0f, 1.0f));

    for (int step = 0; step < 180 && game.state() == paw::GameState::Playing; ++step) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    bool truckDestroyed = false;
    bool truckPlatformInactive = false;
    bool rampInactive = false;
    const std::vector<paw::Segment>& segments = game.world().segments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        for (std::size_t o = 0; o < segments[s].obstacles.size(); ++o) {
            if (segments[s].obstacles[o].id == 70601u) {
                truckDestroyed = segments[s].obstacles[o].destroyed;
            }
        }
        for (std::size_t f = 0; f < segments[s].surfaces.size(); ++f) {
            if (segments[s].surfaces[f].id == 70602u) {
                truckPlatformInactive = !segments[s].surfaces[f].active;
            }
            if (segments[s].surfaces[f].id == 70603u) {
                rampInactive = !segments[s].surfaces[f].active;
            }
        }
    }
    PAW_EXPECT_TRUE(truckDestroyed);
    PAW_EXPECT_TRUE(truckPlatformInactive);
    PAW_EXPECT_TRUE(rampInactive);
}

PAW_TEST(FinalExpansion_MissionsAndAchievementsSaveLoadAndCorruptFallback) {
    const std::string achPath = makeTempPath("test_achievements_tmp.dat");
    removeTempFile(achPath);

    {
        paw::ProgressionSystem prog(achPath);
        prog.startRun(paw::GameMode::Escape, 8107u);
        PAW_EXPECT_EQ(prog.activeMissionCount(), 3);
        bool sawDestroyObjects = false;
        for (std::uint32_t seed = 0u; seed < 6u; ++seed) {
            prog.startRun(paw::GameMode::Escape, seed);
            for (int i = 0; i < prog.activeMissionCount(); ++i) {
                sawDestroyObjects = sawDestroyObjects ||
                    prog.activeMissions()[static_cast<std::size_t>(i)].kind == paw::MissionKind::DestroyObjects;
            }
        }
        bool sawFavoriteToy = false;
        for (std::uint32_t seed = 0u; seed < 5u; ++seed) {
            prog.startRun(paw::GameMode::Rescue, seed);
            for (int i = 0; i < prog.activeMissionCount(); ++i) {
                sawFavoriteToy = sawFavoriteToy ||
                    prog.activeMissions()[static_cast<std::size_t>(i)].kind == paw::MissionKind::UseFavoriteToy;
            }
        }
        PAW_EXPECT_TRUE(sawDestroyObjects);
        PAW_EXPECT_TRUE(sawFavoriteToy);
        prog.startRun(paw::GameMode::Escape, 8107u);
        // Nenhuma missao exclusiva de Resgate aparece no Modo Fuga
        for (int i = 0; i < prog.activeMissionCount(); ++i) {
            const paw::MissionKind k = prog.activeMissions()[static_cast<std::size_t>(i)].kind;
            PAW_EXPECT_TRUE(k != paw::MissionKind::OfferTreats);
            PAW_EXPECT_TRUE(k != paw::MissionKind::FastRescue);
        }

        std::vector<paw::GameplayEvent> evs;
        for (int i = 0; i < 50; ++i) {
            evs.push_back(paw::GameplayEvent(paw::GameplayEventType::CookieCollected));
        }
        paw::RunProgressSummary summary;
        summary.totalBiscuitsRun = 50;
        summary.distanceMetersRun = 320;
        summary.maxComboMultiplierRun = 3;
        summary.destroyedObjectsRun = 10;
        summary.powerUpsCollectedRun = 10;
        summary.runEnded = true;
        prog.processEvents(evs, summary);
        prog.markOnboardingCompleted(paw::GameMode::Escape);
        prog.finalizeRun(summary);

        PAW_EXPECT_TRUE(prog.achievements()[static_cast<std::size_t>(paw::AchievementId::FirstSteps)].unlocked);
        PAW_EXPECT_TRUE(prog.achievements()[static_cast<std::size_t>(paw::AchievementId::CookieLover)].unlocked);
        PAW_EXPECT_TRUE(prog.achievements()[static_cast<std::size_t>(paw::AchievementId::ComboMaster)].unlocked);
    }

    // Recarrega persistencia real
    {
        paw::ProgressionSystem reloaded(achPath);
        PAW_EXPECT_TRUE(reloaded.load());
        PAW_EXPECT_TRUE(reloaded.unlockedAchievementCount() >= 3);
        PAW_EXPECT_TRUE(reloaded.hasCompletedOnboarding(paw::GameMode::Escape));
    }

    // Arquivo corrompido cai em fallback seguro sem travar
    {
        std::ofstream corrupt(achPath.c_str(), std::ios::binary | std::ios::trunc);
        corrupt << "CORRUPT_HEADER_INVALID_DATA_12345\n";
    }
    {
        paw::ProgressionSystem safeFallback(achPath);
        PAW_EXPECT_FALSE(safeFallback.load());
        PAW_EXPECT_EQ(safeFallback.unlockedAchievementCount(), 0);
        PAW_EXPECT_EQ(static_cast<int>(safeFallback.achievements().size()), 8);
    }

    removeTempFile(achPath);
}
