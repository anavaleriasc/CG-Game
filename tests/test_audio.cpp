#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

#include "TestFramework.h"

#include "audio/AudioManager.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/SoundEvents.h"
#include "gameplay/World.h"

PAW_TEST(Audio_AllMappedWavAssetsExistAndHaveValidPcm16Header) {
    const int count = static_cast<int>(paw::SoundId::Count);
    PAW_EXPECT_EQ(count, 20);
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
        PAW_EXPECT_TRUE(info.sampleRate == 44100u || info.sampleRate == 48000u);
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
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::UiNavigate));
    PAW_EXPECT_FALSE(audio.play(paw::SoundId::UiNavigate));
    PAW_EXPECT_EQ(audio.playedCount(), 1);
    PAW_EXPECT_EQ(audio.suppressedByCooldownCount(), 1);

    // Apos passar o cooldown, novo disparo e aceito
    audio.update(paw::AudioManager::cooldownSeconds(paw::SoundId::UiNavigate) + 0.02f);
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::UiNavigate));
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

PAW_TEST(Audio_RapidCollectionsAreNeverSuppressedByCooldown) {
    paw::AudioManager audio;
    PAW_EXPECT_TRUE(audio.init(true));
    for (int i = 0; i < 12; ++i) {
        PAW_EXPECT_TRUE(audio.play(paw::SoundId::CookieCollect));
        PAW_EXPECT_TRUE(audio.play(paw::SoundId::PowerUpCollect));
    }
    PAW_EXPECT_EQ(audio.playedCount(), 24);
    PAW_EXPECT_EQ(audio.suppressedByCooldownCount(), 0);
}

PAW_TEST(Audio_PowerUpTypesEmitTheirCollectionSounds) {
    const paw::PowerUpType types[] = {
        paw::PowerUpType::ProtectiveCollar, paw::PowerUpType::SuperJumpBoots,
        paw::PowerUpType::SuperScent, paw::PowerUpType::FavoriteToy
    };
    paw::Game game("build/test_audio_all_powerups_score.dat",
                   "build/test_audio_all_powerups_rescue.dat",
                   "build/test_audio_all_powerups_achievements.dat");
    game.init(20261209u);
    for (int i = 0; i < 4; ++i) {
        game.startGameWithSeed(i == 3 ? paw::GameMode::Rescue : paw::GameMode::Escape,
                               20261209u);
        game.skipOnboarding();
        game.mutableWorldForTest().clearAllGameplayEntities();
        const paw::Vec3 pos = game.player().position();
        const paw::SoundId expected = i == 0 ? paw::SoundId::ShieldCollect : paw::SoundId::PowerUpCollect;
        const int before = game.soundEvents().emittedCount(expected);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualPowerUp(
            paw::World::createCanonicalPowerUp(88900u + i, types[i],
                game.player().currentLane(), 0.50f, pos.z - 0.5f)));
        for (int step = 0; step < 10; ++step) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.soundEvents().emittedCount(expected), before + 1);
        PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::ShieldBreak), 0);
    }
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
    PAW_EXPECT_TRUE(game.soundEvents().emittedCount(paw::SoundId::ShieldCollect) >= 1);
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

PAW_TEST(Audio_IntroCutsceneEmitsTwoDogBarksOnButterflySightAndChase) {
    paw::Game game("", "", "");
    game.init(20261211u);

    game.startGameWithSeedAndIntro(paw::GameMode::Escape, 20261211u);
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 0);

    // Avanca ate 1.55s (imediatamente antes de o cachorro avistar a borboleta em 1.60s): 0 latidos
    const float dt = 0.05f;
    for (int step = 0; step < 31; ++step) {
        game.advanceFrame(dt);
    }
    PAW_EXPECT_TRUE(game.introAnimTime() < paw::config::kIntroPhase1WalkEnd);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 0);

    // Ao cruzar kIntroPhase1WalkEnd (1.60s), cachorro ve a borboleta e emite 1o latido
    game.advanceFrame(dt);
    game.advanceFrame(dt);
    PAW_EXPECT_TRUE(game.introAnimTime() >= paw::config::kIntroPhase1WalkEnd);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 1);

    // Avanca ate 2.80s (antes de romper a guia em 2.85s): ainda 1 latido
    for (int step = 0; step < 23; ++step) {
        game.advanceFrame(dt);
    }
    PAW_EXPECT_TRUE(game.introAnimTime() < paw::config::kIntroPhase2AttentionEnd);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 1);

    // Ao cruzar kIntroPhase2AttentionEnd (2.85s), cachorro dispara atras da borboleta e emite 2o latido
    game.advanceFrame(dt);
    game.advanceFrame(dt);
    PAW_EXPECT_TRUE(game.introAnimTime() >= paw::config::kIntroPhase2AttentionEnd);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 2);

    // Ate o fim da cutscene (5.20s) e entrada em Playing, os latidos nao repetem em loop
    for (int step = 0; step < 50; ++step) {
        game.advanceFrame(dt);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 2);

    // Pular a cutscene antes de 1.60s nao dispara latidos atrasados ao entrar em Playing
    game.startGameWithSeedAndIntro(paw::GameMode::Rescue, 20261212u);
    for (int step = 0; step < 20; ++step) {
        game.advanceFrame(dt);
    }
    game.skipIntroCutscene();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 2);

    // Nova cutscene completa emite novamente exatamente 2 latidos (total acumulado = 4)
    game.startGameWithSeedAndIntro(paw::GameMode::Escape, 20261213u);
    for (int step = 0; step < 110; ++step) {
        game.advanceFrame(dt);
    }
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 4);

    // Selecao de cachorro tambem dispara latido quando troca de raca
    game.returnToMenu();
    game.cycleSelectedDog(1);
    PAW_EXPECT_EQ(game.soundEvents().emittedCount(paw::SoundId::DogBark), 5);
}

