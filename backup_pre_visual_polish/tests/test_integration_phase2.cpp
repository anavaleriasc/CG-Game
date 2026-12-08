#include "TestFramework.h"

#include <cmath>

#include "core/Game.h"

namespace {

int findNextSafeLaneForPlayer(const paw::Game& game) {
    const float playerZ = game.player().position().z;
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
            // Escolhe a proxima fileira a frente (considerando uma pequena margem traseira)
            const float distAhead = playerZ - rowZ;
            if (distAhead >= -1.2f && distAhead < bestDist) {
                bestDist = distAhead;
                bestSafeLane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
            }
        }
    }
    return bestSafeLane;
}

} // namespace

PAW_TEST(Integration_GameplayEquivalenceAcross30_60_120FPS) {
    auto runScenario = [](float frameDt, int& outScore, int& outBiscuits, float& outZ) {
        paw::Game g("");
        g.init(20261208u);
        g.startGame();
        const float duration = 5.0f;
        float elapsed = 0.0f;
        bool movedLeft = false;
        bool jumped = false;

        while (elapsed + 1e-6f < duration) {
            if (!movedLeft && elapsed >= 1.0f) {
                g.movePlayerLeft();
                movedLeft = true;
            }
            if (!jumped && elapsed >= 2.0f) {
                g.jumpPlayer();
                jumped = true;
            }
            const float dt = (elapsed + frameDt <= duration) ? frameDt : (duration - elapsed);
            g.advanceFrame(dt);
            elapsed += dt;
        }
        outScore = g.score();
        outBiscuits = g.biscuitsCollected();
        outZ = g.player().position().z;
    };

    int s30 = 0, s60 = 0, s120 = 0;
    int b30 = 0, b60 = 0, b120 = 0;
    float z30 = 0.0f, z60 = 0.0f, z120 = 0.0f;

    runScenario(1.0f / 30.0f, s30, b30, z30);
    runScenario(1.0f / 60.0f, s60, b60, z60);
    runScenario(1.0f / 120.0f, s120, b120, z120);

    // Equivalencia aproximada sob 30, 60 e 120 FPS (margem de 2 passos fixos)
    const float posTol = paw::config::kPlayerMaxBaseSpeed * paw::config::kFixedTimeStep * 2.0f;
    PAW_EXPECT_NEAR(z30, z60, posTol);
    PAW_EXPECT_NEAR(z120, z60, posTol);
    PAW_EXPECT_EQ(b30, b60);
    PAW_EXPECT_EQ(b120, b60);
    PAW_EXPECT_TRUE(std::abs(s30 - s60) <= 2);
    PAW_EXPECT_TRUE(std::abs(s120 - s60) <= 2);
}

PAW_TEST(Integration_ProlongedSessionStabilityAndCompleteReset) {
    paw::Game game("");
    game.init(8080u);
    game.startGame();

    // Simula sessao prolongada de 120 segundos (7.200 passos fixos) seguindo a rota segura
    // (adaptacao minima as regras da Fase 3 onde colisoes graves encerram a partida).
    for (int step = 0; step < 7200; ++step) {
        const int desiredLane = findNextSafeLaneForPlayer(game);
        if (game.player().targetLane() < desiredLane) {
            game.movePlayerRight();
        } else if (game.player().targetLane() > desiredLane) {
            game.movePlayerLeft();
        }
        if (game.player().isMischiefReady()) {
            game.activateMischiefMode();
        }

        game.fixedUpdate(paw::config::kFixedTimeStep);
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

        if ((step % 600) == 0) {
            PAW_EXPECT_EQ(game.world().segmentCount(), paw::config::kSegmentCount);
            PAW_EXPECT_TRUE(
                game.world().activeObstacleCount() <=
                paw::config::kSegmentCount * paw::config::kMaxObstaclesPerSegment
            );
            PAW_EXPECT_TRUE(
                game.world().activeBiscuitCount() <=
                paw::config::kSegmentCount * paw::config::kMaxBiscuitsPerSegment
            );
        }
    }

    // Dificuldade atingiu o teto (velocidade base maxima = 16 m/s) e pontuacao cresceu
    PAW_EXPECT_TRUE(game.distanceTraveled() > 800.0f);
    PAW_EXPECT_NEAR(game.difficultyFactor(), 1.0f, 1e-4f);
    PAW_EXPECT_NEAR(game.progressiveBaseSpeed(), paw::config::kPlayerMaxBaseSpeed, 1e-4f);
    PAW_EXPECT_TRUE(game.score() > 800);
    PAW_EXPECT_TRUE(game.world().recycledCount() > 40);

    // Reinicializacao completa da partida
    game.reset();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.score(), 0);
    PAW_EXPECT_EQ(game.biscuitsCollected(), 0);
    PAW_EXPECT_EQ(game.totalCollisions(), 0);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.difficultyFactor(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.player().position().z, 0.0f, 1e-5f);
    PAW_EXPECT_EQ(game.world().recycledCount(), 0);
}

