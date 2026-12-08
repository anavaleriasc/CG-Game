#include "TestFramework.h"

#include <cstdio>
#include <fstream>

#include "core/Game.h"
#include "core/HighScore.h"

PAW_TEST(Collectibles_SingleCollectionScoreAndEnergyCap) {
    paw::Game game(""); // Sem persistencia em disco durante teste unitario
    game.init(555u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Coloca 12 biscoitos na faixa central para testar coleta unica, pontuacao e teto 100
    for (int i = 0; i < 12; ++i) {
        const float z = -3.0f - static_cast<float>(i) * 1.6f;
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualBiscuit(
            paw::World::createCanonicalBiscuit(static_cast<std::uint64_t>(9000 + i), 0, 0.36f, z)
        ));
    }

    // Corre ~25m em passos fixos de 1/60s (~3.2 segundos)
    for (int i = 0; i < 195; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(game.biscuitsCollected(), 12);
    // Energia deve parar exatamente no teto (100.0), nunca exceder
    PAW_EXPECT_NEAR(game.player().energy(), paw::config::kEnergyMax, 1e-5f);
    PAW_EXPECT_TRUE(game.player().isMischiefReady());

    // Pontuacao = floor(distancia) + 10 * biscoitos
    const int expectedScore = static_cast<int>(std::floor(game.distanceTraveled())) +
                              game.biscuitsCollected() * paw::config::kBiscuitScorePoints;
    PAW_EXPECT_EQ(game.score(), expectedScore);
    PAW_EXPECT_TRUE(game.score() >= 120);
}

PAW_TEST(MischiefMode_ActivationDurationExpirationAndNoStacking) {
    paw::Game game("");
    game.init(666u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    // Energia insuficiente -> ativacao bloqueada
    PAW_EXPECT_FALSE(game.activateMischiefMode());
    game.mutablePlayerForTest().addEnergy(90.0f);
    PAW_EXPECT_FALSE(game.activateMischiefMode());

    // Completa energia (100) -> ativacao valida
    game.mutablePlayerForTest().addEnergy(10.0f);
    PAW_EXPECT_TRUE(game.player().isMischiefReady());
    PAW_EXPECT_TRUE(game.activateMischiefMode());

    // Consome toda a energia e ativa efeito por 4.0s com multiplicador 1.30
    PAW_EXPECT_NEAR(game.player().energy(), 0.0f, 1e-5f);
    PAW_EXPECT_TRUE(game.player().isMischiefActive());
    PAW_EXPECT_NEAR(game.player().mischiefTimeRemaining(), paw::config::kMischiefDuration, 1e-4f);

    // Nao permite ativacao simultanea nem ganho de energia durante o efeito
    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_NEAR(game.player().energy(), 0.0f, 1e-5f);
    PAW_EXPECT_FALSE(game.activateMischiefMode());

    // Verifica velocidade impulsionada (1.30x da velocidade base progressiva)
    game.fixedUpdate(paw::config::kFixedTimeStep);
    const float expectedBoosted = game.progressiveBaseSpeed() * paw::config::kMischiefSpeedMultiplier;
    PAW_EXPECT_NEAR(game.player().longitudinalSpeed(), expectedBoosted, 0.05f);

    // Nao concede invulnerabilidade: penalidade de colisao continua reduzindo 40%
    game.mutablePlayerForTest().applyCollisionPenalty();
    PAW_EXPECT_TRUE(game.player().isRecovering());
    const float expectedPenalized = game.player().baseSpeed() *
                                    paw::config::kMischiefSpeedMultiplier *
                                    paw::config::kCollisionSpeedMultiplier;
    PAW_EXPECT_NEAR(game.player().longitudinalSpeed(), expectedPenalized, 0.05f);

    // Avanca alem de 4.0 segundos -> efeito expira e velocidade retorna ao normal
    for (int i = 0; i < 250; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_FALSE(game.player().isMischiefActive());
    PAW_EXPECT_FALSE(game.player().isRecovering());
    PAW_EXPECT_NEAR(game.player().longitudinalSpeed(), game.progressiveBaseSpeed(), 0.05f);
}

PAW_TEST(MischiefMode_PauseAndResetIntegrity) {
    paw::Game game("");
    game.init(777u);
    game.startGame();
    game.mutableWorldForTest().clearAllGameplayEntities();

    game.mutablePlayerForTest().addEnergy(100.0f);
    PAW_EXPECT_TRUE(game.activateMischiefMode());
    for (int i = 0; i < 30; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }

    const float timeBeforePause = game.player().mischiefTimeRemaining();
    const int scoreBeforePause = game.score();
    const float distBeforePause = game.distanceTraveled();

    // Em pausa, temporizadores e pontuacao nao podem avancar
    game.togglePause();
    PAW_EXPECT_FALSE(game.movePlayerLeft());
    PAW_EXPECT_FALSE(game.jumpPlayer());
    for (int i = 0; i < 120; ++i) {
        game.advanceFrame(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_NEAR(game.player().mischiefTimeRemaining(), timeBeforePause, 1e-5f);
    PAW_EXPECT_EQ(game.score(), scoreBeforePause);
    PAW_EXPECT_NEAR(game.distanceTraveled(), distBeforePause, 1e-5f);

    // Reinicializacao limpa todos os estados e efeitos
    game.reset();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.score(), 0);
    PAW_EXPECT_EQ(game.biscuitsCollected(), 0);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.player().energy(), 0.0f, 1e-5f);
    PAW_EXPECT_FALSE(game.player().isMischiefActive());
}

PAW_TEST(HighScore_PersistenceAndCorruptFallback) {
    const std::string testPath = "build/test_highscore_tmp.dat";
    std::remove(testPath.c_str());

    // Arquivo ausente -> fallback seguro para 0
    {
        paw::HighScore hs(testPath);
        PAW_EXPECT_EQ(hs.load(), 0);
        PAW_EXPECT_TRUE(hs.updateBestInMemory(350));
        PAW_EXPECT_FALSE(hs.updateBestInMemory(200)); // Nao regride
        PAW_EXPECT_TRUE(hs.save());
    }

    // Recarregamento preserva recorde salvo
    {
        paw::HighScore hs(testPath);
        PAW_EXPECT_EQ(hs.load(), 350);
    }

    // Arquivo corrompido -> fallback seguro para 0 sem encerrar abruptamente
    {
        std::ofstream corrupt(testPath.c_str(), std::ios::trunc);
        corrupt << "corrompido_xyz\n";
    }
    {
        paw::HighScore hs(testPath);
        PAW_EXPECT_EQ(hs.load(), 0);
    }

    std::remove(testPath.c_str());
}
