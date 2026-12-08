#include "TestFramework.h"

#include <limits>

#include "core/FixedTimestep.h"
#include "core/Game.h"

PAW_TEST(GameLoop_AccumulationAndFixedStep) {
    paw::FixedTimestep ts(1.0f / 60.0f, 0.05f, 5);

    // 8 ms nao completa 1 passo de 16.67 ms
    PAW_EXPECT_EQ(ts.consumeSteps(0.008f), 0);
    PAW_EXPECT_NEAR(ts.accumulator(), 0.008f, 1e-5f);

    // Mais 10 ms totaliza 18 ms -> 1 passo fixo e resto ~1.333 ms
    PAW_EXPECT_EQ(ts.consumeSteps(0.010f), 1);
    PAW_EXPECT_EQ(ts.totalStepsExecuted(), 1);
    PAW_EXPECT_NEAR(ts.accumulator(), 0.018f - (1.0f / 60.0f), 1e-4f);

    // Deltas negativos, zero ou NaN sao ignorados com seguranca
    PAW_EXPECT_EQ(ts.consumeSteps(0.0f), 0);
    PAW_EXPECT_EQ(ts.consumeSteps(-1.0f), 0);
    PAW_EXPECT_EQ(ts.consumeSteps(std::numeric_limits<float>::quiet_NaN()), 0);
}

PAW_TEST(GameLoop_LargeDeltaClampingAndMaxSubSteps) {
    paw::FixedTimestep ts(1.0f / 60.0f, 0.05f, 5);

    // Simula retorno apos minimizar janela (delta enorme de 3.0 segundos -> clamped para 0.05s)
    const int steps = ts.consumeSteps(3.0f);
    PAW_EXPECT_EQ(ts.clampedDeltaCount(), 1);
    // Conservacao exata de tempo limitado a 0.05s sem salto de 180 passos
    PAW_EXPECT_TRUE(steps >= 2 && steps <= 3);
    PAW_EXPECT_TRUE(steps <= ts.maxSubSteps());
    PAW_EXPECT_NEAR(
        static_cast<float>(steps) * ts.fixedDt() + ts.accumulator(),
        ts.maxFrameDelta(),
        1e-5f
    );

    // Verifica tambem o teto de maxSubSteps quando maxFrameDelta permite mais passos
    paw::FixedTimestep tsCapped(1.0f / 60.0f, 0.50f, 4);
    const int cappedSteps = tsCapped.consumeSteps(0.50f);
    PAW_EXPECT_EQ(cappedSteps, 4);
    PAW_EXPECT_TRUE(tsCapped.accumulator() <= tsCapped.fixedDt() + 1e-5f);
}

PAW_TEST(GameLoop_PauseDoesNotAdvanceOrBurst) {
    paw::Game game("");
    game.init();
    game.startGame();

    const float initialZ = game.playerProxy().position.z;
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Paused);

    // Avanca varios quadros pausado: nenhum passo pode ser executado
    for (int i = 0; i < 30; ++i) {
        PAW_EXPECT_EQ(game.advanceFrame(0.0166667f), 0);
    }
    PAW_EXPECT_NEAR(game.playerProxy().position.z, initialZ, 1e-6f);

    // Ao despausar, o primeiro quadro executa apenas o tempo daquele quadro
    game.togglePause();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    const int stepsOnResume = game.advanceFrame(1.0f / 60.0f);
    PAW_EXPECT_EQ(stepsOnResume, 1);
}

PAW_TEST(GameLoop_FrameRateIndependenceAcross30_60_120_AndVariableFPS) {
    const float totalDuration = 3.0f; // 3 segundos simulados

    auto simulateAtDt = [totalDuration](float frameDt) -> paw::Vec3 {
        paw::Game g("");
        g.init();
        g.startGame();
        float elapsed = 0.0f;
        while (elapsed + 1e-6f < totalDuration) {
            const float dt = (elapsed + frameDt <= totalDuration) ? frameDt : (totalDuration - elapsed);
            g.advanceFrame(dt);
            elapsed += dt;
        }
        return g.playerProxy().position;
    };

    const paw::Vec3 pos30 = simulateAtDt(1.0f / 30.0f);
    const paw::Vec3 pos60 = simulateAtDt(1.0f / 60.0f);
    const paw::Vec3 pos120 = simulateAtDt(1.0f / 120.0f);

    // Simulacao com taxa variavel alternando entre ~33ms, ~11ms e ~22ms
    paw::Game varGame("");
    varGame.init();
    varGame.startGame();
    const float pattern[3] = {0.033f, 0.011f, 0.022f};
    float elapsed = 0.0f;
    int idx = 0;
    while (elapsed + 1e-6f < totalDuration) {
        float dt = pattern[idx % 3];
        if (elapsed + dt > totalDuration) {
            dt = totalDuration - elapsed;
        }
        varGame.advanceFrame(dt);
        elapsed += dt;
        ++idx;
    }
    const paw::Vec3 posVar = varGame.playerProxy().position;

    // Tolerancia de no maximo 1 passo fixo (11.0 m/s * 1/60s ~ 0.184m)
    const float maxStepTolerance = paw::config::kPlayerInitialSpeed * paw::config::kFixedTimeStep + 0.01f;
    PAW_EXPECT_NEAR(pos30.z, pos60.z, maxStepTolerance);
    PAW_EXPECT_NEAR(pos120.z, pos60.z, maxStepTolerance);
    PAW_EXPECT_NEAR(posVar.z, pos60.z, maxStepTolerance);
}