PAW_TEST(Integration_CameraHighlightsProtagonistAndFollowsSmoothly) {
    paw::Game game("");
    game.init(9090u);
    game.startGame();

    // Camera principal fica mais proxima do cachorro do que a distancia inicial da tutora,
    // evitando que a tutora obstrua o primeiro plano.
    const float camDistBehindDog = game.camera().position().z - game.player().position().z;
    PAW_EXPECT_NEAR(camDistBehindDog, paw::config::kCamThirdPersonOffsetZ, 1e-4f);
    PAW_EXPECT_TRUE(camDistBehindDog < paw::config::kInitialChaseDistance);

    // HUD tecnico inicia desativado por padrao na Fase 2
    PAW_EXPECT_FALSE(game.renderOptions().debugOverlay);
    game.toggleDebugOverlay();
    PAW_EXPECT_TRUE(game.renderOptions().debugOverlay);

    // Deslocamento lateral e salto sao acompanhados suavemente sem saltos bruscos na camera
    game.movePlayerRight();
    game.jumpPlayer();
    const float initialCamY = game.camera().position().y;
    for (int i = 0; i < 15; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.camera().position().x > 0.0f);
    PAW_EXPECT_TRUE(game.camera().position().x < game.player().position().x);
    PAW_EXPECT_TRUE(game.camera().position().y >= initialCamY);
    PAW_EXPECT_TRUE((game.camera().position().y - initialCamY) < 0.6f);
}

PAW_TEST(Integration_CameraCyclesThreeModesWithDistinctPoses) {
    paw::Game game("");
    game.init(9091u);

    // Inicia em 3a Pessoa
    PAW_EXPECT_EQ(game.camera().mode(), paw::CameraMode::ThirdPerson);
    const paw::Vec3 thirdPos = game.camera().position();

    // Ciclo 1 -> Lateral (deslocada em +X para enquadrar cachorro e tutora lado a lado)
    PAW_EXPECT_EQ(game.cycleCameraMode(), paw::CameraMode::SideChase);
    const paw::Vec3 sidePos = game.camera().position();
    PAW_EXPECT_TRUE(sidePos.x > thirdPos.x + 5.0f);

    // Ciclo 2 -> Longe / Alta (mais alta em Y e mais recuada em +Z que a tutora inicial)
    PAW_EXPECT_EQ(game.cycleCameraMode(), paw::CameraMode::HighOverview);
    const paw::Vec3 highPos = game.camera().position();
    PAW_EXPECT_TRUE(highPos.y > thirdPos.y + 4.0f);
    PAW_EXPECT_TRUE(highPos.z > paw::config::kInitialChaseDistance + 3.0f);
    PAW_EXPECT_EQ(game.hudSnapshot().cameraMode, paw::CameraMode::HighOverview);

    // Reinicio preserva o modo de camera escolhido pelo jogador
    game.startGame();
    PAW_EXPECT_EQ(game.camera().mode(), paw::CameraMode::HighOverview);

    // Ciclo 3 -> retorna a 3a Pessoa
    PAW_EXPECT_EQ(game.cycleCameraMode(), paw::CameraMode::ThirdPerson);
}
