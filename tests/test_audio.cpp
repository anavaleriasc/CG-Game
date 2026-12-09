#include "TestFramework.h"

#include "audio/AudioManager.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/SoundEvents.h"
#include "gameplay/World.h"

PAW_TEST(Audio_AllMappedWavAssetsExistAndHaveValidPcm16Header) {
    const int count = static_cast<int>(paw::SoundId::Count);
    PAW_EXPECT_EQ(count, 19);
    for (int i = 0; i < count; ++i) {
        const paw::SoundId id = static_cast<paw::SoundId>(i);
        const char* path = paw::defaultSoundAssetPath(id);
        PAW_EXPECT_TRUE(path != nullptr && path[0] != '\0');
        paw::WavHeaderInfo info;
        PAW_EXPECT_TRUE(paw::AudioManager::inspectWavFile(path, &info));
        PAW_EXPECT_TRUE(info.valid);
        PAW_EXPECT_EQ(info.audioFormat, 1u);
        PAW_EXPECT_EQ(info.bitsPerSample, 16u);
        PAW_EXPECT_TRUE(info.channels >= 1u);
        PAW_EXPECT_EQ(info.sampleRate, 44100u);
        PAW_EXPECT_TRUE(info.dataSize > 0u);
    }
}

PAW_TEST(Audio_HeadlessManagerCooldownMuteAndVolumeControl) {
    paw::AudioManager audio;
    PAW_EXPECT_TRUE(audio.init(true));
    PAW_EXPECT_TRUE(audio.isInitialized());
    PAW_EXPECT_EQ(audio.backend(), paw::AudioBackend::Null);
    PAW_EXPECT_EQ(audio.loadedAssetCount(), static_cast<int>(paw::SoundId::Count));

    // Disparo inicial aceito e segundo disparo imediato suprimido por cooldown
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::CookieCollect));
    PAW_EXPECT_FALSE(audio.play(paw::SoundId::CookieCollect));
    PAW_EXPECT_EQ(audio.playedCount(), 1);
    PAW_EXPECT_EQ(audio.suppressedByCooldownCount(), 1);

    // Apos passar o cooldown, novo disparo e aceito
    audio.update(paw::AudioManager::cooldownSeconds(paw::SoundId::CookieCollect) + 0.02f);
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::CookieCollect));
    PAW_EXPECT_EQ(audio.playedCount(), 2);

    // Mudo e volume
    PAW_EXPECT_TRUE(audio.toggleMute());
    PAW_EXPECT_TRUE(audio.isMuted());
    PAW_EXPECT_FALSE(audio.play(paw::SoundId::Jump));
    PAW_EXPECT_EQ(audio.suppressedByMuteCount(), 1);
    PAW_EXPECT_FALSE(audio.toggleMute());

    audio.setVolume(-0.5f);
    PAW_EXPECT_NEAR(audio.volume(), 0.0f, 1e-5f);
    PAW_EXPECT_FALSE(audio.play(paw::SoundId::Jump));

    audio.setVolume(1.5f);
    PAW_EXPECT_NEAR(audio.volume(), 1.0f, 1e-5f);
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::Jump));

    // Drenagem da fila de eventos sonoros
    paw::SoundEventQueue queue;
    queue.push(paw::SoundId::UiConfirm);
    queue.push(paw::SoundId::LaneSwitch);
    audio.consumeAndPlay(queue);
    PAW_EXPECT_EQ(queue.pending().size(), static_cast<std::size_t>(0));
    PAW_EXPECT_EQ(audio.playedCount(), 5);

    audio.shutdown();
    PAW_EXPECT_FALSE(audio.isInitialized());
}

