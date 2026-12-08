#include "TestFramework.h"

#include "core/GameConfig.h"
#include "gameplay/Player.h"

PAW_TEST(Player_LongitudinalRunAndSpeedIndependence) {
    paw::Player p60;
    p60.reset();
    for (int i = 0; i < 60; ++i) {
        p60.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
    }

    paw::Player p120;
    p120.reset();
    for (int i = 0; i < 120; ++i) {
        p120.update(1.0f / 120.0f, paw::config::kPlayerInitialSpeed, false);
    }

    PAW_EXPECT_NEAR(p60.position().z, -paw::config::kPlayerInitialSpeed, 1e-3f);
    PAW_EXPECT_NEAR(p60.position().z, p120.position().z, 1e-3f);
}

PAW_TEST(Player_LaneChangesBoundsInterpolationAndMidTransitionReversal) {
    paw::Player p;
    p.reset();

    PAW_EXPECT_EQ(p.currentLane(), 0);
    PAW_EXPECT_EQ(p.targetLane(), 0);

    // Move para esquerda: nao deve teletransportar no primeiro passo
    PAW_EXPECT_TRUE(p.moveLeft());
    PAW_EXPECT_EQ(p.targetLane(), -1);
    p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
    PAW_EXPECT_TRUE(p.position().x < 0.0f && p.position().x > paw::config::laneToWorldX(-1));

    // Limite lateral esquerdo bloqueia movimento alem de -1
    PAW_EXPECT_FALSE(p.moveLeft());
    PAW_EXPECT_EQ(p.targetLane(), -1);

    // Altera direcao no meio da transicao de volta para o centro e depois direita
    PAW_EXPECT_TRUE(p.moveRight());
    PAW_EXPECT_EQ(p.targetLane(), 0);
    p.update(0.05f, paw::config::kPlayerInitialSpeed, false);
    PAW_EXPECT_TRUE(p.moveRight());
    PAW_EXPECT_EQ(p.targetLane(), 1);
    PAW_EXPECT_FALSE(p.moveRight()); // Limite direito (+1)

    // Avanca tempo suficiente (~0.40s) para completar a interpolacao ate a faixa +1
    for (int i = 0; i < 30; ++i) {
        p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
    }
    PAW_EXPECT_NEAR(p.position().x, paw::config::laneToWorldX(1), 1e-4f);
    PAW_EXPECT_EQ(p.currentLane(), 1);
}

PAW_TEST(Player_JumpGravityGroundContactAndNoDoubleJump) {
    paw::Player p;
    p.reset();

    PAW_EXPECT_TRUE(p.isGrounded());
    PAW_EXPECT_TRUE(p.jump());
    PAW_EXPECT_FALSE(p.isGrounded());
    PAW_EXPECT_TRUE(p.isJumping());

    // Salto duplo estritamente bloqueado no ar
    PAW_EXPECT_FALSE(p.jump());

    float maxHeight = 0.0f;
    float maxAabbBottom = 0.0f;
    for (int i = 0; i < 80; ++i) {
        p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
        if (p.position().y > maxHeight) {
            maxHeight = p.position().y;
            maxAabbBottom = p.bounds().min.y;
        }
    }

    // Deve superar confortavelmente obstaculos baixos (~0.72m) e retornar ao solo (Y=0)
    PAW_EXPECT_TRUE(maxHeight > 1.6f);
    PAW_EXPECT_TRUE(maxAabbBottom > paw::config::kLowObstacleHeight);
    PAW_EXPECT_TRUE(p.isGrounded());
    PAW_EXPECT_FALSE(p.isJumping());
    PAW_EXPECT_NEAR(p.position().y, 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(p.verticalVelocity(), 0.0f, 1e-5f);
}

PAW_TEST(Player_DuckHeightCeilingLockAndFastFallSeparation) {
    paw::Player p;
    p.reset();

    PAW_EXPECT_NEAR(p.bounds().size().y, paw::config::kPlayerNormalHeight, 1e-4f);
    PAW_EXPECT_TRUE(p.startDuck());
    PAW_EXPECT_TRUE(p.isDucking());
    PAW_EXPECT_NEAR(p.bounds().size().y, paw::config::kPlayerDuckHeight, 1e-4f);

    // Mesmo apos expirar o tempo do agachamento (1.2s > 0.75s), permanece agachado sob teto
    for (int i = 0; i < 72; ++i) {
        p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, true);
    }
    PAW_EXPECT_TRUE(p.isDucking());
    PAW_EXPECT_NEAR(p.bounds().size().y, paw::config::kPlayerDuckHeight, 1e-4f);
    PAW_EXPECT_FALSE(p.jump()); // Nao pode saltar enquanto teto bloqueia

    // Ao sair de baixo do obstaculo suspenso, retorna a altura normal
    p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
    PAW_EXPECT_FALSE(p.isDucking());
    PAW_EXPECT_NEAR(p.bounds().size().y, paw::config::kPlayerNormalHeight, 1e-4f);

    // Fast-fall separado do agachamento: no chao nao ativa; no ar acelera a descida
    PAW_EXPECT_FALSE(p.triggerFastFall());
    PAW_EXPECT_TRUE(p.jump());
    PAW_EXPECT_FALSE(p.startDuck()); // Nao agacha no ar
    PAW_EXPECT_TRUE(p.triggerFastFall());
    PAW_EXPECT_TRUE(p.isFastFalling());
    PAW_EXPECT_FALSE(p.isDucking());

    int airSteps = 0;
    while (!p.isGrounded() && airSteps < 60) {
        p.update(1.0f / 60.0f, paw::config::kPlayerInitialSpeed, false);
        ++airSteps;
    }
    PAW_EXPECT_TRUE(p.isGrounded());
    PAW_EXPECT_FALSE(p.isFastFalling());
    PAW_EXPECT_TRUE(airSteps < 30); // Aterrissa bem mais rapido que salto normal (~44 passos)
}

PAW_TEST(Player_ResetRestoresInitialState) {
    paw::Player p;
    p.reset();
    p.moveRight();
    p.addEnergy(100.0f);
    p.activateMischiefMode();
    p.applyCollisionPenalty();
    for (int i = 0; i < 20; ++i) {
        p.update(1.0f / 60.0f, paw::config::kPlayerMaxBaseSpeed, false);
    }

    p.reset();
    PAW_EXPECT_NEAR(p.position().x, 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(p.position().y, 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(p.position().z, 0.0f, 1e-5f);
    PAW_EXPECT_EQ(p.currentLane(), 0);
    PAW_EXPECT_EQ(p.targetLane(), 0);
    PAW_EXPECT_TRUE(p.isGrounded());
    PAW_EXPECT_FALSE(p.isDucking());
    PAW_EXPECT_FALSE(p.isRecovering());
    PAW_EXPECT_FALSE(p.isMischiefActive());
    PAW_EXPECT_NEAR(p.energy(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(p.longitudinalSpeed(), paw::config::kPlayerInitialSpeed, 1e-4f);
}