PAW_TEST(Audio_VolumeStepsInMemoryScalingAndGamePersistence) {
    paw::AudioManager audio;
    PAW_EXPECT_TRUE(audio.init(true));
    PAW_EXPECT_EQ(audio.volumePercent(), 80);

    audio.stepVolumeDown();
    PAW_EXPECT_EQ(audio.volumePercent(), 70);
    for (int i = 0; i < 10; ++i) {
        audio.stepVolumeDown();
    }
    PAW_EXPECT_EQ(audio.volumePercent(), 0);
    PAW_EXPECT_FALSE(audio.play(paw::SoundId::DogBark));

    audio.setMuted(true);
    PAW_EXPECT_TRUE(audio.isMuted());
    // Aumentar volume desmuta e sobe 1 passo (0% -> 10%)
    audio.stepVolumeUp();
    PAW_EXPECT_FALSE(audio.isMuted());
    PAW_EXPECT_EQ(audio.volumePercent(), 10);
    PAW_EXPECT_TRUE(audio.play(paw::SoundId::DogBark));

    // Atenuacao PCM 16-bit em memoria nao altera o arquivo .wav em disco
    paw::WavHeaderInfo info;
    PAW_EXPECT_TRUE(paw::AudioManager::inspectWavFile("assets/audio/dragon-studio-dog-bark-382732.wav", &info));
    std::ifstream in("assets/audio/dragon-studio-dog-bark-382732.wav", std::ios::binary | std::ios::ate);
    PAW_EXPECT_TRUE(in.is_open());
    const std::streamoff fileSize = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> raw(static_cast<std::size_t>(fileSize));
    PAW_EXPECT_TRUE(static_cast<bool>(in.read(reinterpret_cast<char*>(&raw[0]), fileSize)));

    std::vector<std::uint8_t> halfScaled;
    PAW_EXPECT_TRUE(paw::AudioManager::scaleWavPcm16Buffer(raw, info, 0.50f, halfScaled));
    PAW_EXPECT_EQ(halfScaled.size(), raw.size());
    std::int64_t origAbsSum = 0;
    std::int64_t halfAbsSum = 0;
    const std::size_t endPos = std::min<std::size_t>(
        raw.size(),
        static_cast<std::size_t>(info.dataOffset) + static_cast<std::size_t>(info.dataSize)
    );
    for (std::size_t p = info.dataOffset; p + 1u < endPos; p += 2u) {
        const std::int16_t s0 = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(raw[p]) | (static_cast<std::uint16_t>(raw[p + 1u]) << 8)
        );
        const std::int16_t s1 = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(halfScaled[p]) | (static_cast<std::uint16_t>(halfScaled[p + 1u]) << 8)
        );
        origAbsSum += std::abs(static_cast<int>(s0));
        halfAbsSum += std::abs(static_cast<int>(s1));
    }
    PAW_EXPECT_TRUE(origAbsSum > 0);
    PAW_EXPECT_TRUE(halfAbsSum > 0);
    PAW_EXPECT_TRUE(halfAbsSum < (origAbsSum * 55) / 100);
    PAW_EXPECT_TRUE(halfAbsSum > (origAbsSum * 45) / 100);

    std::vector<std::uint8_t> zeroScaled;
    PAW_EXPECT_TRUE(paw::AudioManager::scaleWavPcm16Buffer(raw, info, 0.0f, zeroScaled));
    std::int64_t zeroAbsSum = 0;
    for (std::size_t p = info.dataOffset; p + 1u < endPos; p += 2u) {
        const std::int16_t sz = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(zeroScaled[p]) | (static_cast<std::uint16_t>(zeroScaled[p + 1u]) << 8)
        );
        zeroAbsSum += std::abs(static_cast<int>(sz));
    }
    PAW_EXPECT_EQ(zeroAbsSum, static_cast<std::int64_t>(0));

    // Estado de volume e mudo no Game persiste entre partidas e retorno ao menu
    paw::Game game("", "", "");
    game.init(20261214u);
    PAW_EXPECT_EQ(game.hudSnapshot().audioVolumePercent, 80);
    PAW_EXPECT_FALSE(game.hudSnapshot().audioMuted);

    game.stepAudioVolumeDown();
    game.stepAudioVolumeDown();
    PAW_EXPECT_TRUE(game.toggleAudioMute());
    PAW_EXPECT_EQ(game.hudSnapshot().audioVolumePercent, 60);
    PAW_EXPECT_TRUE(game.hudSnapshot().audioMuted);

    game.startGameWithSeed(paw::GameMode::Escape, 20261214u);
    game.reset();
    game.returnToMenu();
    PAW_EXPECT_EQ(game.hudSnapshot().audioVolumePercent, 60);
    PAW_EXPECT_TRUE(game.hudSnapshot().audioMuted);

    game.stepAudioVolumeUp();
    PAW_EXPECT_EQ(game.hudSnapshot().audioVolumePercent, 70);
    PAW_EXPECT_FALSE(game.hudSnapshot().audioMuted);

    audio.shutdown();
}