PAW_TEST(Audio_GameEmitsExpectedSoundEventsForUiAndGameplay) {
    paw::Game game(
        "build/test_audio_highscore.dat",
        "build/test_audio_rescue.dat",
        "build/test_audio_achievements.dat"
    );
    game.init(20261209u);

    // 1. UI: navegacao, abertura e retorno
    game.menuMoveSelection(1);
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.menuGoBack();
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::UiNavigate) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::UiConfirm) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::UiBack) >= 1);

    // 2. Corrida Escape: inicio, faixa, salto, superpulo, agachar, biscoito, power-up, trampolim
    game.startGameWithSeed(paw::GameMode::Escape, 20261209u);
    game.skipOnboarding();
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::RunStart) >= 1);

    PAW_EXPECT_TRUE(game.movePlayerLeft());
    PAW_EXPECT_TRUE(game.jumpPlayer());
    PAW_EXPECT_TRUE(game.duckOrFastFallPlayer());
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::LaneSwitch) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::Jump) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::DuckSlide) >= 1);

    for (int i = 0; i < 60 && !game.player().isGrounded(); ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperJumpBoots);
    PAW_EXPECT_TRUE(game.jumpPlayer());
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::SuperJump) >= 1);
    for (int i = 0; i < 90 && !game.player().isGrounded(); ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutableOwnerForTest().setPositionAndSpeedForTest(
        paw::Vec3(0.0f, 0.0f, 30.0f),
        paw::config::kOwnerInitialSpeed
    );
    const paw::Vec3 pPos = game.player().position();
    const int pLane = game.player().currentLane();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
        paw::World::createCanonicalBiscuit(88101u, pLane, 0.50f, pPos.z - 0.5f)
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualPowerUp(
        paw::World::createCanonicalPowerUp(88102u, paw::PowerUpType::ProtectiveCollar, pLane, 0.50f, pPos.z - 0.8f)
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualTrampoline(
        paw::World::createCanonicalTrampoline(88103u, pLane, pPos.z - 1.2f, 0.0f)
    ));
    for (int i = 0; i < 20 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::CookieCollect) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::PowerUpCollect) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::Trampoline) >= 1);

    // 3. ShieldBreak e ObstacleDestroy
    for (int i = 0; i < 120 && !game.player().isGrounded(); ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::ProtectiveCollar);
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            88001u,
            paw::ObstacleType::HighBlocking,
            paw::ObstacleVisualStyle::HighBarrier,
            game.player().currentLane(),
            game.player().position().z - 0.9f,
            paw::GameMode::Escape
        )
    ));
    for (int i = 0; i < 15 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::ShieldBreak) >= 1);

    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_TRUE(game.activateMischiefMode());
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::MischiefActivate) >= 1);
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            88002u,
            paw::ObstacleType::LowJumpable,
            paw::ObstacleVisualStyle::Cone,
            game.player().currentLane(),
            game.player().position().z - 0.8f,
            paw::GameMode::Escape
        )
    ));
    for (int i = 0; i < 12 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::ObstacleDestroy) >= 1);

    // 4. Colisao grave -> ObstacleHit + GameOver + AchievementUnlock (FirstSteps)
    game.startGameWithSeed(paw::GameMode::Escape, 20261210u);
    game.skipOnboarding();
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            88003u,
            paw::ObstacleType::HighBlocking,
            paw::ObstacleVisualStyle::HighBarrier,
            game.player().currentLane(),
            game.player().position().z - 0.9f,
            paw::GameMode::Escape
        )
    ));
    for (int i = 0; i < 20 && game.state() == paw::GameState::Playing; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::ObstacleHit) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::GameOver) >= 1);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::AchievementUnlock) >= 1);

    // 5. Modo Resgate: chamado do cachorro + captura (Vitoria)
    game.startGameWithSeed(paw::GameMode::Rescue, 20261209u);
    game.skipOnboarding();
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 3.0f),
        game.player().longitudinalSpeed()
    );
    PAW_EXPECT_TRUE(game.callDogByName());
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::DogBark) >= 1);

    game.mutableDogAIForTest().setPositionAndSpeedForTest(
        paw::Vec3(game.player().position().x, 0.0f, game.player().position().z - 1.2f),
        game.player().longitudinalSpeed()
    );
    PAW_EXPECT_TRUE(game.attemptManualCapture());
    PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::Victory) >= 1);

    paw::AudioManager audio;
    PAW_EXPECT_TRUE(audio.init(true));
    audio.consumeAndPlay(game.mutableSoundEvents());
    PAW_EXPECT_EQ(game.soundEvents().pending().size(), static_cast<std::size_t>(0));
    audio.shutdown();
}
