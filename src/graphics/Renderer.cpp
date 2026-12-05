#include "graphics/Renderer.h"

#include <cmath>

#include <GL/freeglut.h>
#include <GL/glu.h>

namespace paw {

namespace {

struct ColorRGB {
    float r;
    float g;
    float b;
};

const ColorRGB kSkyColor = {0.76f, 0.88f, 0.97f};

const ColorRGB kHouseWallPalette[5] = {
    {0.96f, 0.90f, 0.78f}, // Creme aconchegante
    {0.95f, 0.80f, 0.72f}, // Pessego pastel
    {0.78f, 0.88f, 0.95f}, // Azul ceu suave
    {0.80f, 0.92f, 0.82f}, // Menta clara
    {0.90f, 0.84f, 0.94f}  // Lavanda suave
};

const ColorRGB kHouseRoofPalette[4] = {
    {0.76f, 0.36f, 0.28f}, // Terracota
    {0.34f, 0.44f, 0.56f}, // Azul ardosia
    {0.80f, 0.48f, 0.32f}, // Telha coral
    {0.38f, 0.54f, 0.42f}  // Verde musgo
};

const ColorRGB kFoliagePalette[3] = {
    {0.32f, 0.62f, 0.34f},
    {0.40f, 0.68f, 0.36f},
    {0.28f, 0.56f, 0.38f}
};

const ColorRGB kCarPalette[4] = {
    {0.84f, 0.32f, 0.30f}, // Vermelho cozy
    {0.30f, 0.56f, 0.82f}, // Azul ceu
    {0.92f, 0.72f, 0.26f}, // Amarelo mostarda
    {0.42f, 0.72f, 0.58f}  // Verde menta
};

} // namespace

Renderer::Renderer()
    : viewportWidth_(config::kWindowWidth),
      viewportHeight_(config::kWindowHeight),
      hud_() {}

void Renderer::init() {
    glClearColor(kSkyColor.r, kSkyColor.g, kSkyColor.b, 1.0f);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    const GLfloat matSpecular[4] = {0.18f, 0.18f, 0.18f, 1.0f};
    glMaterialfv(GL_FRONT, GL_SPECULAR, matSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, 18.0f);

    const GLfloat globalAmbient[4] = {0.30f, 0.30f, 0.34f, 1.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);

    glShadeModel(GL_SMOOTH);
}

void Renderer::reshape(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    viewportWidth_ = width;
    viewportHeight_ = height;
    glViewport(0, 0, viewportWidth_, viewportHeight_);
}

void Renderer::render(const Game& game) const {
    if (viewportWidth_ <= 0 || viewportHeight_ <= 0) {
        return;
    }

    const RenderDebugOptions& options = game.renderOptions();

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glShadeModel(options.smoothShading ? GL_SMOOTH : GL_FLAT);

    applyProjection(game.camera());
    applyCamera(game.camera());
    setupLighting(options);
    setupFog(options);

    drawWorld(game.world(), game.biscuitAnimTime());
    drawDogProxy(game.dogRenderState());
    drawOwnerProxy(game.ownerRenderState());

    if (options.debugOverlay) {
        drawDebugOverlay3D(game);
    }

    // HUD 2D independente da camera 3D
    hud_.render(game.hudSnapshot(), viewportWidth_, viewportHeight_);

    // Vitrine 3D na tela de selecao de cachorro (reutiliza o mesmo drawDogProxy)
    if (game.state() == GameState::Menu && game.menuScreen() == MenuScreen::DogSelect) {
        drawDogSelectPreview3D(game);
    }

    glutSwapBuffers();
}

void Renderer::applyProjection(const Camera& camera) const {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(
        static_cast<double>(camera.fovY()),
        static_cast<double>(camera.aspect()),
        static_cast<double>(camera.nearPlane()),
        static_cast<double>(camera.farPlane())
    );
}

void Renderer::applyCamera(const Camera& camera) const {
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const Vec3& eye = camera.position();
    const Vec3& center = camera.target();
    const Vec3& up = camera.up();
    gluLookAt(
        static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z),
        static_cast<double>(center.x), static_cast<double>(center.y), static_cast<double>(center.z),
        static_cast<double>(up.x), static_cast<double>(up.y), static_cast<double>(up.z)
    );
}

void Renderer::setupLighting(const RenderDebugOptions& options) const {
    if (!options.lightingEnabled) {
        glDisable(GL_LIGHTING);
        glDisable(GL_LIGHT0);
        glDisable(GL_LIGHT1);
        return;
    }

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);

    const GLfloat sunDir[4] = {0.55f, 0.85f, 0.45f, 0.0f};
    const GLfloat sunDiffuse[4] = {0.98f, 0.93f, 0.84f, 1.0f};
    const GLfloat sunAmbient[4] = {0.16f, 0.15f, 0.14f, 1.0f};
    const GLfloat sunSpecular[4] = {0.32f, 0.30f, 0.26f, 1.0f};

    glLightfv(GL_LIGHT0, GL_POSITION, sunDir);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, sunDiffuse);
    glLightfv(GL_LIGHT0, GL_AMBIENT, sunAmbient);
    glLightfv(GL_LIGHT0, GL_SPECULAR, sunSpecular);

    const GLfloat fillDir[4] = {-0.65f, 0.42f, -0.50f, 0.0f};
    const GLfloat fillDiffuse[4] = {0.26f, 0.34f, 0.46f, 1.0f};
    const GLfloat fillAmbient[4] = {0.06f, 0.08f, 0.10f, 1.0f};
    const GLfloat fillSpecular[4] = {0.0f, 0.0f, 0.0f, 1.0f};

    glLightfv(GL_LIGHT1, GL_POSITION, fillDir);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fillDiffuse);
    glLightfv(GL_LIGHT1, GL_AMBIENT, fillAmbient);
    glLightfv(GL_LIGHT1, GL_SPECULAR, fillSpecular);
}

void Renderer::setupFog(const RenderDebugOptions& options) const {
    if (!options.fogEnabled) {
        glDisable(GL_FOG);
        return;
    }

    const GLfloat fogColor[4] = {kSkyColor.r, kSkyColor.g, kSkyColor.b, 1.0f};
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_START, config::kFogStart);
    glFogf(GL_FOG_END, config::kFogEnd);
}

void Renderer::drawWorld(const World& world, float biscuitAnimTime) const {
    const int count = world.segmentCount();
    for (int i = 0; i < count; ++i) {
        drawSegment(world.segmentAtOrder(i), biscuitAnimTime);
    }
}

void Renderer::drawSegment(const Segment& segment, float biscuitAnimTime) const {
    const float roadHalfW = config::kRoadWidth * 0.5f;
    const float sidewalkOuterX = roadHalfW + config::kSidewalkWidth;
    const float grassOuterX = sidewalkOuterX + config::kGrassWidth;
    const float zFront = segment.zFront;
    const float zBack = segment.zBack;
    const float segLen = segment.length();
    const float segMidZ = 0.5f * (zFront + zBack);

    // 1. Asfalto da pista de 3 faixas
    glColor3f(0.27f, 0.29f, 0.34f);
    drawGroundQuad(-roadHalfW, roadHalfW, 0.0f, zFront, zBack);

    // 2. Linhas continuas de acostamento
    const float shoulderX = roadHalfW - 0.24f;
    const float lineHalfW = config::kLaneLineWidth * 0.5f;
    glColor3f(0.95f, 0.88f, 0.54f);
    drawGroundQuad(-shoulderX - lineHalfW, -shoulderX + lineHalfW, 0.015f, zFront, zBack);
    drawGroundQuad(shoulderX - lineHalfW, shoulderX + lineHalfW, 0.015f, zFront, zBack);

    // 3. Marcacoes tracejadas separando as 3 faixas
    const float dividerLeftX = -config::kLaneWidth * 0.5f;
    const float dividerRightX = config::kLaneWidth * 0.5f;
    const float dashStep = config::kLaneDashLength + config::kLaneDashGap;
    glColor3f(0.95f, 0.95f, 0.92f);
    for (float localZ = 0.6f; localZ + config::kLaneDashLength < segLen; localZ += dashStep) {
        const float dashBack = zBack - localZ;
        const float dashFront = dashBack - config::kLaneDashLength;
        drawGroundQuad(dividerLeftX - lineHalfW, dividerLeftX + lineHalfW, 0.016f, dashFront, dashBack);
        drawGroundQuad(dividerRightX - lineHalfW, dividerRightX + lineHalfW, 0.016f, dashFront, dashBack);
    }

    // 4. Calcadas elevadas
    const float sidewalkCenterX = roadHalfW + config::kSidewalkWidth * 0.5f;
    glColor3f(0.83f, 0.80f, 0.74f);
    glPushMatrix();
        glTranslatef(-sidewalkCenterX, config::kSidewalkHeight * 0.5f, segMidZ);
        drawBox(config::kSidewalkWidth, config::kSidewalkHeight, segLen);
    glPopMatrix();
    glPushMatrix();
        glTranslatef(sidewalkCenterX, config::kSidewalkHeight * 0.5f, segMidZ);
        drawBox(config::kSidewalkWidth, config::kSidewalkHeight, segLen);
    glPopMatrix();

    // 5. Gramados residenciais
    glColor3f(0.45f, 0.72f, 0.42f);
    drawGroundQuad(-grassOuterX, -sidewalkOuterX, 0.02f, zFront, zBack);
    drawGroundQuad(sidewalkOuterX, grassOuterX, 0.02f, zFront, zBack);

    // 6. Cercas brancas residenciais
    const float fenceX = sidewalkOuterX + 0.35f;
    if (segment.hasFenceLeft) {
        drawFence(-fenceX, zFront, zBack);
    }
    if (segment.hasFenceRight) {
        drawFence(fenceX, zFront, zBack);
    }

    // 7. Casas low-poly
    const float houseBaseX = sidewalkOuterX + 4.4f;
    drawHouse(segment.leftHouse, -houseBaseX, zBack + segment.leftHouse.localZ, true);
    drawHouse(segment.rightHouse, houseBaseX, zBack + segment.rightHouse.localZ, false);

    // 8. Arvores estilizadas
    for (std::size_t i = 0; i < segment.leftTrees.size(); ++i) {
        const TreeProp& t = segment.leftTrees[i];
        drawTree(t, -(roadHalfW + t.offsetFromRoadEdge), zBack + t.localZ);
    }
    for (std::size_t i = 0; i < segment.rightTrees.size(); ++i) {
        const TreeProp& t = segment.rightTrees[i];
        drawTree(t, roadHalfW + t.offsetFromRoadEdge, zBack + t.localZ);
    }

    // 9. Postes de iluminacao
    const float lampX = roadHalfW + 0.55f;
    if (segment.hasLampLeft) {
        drawStreetLamp(-lampX, segMidZ, true);
    }
    if (segment.hasLampRight) {
        drawStreetLamp(lampX, segMidZ, false);
    }

    // 10. Obstaculos da pista
    for (std::size_t i = 0; i < segment.obstacles.size(); ++i) {
        drawObstacle(segment.obstacles[i]);
    }

    // 11. Biscoitos colecionaveis nao coletados
    for (std::size_t i = 0; i < segment.biscuits.size(); ++i) {
        if (!segment.biscuits[i].collected) {
            drawBiscuit(segment.biscuits[i], biscuitAnimTime);
        }
    }
}

void Renderer::drawObstacle(const Obstacle& obstacle) const {
    switch (obstacle.visualStyle) {
        case ObstacleVisualStyle::Cone:            drawConeObstacle(obstacle); break;
        case ObstacleVisualStyle::SmallCrate:      drawSmallCrateObstacle(obstacle); break;
        case ObstacleVisualStyle::LowFence:        drawLowFenceObstacle(obstacle); break;
        case ObstacleVisualStyle::ParkedCar:       drawParkedCarObstacle(obstacle); break;
        case ObstacleVisualStyle::LargeTrashBin:   drawLargeTrashBinObstacle(obstacle); break;
        case ObstacleVisualStyle::HighBarrier:     drawHighBarrierObstacle(obstacle); break;
        case ObstacleVisualStyle::OverheadBarrier: drawOverheadBarrierObstacle(obstacle); break;
        case ObstacleVisualStyle::GardenBench:     drawGardenBenchObstacle(obstacle); break;
        case ObstacleVisualStyle::DogGatePassage:  drawDogGatePassageObstacle(obstacle); break;
        default:                                   drawConeObstacle(obstacle); break;
    }
}

void Renderer::drawConeObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.44f, 0.44f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Base escura quadrada
        glColor3f(0.18f, 0.20f, 0.24f);
        glPushMatrix();
            glTranslatef(0.0f, 0.04f, 0.0f);
            drawBox(0.76f, 0.08f, 0.76f);
        glPopMatrix();

        // Cone laranja vivo
        glColor3f(0.98f, 0.44f, 0.12f);
        glPushMatrix();
            glTranslatef(0.0f, 0.07f, 0.0f);
            glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            glutSolidCone(0.32, 0.65, 12, 4);
        glPopMatrix();

        // Faixa refletiva branca
        glColor3f(0.96f, 0.96f, 0.96f);
        glPushMatrix();
            glTranslatef(0.0f, 0.34f, 0.0f);
            glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            glutSolidCone(0.21, 0.20, 12, 2);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawSmallCrateObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.56f, 0.56f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Caixa de madeira
        glColor3f(0.74f, 0.52f, 0.28f);
        glPushMatrix();
            glTranslatef(0.0f, 0.34f, 0.0f);
            drawBox(0.98f, 0.68f, 0.98f);
        glPopMatrix();

        // Ripas mais escuras nas bordas superior e inferior
        glColor3f(0.54f, 0.35f, 0.18f);
        glPushMatrix();
            glTranslatef(0.0f, 0.62f, 0.0f);
            drawBox(1.04f, 0.10f, 1.04f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.08f, 0.0f);
            drawBox(1.04f, 0.10f, 1.04f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawLowFenceObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.92f, 0.28f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Postes laterais brancos
        glColor3f(0.95f, 0.94f, 0.90f);
        glPushMatrix();
            glTranslatef(-0.80f, 0.36f, 0.0f);
            drawBox(0.14f, 0.72f, 0.16f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.80f, 0.36f, 0.0f);
            drawBox(0.14f, 0.72f, 0.16f);
        glPopMatrix();

        // Tabuas horizontais coral e branca
        glColor3f(0.94f, 0.44f, 0.32f);
        glPushMatrix();
            glTranslatef(0.0f, 0.56f, 0.0f);
            drawBox(1.76f, 0.18f, 0.12f);
        glPopMatrix();

        glColor3f(0.96f, 0.95f, 0.92f);
        glPushMatrix();
            glTranslatef(0.0f, 0.28f, 0.0f);
            drawBox(1.76f, 0.14f, 0.12f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawParkedCarObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.95f, 1.72f);
    const ColorRGB& body = kCarPalette[obs.id % 4u];

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Quatro rodas escuras
        glColor3f(0.14f, 0.15f, 0.18f);
        const float wheelCoords[4][2] = {
            {-0.80f, -0.98f}, {0.80f, -0.98f},
            {-0.80f,  0.98f}, {0.80f,  0.98f}
        };
        for (int i = 0; i < 4; ++i) {
            glPushMatrix();
                glTranslatef(wheelCoords[i][0], 0.30f, wheelCoords[i][1]);
                drawBox(0.24f, 0.56f, 0.56f);
            glPopMatrix();
        }

        // Carroceria inferior
        glColor3f(body.r, body.g, body.b);
        glPushMatrix();
            glTranslatef(0.0f, 0.72f, 0.0f);
            drawBox(1.68f, 0.84f, 3.16f);
        glPopMatrix();

        // Cabine superior (estilo minivan/SUV cozy coerente com altura ~2.05m)
        glColor3f(body.r * 0.92f, body.g * 0.92f, body.b * 0.92f);
        glPushMatrix();
            glTranslatef(0.0f, 1.54f, 0.15f);
            drawBox(1.52f, 0.92f, 2.00f);
        glPopMatrix();

        // Para-brisas (dianteiro e traseiro)
        glColor3f(0.68f, 0.86f, 0.96f);
        glPushMatrix();
            glTranslatef(0.0f, 1.56f, 1.17f);
            drawBox(1.34f, 0.62f, 0.06f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 1.56f, -0.87f);
            drawBox(1.34f, 0.62f, 0.06f);
        glPopMatrix();

        // Lanternas traseiras (voltadas para +Z, visiveis ao cachorro se aproximando)
        glColor3f(0.95f, 0.22f, 0.18f);
        glPushMatrix();
            glTranslatef(-0.58f, 0.80f, 1.59f);
            drawBox(0.32f, 0.20f, 0.06f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.58f, 0.80f, 1.59f);
            drawBox(0.32f, 0.20f, 0.06f);
        glPopMatrix();

        // Farois dianteiros (-Z)
        glColor3f(1.0f, 0.95f, 0.65f);
        glPushMatrix();
            glTranslatef(-0.58f, 0.80f, -1.59f);
            drawBox(0.32f, 0.20f, 0.06f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.58f, 0.80f, -1.59f);
            drawBox(0.32f, 0.20f, 0.06f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawLargeTrashBinObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.84f, 0.72f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Corpo da lixeira grande residencial
        glColor3f(0.22f, 0.44f, 0.32f);
        glPushMatrix();
            glTranslatef(0.0f, 0.90f, 0.0f);
            drawBox(1.50f, 1.80f, 1.28f);
        glPopMatrix();

        // Tampa superior escura
        glColor3f(0.16f, 0.20f, 0.22f);
        glPushMatrix();
            glTranslatef(0.0f, 1.88f, 0.0f);
            drawBox(1.60f, 0.22f, 1.38f);
        glPopMatrix();

        // Faixa de destaque amarelo-limao
        glColor3f(0.92f, 0.82f, 0.28f);
        glPushMatrix();
            glTranslatef(0.0f, 1.20f, 0.65f);
            drawBox(1.20f, 0.18f, 0.05f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawHighBarrierObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.96f, 0.38f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Suportes laterais
        glColor3f(0.32f, 0.34f, 0.38f);
        glPushMatrix();
            glTranslatef(-0.84f, 1.05f, 0.0f);
            drawBox(0.16f, 2.10f, 0.44f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.84f, 1.05f, 0.0f);
            drawBox(0.16f, 2.10f, 0.44f);
        glPopMatrix();

        // Painel alto listrado vermelho e branco
        for (int row = 0; row < 4; ++row) {
            if ((row % 2) == 0) {
                glColor3f(0.88f, 0.22f, 0.20f);
            } else {
                glColor3f(0.96f, 0.96f, 0.95f);
            }
            glPushMatrix();
                glTranslatef(0.0f, 0.35f + static_cast<float>(row) * 0.48f, 0.0f);
                drawBox(1.66f, 0.36f, 0.24f);
            glPopMatrix();
        }
    glPopMatrix();
}

void Renderer::drawOverheadBarrierObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.96f, 0.32f);
    const float clearanceY = obs.bounds.min.y;
    const float topY = obs.bounds.max.y;
    const float beamHeight = (topY - clearanceY > 0.25f) ? (topY - clearanceY) : 0.60f;
    const float beamCenterY = clearanceY + beamHeight * 0.5f;

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Pilares laterais coerentes com a altura real da AABB em ambos os modos
        glColor3f(0.36f, 0.38f, 0.44f);
        glPushMatrix();
            glTranslatef(-0.88f, topY * 0.5f, 0.0f);
            drawBox(0.14f, topY, 0.22f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.88f, topY * 0.5f, 0.0f);
            drawBox(0.14f, topY, 0.22f);
        glPopMatrix();

        // Barra horizontal suspensa amarela e preta exatamente em [clearanceY, topY]
        glColor3f(0.96f, 0.76f, 0.16f);
        glPushMatrix();
            glTranslatef(0.0f, beamCenterY, 0.0f);
            drawBox(1.76f, beamHeight, 0.26f);
        glPopMatrix();

        // Faixas escuras de alerta na frente da barreira suspensa
        glColor3f(0.16f, 0.18f, 0.22f);
        for (int s = -1; s <= 1; ++s) {
            glPushMatrix();
                glTranslatef(static_cast<float>(s) * 0.52f, beamCenterY, 0.14f);
                drawBox(0.22f, beamHeight * 0.82f, 0.04f);
            glPopMatrix();
        }
    glPopMatrix();
}

void Renderer::drawGardenBenchObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.92f, 0.52f);
    const float clearanceY = obs.bounds.min.y;
    const float topY = obs.bounds.max.y;

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Pes laterais de madeira deixando vao inferior exato [0.0, clearanceY]
        glColor3f(0.42f, 0.26f, 0.14f);
        const float legCoords[4][2] = {
            {-0.82f, -0.36f}, {0.82f, -0.36f},
            {-0.82f,  0.36f}, {0.82f,  0.36f}
        };
        for (int i = 0; i < 4; ++i) {
            glPushMatrix();
                glTranslatef(legCoords[i][0], topY * 0.5f, legCoords[i][1]);
                drawBox(0.14f, topY, 0.14f);
            glPopMatrix();
        }

        // Tampo inferior iniciando exatamente em clearanceY
        glColor3f(0.68f, 0.44f, 0.22f);
        glPushMatrix();
            glTranslatef(0.0f, clearanceY + 0.15f, 0.0f);
            drawBox(1.78f, 0.30f, 0.92f);
        glPopMatrix();

        // Pergolado superior do banco/arco de jardim
        glColor3f(0.58f, 0.36f, 0.18f);
        glPushMatrix();
            glTranslatef(0.0f, topY - 0.18f, 0.0f);
            drawBox(1.86f, 0.36f, 0.98f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawDogGatePassageObstacle(const Obstacle& obs) const {
    drawContactShadow(obs.position.x, obs.position.z, 0.96f, 0.28f);
    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // Portao residencial com abertura inferior exclusiva do cachorro [0, 0.82m]
        // Postes laterais de madeira
        glColor3f(0.56f, 0.36f, 0.20f);
        glPushMatrix();
            glTranslatef(-0.88f, 1.02f, 0.0f);
            drawBox(0.16f, 2.04f, 0.24f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.88f, 1.02f, 0.0f);
            drawBox(0.16f, 2.04f, 0.24f);
        glPopMatrix();

        // Painel superior branco bloqueando estatura humana [0.82m, 2.05m]
        const float topCenterY = 0.5f * (config::kNarrowPassageClearanceY + config::kNarrowPassageTopY);
        const float topHeight = config::kNarrowPassageTopY - config::kNarrowPassageClearanceY;

        glColor3f(0.95f, 0.94f, 0.90f);
        glPushMatrix();
            glTranslatef(0.0f, topCenterY, 0.0f);
            drawBox(1.72f, topHeight, 0.18f);
        glPopMatrix();

        // Moldura turquesa destacando a abertura inferior amigavel ao cachorro
        glColor3f(0.16f, 0.74f, 0.78f);
        glPushMatrix();
            glTranslatef(0.0f, config::kNarrowPassageClearanceY + 0.08f, 0.11f);
            drawBox(1.74f, 0.14f, 0.06f);
        glPopMatrix();

        // Emblema dourado de ossinho no topo do portao
        glColor3f(0.98f, 0.82f, 0.26f);
        glPushMatrix();
            glTranslatef(0.0f, topCenterY + 0.12f, 0.12f);
            drawBox(0.46f, 0.14f, 0.06f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawBiscuit(const Biscuit& biscuit, float animTime) const {
    const float phase = static_cast<float>(biscuit.id % 17u) * 0.6f;
    const float bobY = 0.06f * std::sin(animTime * 3.8f + phase);
    const float rotY = std::fmod(animTime * 110.0f + phase * 45.0f, 360.0f);

    drawContactShadow(biscuit.position.x, biscuit.position.z, 0.22f, 0.22f);

    glPushMatrix();
        glTranslatef(biscuit.position.x, biscuit.position.y + bobY, biscuit.position.z);
        glRotatef(rotY, 0.0f, 1.0f, 0.0f);

        // Biscoito em formato de osso dourado
        glColor3f(0.96f, 0.78f, 0.34f);

        // Haste central do osso
        drawBox(0.38f, 0.11f, 0.12f);

        // Quatro extremidades arredondadas caracteristicas de osso
        const float knobOffsets[4][2] = {
            {-0.19f,  0.065f},
            {-0.19f, -0.065f},
            { 0.19f,  0.065f},
            { 0.19f, -0.065f}
        };
        for (int i = 0; i < 4; ++i) {
            glPushMatrix();
                glTranslatef(knobOffsets[i][0], knobOffsets[i][1], 0.0f);
                glutSolidSphere(0.085, 8, 6);
            glPopMatrix();
        }
    glPopMatrix();
}

void Renderer::drawHouse(const HouseProp& house, float baseX, float baseZ, bool facingRight) const {
    const ColorRGB& wall = kHouseWallPalette[house.wallColorIndex % 5];
    const ColorRGB& roof = kHouseRoofPalette[house.roofColorIndex % 4];
    const float doorFaceSign = facingRight ? 1.0f : -1.0f;

    glPushMatrix();
        glTranslatef(baseX, 0.02f, baseZ);

        glColor3f(wall.r, wall.g, wall.b);
        glPushMatrix();
            glTranslatef(0.0f, house.height * 0.5f, 0.0f);
            drawBox(house.width, house.height, house.depth);
        glPopMatrix();

        glColor3f(roof.r, roof.g, roof.b);
        glPushMatrix();
            glTranslatef(0.0f, house.height, 0.0f);
            drawPitchedRoof(house.width + 0.5f, house.roofHeight, house.depth + 0.5f);
        glPopMatrix();

        if (house.hasChimney) {
            glColor3f(0.68f, 0.42f, 0.36f);
            glPushMatrix();
                glTranslatef(-doorFaceSign * (house.width * 0.22f), house.height + house.roofHeight * 0.65f, -house.depth * 0.20f);
                drawBox(0.65f, 1.35f, 0.65f);
            glPopMatrix();
        }

        glColor3f(0.50f, 0.30f, 0.18f);
        glPushMatrix();
            glTranslatef(doorFaceSign * (house.width * 0.5f + 0.04f), 0.95f, 0.0f);
            drawBox(0.10f, 1.90f, 1.05f);
        glPopMatrix();

        glColor3f(0.98f, 0.92f, 0.68f);
        const float winZOffset = house.depth * 0.28f;
        glPushMatrix();
            glTranslatef(doorFaceSign * (house.width * 0.5f + 0.04f), house.height * 0.58f, winZOffset);
            drawBox(0.08f, 0.95f, 0.95f);
        glPopMatrix();

        glPushMatrix();
            glTranslatef(doorFaceSign * (house.width * 0.5f + 0.04f), house.height * 0.58f, -winZOffset);
            drawBox(0.08f, 0.95f, 0.95f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawTree(const TreeProp& tree, float baseX, float baseZ) const {
    const ColorRGB& foliage = kFoliagePalette[tree.foliageColorIndex % 3];

    glPushMatrix();
        glTranslatef(baseX, 0.02f, baseZ);

        glColor3f(0.46f, 0.30f, 0.18f);
        glPushMatrix();
            glTranslatef(0.0f, tree.trunkHeight * 0.5f, 0.0f);
            drawBox(0.36f, tree.trunkHeight, 0.36f);
        glPopMatrix();

        glColor3f(foliage.r, foliage.g, foliage.b);
        glPushMatrix();
            glTranslatef(0.0f, tree.trunkHeight + tree.crownRadius * 0.65f, 0.0f);
            glutSolidSphere(static_cast<double>(tree.crownRadius), 10, 8);
        glPopMatrix();

        glPushMatrix();
            glTranslatef(tree.crownRadius * 0.42f, tree.trunkHeight + tree.crownRadius * 0.35f, 0.25f);
            glutSolidSphere(static_cast<double>(tree.crownRadius * 0.70f), 9, 7);
        glPopMatrix();

        glPushMatrix();
            glTranslatef(-tree.crownRadius * 0.38f, tree.trunkHeight + tree.crownRadius * 0.40f, -0.22f);
            glutSolidSphere(static_cast<double>(tree.crownRadius * 0.68f), 9, 7);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawFence(float x, float zFront, float zBack) const {
    const float len = zBack - zFront;
    const float midZ = 0.5f * (zFront + zBack);

    glColor3f(0.95f, 0.94f, 0.90f);

    glPushMatrix();
        glTranslatef(x, 0.35f, midZ);
        drawBox(0.08f, 0.08f, len);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(x, 0.72f, midZ);
        drawBox(0.08f, 0.08f, len);
    glPopMatrix();

    for (float z = zFront + 0.9f; z < zBack; z += 1.8f) {
        glPushMatrix();
            glTranslatef(x, 0.48f, z);
            drawBox(0.10f, 0.96f, 0.14f);
        glPopMatrix();
    }
}

void Renderer::drawStreetLamp(float x, float z, bool armPointsRight) const {
    const float dir = armPointsRight ? 1.0f : -1.0f;

    glPushMatrix();
        glTranslatef(x, config::kSidewalkHeight, z);

        glColor3f(0.28f, 0.32f, 0.38f);
        glPushMatrix();
            glTranslatef(0.0f, 2.1f, 0.0f);
            drawBox(0.14f, 4.2f, 0.14f);
        glPopMatrix();

        glPushMatrix();
            glTranslatef(dir * 0.45f, 4.15f, 0.0f);
            drawBox(0.95f, 0.10f, 0.10f);
        glPopMatrix();

        glColor3f(1.0f, 0.94f, 0.68f);
        glPushMatrix();
            glTranslatef(dir * 0.85f, 3.98f, 0.0f);
            glutSolidSphere(0.20, 8, 6);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawDogProxy(const DogRenderState& dog) const {
    const Vec3& pos = dog.position;

    // Sombra de contato reduz com a altura do salto
    const float shadowScale = clamp(1.0f - pos.y * 0.24f, 0.42f, 1.0f);
    drawContactShadow(pos.x, pos.z, 0.36f * shadowScale, 0.56f * shadowScale);

    // Indicadores visuais no solo por estado (nao alteram AABB logica)
    if (dog.caught) {
        drawGroundRing(pos.x, pos.z, 0.86f, 0.28f, 0.96f, 0.56f, 0.82f);
    } else if (dog.attracted) {
        const float pulse = 0.50f + 0.35f * std::sin(dog.attractedTimer * 12.0f);
        drawGroundRing(pos.x, pos.z, 0.82f, 1.0f, 0.84f, 0.22f, pulse);
    } else if (dog.escaping) {
        drawGroundRing(pos.x, pos.z, 0.80f, 0.22f, 0.90f, 0.96f, 0.62f);
    } else if (dog.vulnerable) {
        const float pulse = 0.45f + 0.35f * std::sin(dog.vulnerabilityTimer * 10.0f);
        drawGroundRing(pos.x, pos.z, 0.78f, 0.98f, 0.48f, 0.16f, pulse);
    } else if (dog.recoveryFeedbackTimer > 0.0f) {
        drawGroundRing(pos.x, pos.z, 0.78f, 0.25f, 0.92f, 0.55f, 0.55f);
    }

    const float gallop = std::sin(dog.animPhase);
    const float bobY = (dog.grounded && !dog.ducking && !dog.caught) ? (0.032f * std::fabs(gallop)) : 0.0f;
    const float legSwing = dog.caught ? 0.0f : (dog.grounded ? (28.0f * gallop) : 34.0f);
    const float earBounce = 11.0f * std::sin(dog.animPhase + 0.7f);
    const float tailAmp = (dog.mischiefActive || dog.attracted || dog.caught)
        ? 42.0f
        : (dog.escaping ? 34.0f : (dog.vulnerable ? 14.0f : 22.0f));
    const float tailWag = tailAmp * std::sin(dog.tailPhase);

    float pitchDegrees = 0.0f;
    if (!dog.grounded) {
        pitchDegrees = clamp(dog.verticalVelocity * 2.2f, -18.0f, 22.0f);
    } else if (dog.recovering) {
        pitchDegrees = -10.0f * std::sin(dog.penaltyTimer * 16.0f);
    } else if (dog.escaping) {
        pitchDegrees = -5.0f;
    } else if (dog.caught) {
        pitchDegrees = 10.0f; // postura feliz sentado/capturado
    }

    const float stumbleRoll = dog.recovering
        ? (11.0f * std::sin(dog.penaltyTimer * 24.0f))
        : 0.0f;

    const float scaleY = dog.ducking ? 0.50f : 1.0f;
    const float scaleZ = dog.ducking ? 1.10f : 1.0f;

    const bool hitFlash = dog.recovering && (std::sin(dog.penaltyTimer * 28.0f) > 0.0f);
    const bool boostTint = (dog.mischiefActive || dog.escaping);
    const bool isPoodle = (dog.breed == DogBreed::Poodle);

    const float bodyR = hitFlash ? 0.96f : clamp(dog.primaryColor.x + (boostTint ? 0.05f : 0.0f), 0.0f, 1.0f);
    const float bodyG = hitFlash ? 0.36f : clamp(dog.primaryColor.y + (boostTint ? 0.04f : 0.0f), 0.0f, 1.0f);
    const float bodyB = hitFlash ? 0.28f : clamp(dog.primaryColor.z - (boostTint ? 0.06f : 0.0f), 0.0f, 1.0f);

    const float trimR = hitFlash ? 0.88f : dog.secondaryColor.x;
    const float trimG = hitFlash ? 0.30f : dog.secondaryColor.y;
    const float trimB = hitFlash ? 0.24f : dog.secondaryColor.z;

    const float puffR = hitFlash ? 0.98f : dog.accentColor.x;
    const float puffG = hitFlash ? 0.46f : dog.accentColor.y;
    const float puffB = hitFlash ? 0.36f : dog.accentColor.z;

    glPushMatrix();
        glTranslatef(pos.x, pos.y + bobY, pos.z);
        glRotatef(dog.leanDegrees + stumbleRoll, 0.0f, 0.0f, 1.0f);
        glRotatef(pitchDegrees, 1.0f, 0.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.y, 0.0f, 1.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.x, 1.0f, 0.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.z, 0.0f, 0.0f, 1.0f);
        glScalef(dog.modelScale.x, dog.modelScale.y * scaleY, dog.modelScale.z * scaleZ);

        // 1. Corpo com volumes arredondados (proxy provisorio de pelagem fofa para Poodle;
        //    substituivel por malha .obj carregada via AssetManager na Fase 4)
        glColor3f(bodyR, bodyG, bodyB);
        // Peito fofo frontal
        glPushMatrix();
            glTranslatef(0.0f, 0.34f, -0.18f);
            glScalef(1.06f, 0.98f, 1.10f);
            glutSolidSphere(0.195, 12, 10);
        glPopMatrix();

        // Tronco arredondado central
        glPushMatrix();
            glTranslatef(0.0f, 0.31f, 0.07f);
            glScalef(0.92f, 0.88f, 1.42f);
            glutSolidSphere(0.175, 12, 10);
        glPopMatrix();

        // Quadril arredondado
        glPushMatrix();
            glTranslatef(0.0f, 0.32f, 0.28f);
            glScalef(0.96f, 0.92f, 1.00f);
            glutSolidSphere(0.165, 10, 8);
        glPopMatrix();

        if (isPoodle) {
            // Tufo de pelagem no peito (silhueta caracteristica do Poodle)
            glColor3f(puffR, puffG, puffB);
            glPushMatrix();
                glTranslatef(0.0f, 0.31f, -0.34f);
                glutSolidSphere(0.125, 10, 8);
            glPopMatrix();
        }

        // 2. Coleira (cor varia conforme estado ativo de gameplay)
        if (dog.mischiefActive || dog.attracted) {
            glColor3f(1.0f, 0.86f, 0.18f);
        } else if (dog.escaping) {
            glColor3f(0.22f, 0.92f, 0.98f);
        } else if (dog.caught || dog.recoveryFeedbackTimer > 0.0f) {
            glColor3f(0.26f, 0.94f, 0.52f);
        } else if (dog.vulnerable) {
            glColor3f(0.98f, 0.52f, 0.16f);
        } else {
            glColor3f(dog.collarColor.x, dog.collarColor.y, dog.collarColor.z);
        }
        glPushMatrix();
            glTranslatef(0.0f, 0.40f, -0.34f);
            glRotatef(22.0f, 1.0f, 0.0f, 0.0f);
            glScalef(1.12f, 0.92f, 0.65f);
            glutSolidSphere(0.145, 10, 8);
        glPopMatrix();

        // Pingente dourado da coleira
        glColor3f(0.98f, 0.82f, 0.24f);
        glPushMatrix();
            glTranslatef(0.0f, 0.27f, -0.43f);
            glutSolidSphere(0.040, 8, 6);
        glPopMatrix();

        // 3. Cabeca arredondada, topete (pompom), focinho, olhos e orelhas fofas
        glPushMatrix();
            glTranslatef(0.0f, 0.48f, -0.43f);

            // Cranio
            glColor3f(bodyR, bodyG, bodyB);
            glutSolidSphere(0.148, 12, 10);

            if (isPoodle) {
                // Topete encaracolado caracteristico do Poodle (mantido dentro da AABB ~0.65m)
                glColor3f(puffR, puffG, puffB);
                glPushMatrix();
                    glTranslatef(0.0f, 0.105f, -0.005f);
                    glScalef(1.06f, 0.84f, 1.04f);
                    glutSolidSphere(0.098, 10, 8);
                glPopMatrix();
            }

            // Focinho curto e arredondado
            glColor3f(puffR * 0.96f, puffG * 0.95f, puffB * 0.94f);
            glPushMatrix();
                glTranslatef(0.0f, -0.028f, -0.140f);
                glScalef(0.88f, 0.76f, 1.18f);
                glutSolidSphere(0.075, 10, 8);
            glPopMatrix();

            // Nariz escuro
            glColor3f(0.11f, 0.09f, 0.09f);
            glPushMatrix();
                glTranslatef(0.0f, -0.008f, -0.228f);
                glutSolidSphere(0.034, 8, 6);
            glPopMatrix();

            // Olhos escuros expressivos
            glPushMatrix();
                glTranslatef(-0.072f, 0.034f, -0.115f);
                glutSolidSphere(0.025, 8, 6);
            glPopMatrix();
            glPushMatrix();
                glTranslatef(0.072f, 0.034f, -0.115f);
                glutSolidSphere(0.025, 8, 6);
            glPopMatrix();

            // Orelhas caidas arredondadas (com volume duplo fofo para Poodle)
            const float earExtra = dog.ducking ? 20.0f : (dog.grounded ? 0.0f : 15.0f);
            glColor3f(trimR, trimG, trimB);
            for (int side = -1; side <= 1; side += 2) {
                const float s = static_cast<float>(side);
                glPushMatrix();
                    glTranslatef(s * 0.140f, 0.015f, 0.015f);
                    glRotatef(-s * (14.0f + earExtra + earBounce), 0.0f, 0.0f, 1.0f);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.055f, 0.0f);
                        glScalef(0.75f, 1.15f, 0.90f);
                        glutSolidSphere(0.075, 10, 8);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(0.0f, -0.145f, 0.01f);
                        glScalef(0.80f, 1.05f, 0.92f);
                        glutSolidSphere(isPoodle ? 0.072 : 0.058, 10, 8);
                    glPopMatrix();
                glPopMatrix();
            }
        glPopMatrix();

        // 4. Quatro patas ageis (com pompons nos tornozelos no proxy do Poodle)
        const float legPositions[4][3] = {
            {-0.115f, 0.21f, -0.24f},
            { 0.115f, 0.21f, -0.24f},
            {-0.115f, 0.21f,  0.25f},
            { 0.115f, 0.21f,  0.25f}
        };
        const float legSign[4] = {1.0f, -1.0f, -1.0f, 1.0f};
        for (int i = 0; i < 4; ++i) {
            const float angle = dog.grounded
                ? (legSwing * legSign[i])
                : ((i < 2) ? 35.0f : -35.0f);
            glPushMatrix();
                glTranslatef(legPositions[i][0], legPositions[i][1], legPositions[i][2]);
                glRotatef(angle, 1.0f, 0.0f, 0.0f);

                glColor3f(trimR, trimG, trimB);
                glPushMatrix();
                    glTranslatef(0.0f, -0.105f, 0.0f);
                    drawBox(0.068f, 0.21f, 0.072f);
                glPopMatrix();

                if (isPoodle) {
                    glColor3f(puffR, puffG, puffB);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.155f, 0.0f);
                        glutSolidSphere(0.056, 8, 6);
                    glPopMatrix();
                }
            glPopMatrix();
        }

        // 5. Cauda animada na traseira (+Z) com pompom na ponta para o Poodle
        glPushMatrix();
            glTranslatef(0.0f, 0.36f, 0.40f);
            glRotatef(tailWag, 0.0f, 1.0f, 0.0f);
            glRotatef(-40.0f, 1.0f, 0.0f, 0.0f);

            glColor3f(trimR, trimG, trimB);
            glPushMatrix();
                glTranslatef(0.0f, 0.08f, 0.0f);
                drawBox(0.050f, 0.16f, 0.050f);
            glPopMatrix();

            glColor3f(puffR, puffG, puffB);
            glPushMatrix();
                glTranslatef(0.0f, 0.18f, 0.0f);
                glutSolidSphere(isPoodle ? 0.086 : 0.055, 10, 8);
            glPopMatrix();
        glPopMatrix();
    glPopMatrix();

    // Feedback visual flutuante acima do cachorro quando atraido por petisco
    if (dog.attracted) {
        const float floatY = 1.05f + 0.08f * std::sin(dog.attractedTimer * 10.0f);
        glPushMatrix();
            glTranslatef(pos.x, pos.y + floatY, pos.z);
            glRotatef(dog.attractedTimer * 180.0f, 0.0f, 1.0f, 0.0f);
            glColor3f(1.0f, 0.84f, 0.22f);
            drawBox(0.32f, 0.10f, 0.10f);
            glPushMatrix();
                glTranslatef(-0.16f, 0.0f, 0.0f);
                glutSolidSphere(0.075, 8, 6);
            glPopMatrix();
            glPushMatrix();
                glTranslatef(0.16f, 0.0f, 0.0f);
                glutSolidSphere(0.075, 8, 6);
            glPopMatrix();
        glPopMatrix();
    }
}

void Renderer::drawDogSelectPreview3D(const Game& game) const {
    int pvX = 0;
    int pvY = 0;
    int pvW = 0;
    int pvH = 0;
    HUD::dogSelectPreviewRect(viewportWidth_, viewportHeight_, pvX, pvY, pvW, pvH);

    // Recuo interno de 2px para preservar a borda dourada do card
    const int x = clamp(pvX + 2, 0, viewportWidth_);
    const int y = clamp(pvY + 2, 0, viewportHeight_);
    const int maxW = viewportWidth_ - x;
    const int maxH = viewportHeight_ - y;
    const int w = clamp(pvW - 4, 0, maxW);
    const int h = clamp(pvH - 4, 0, maxH);
    if (w <= 8 || h <= 8) {
        return;
    }

    glPushAttrib(
        GL_VIEWPORT_BIT | GL_SCISSOR_BIT | GL_ENABLE_BIT |
        GL_DEPTH_BUFFER_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT
    );

    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, w, h);
    glViewport(x, y, w, h);
    glClear(GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glShadeModel(game.renderOptions().smoothShading ? GL_SMOOTH : GL_FLAT);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluPerspective(40.0, static_cast<double>(w) / static_cast<double>(h), 0.1, 20.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    gluLookAt(
        1.04, 0.72, -1.30,
        0.00, 0.33, -0.04,
        0.00, 1.00, 0.00
    );

    setupLighting(game.renderOptions());

    // Pedestal circular aconchegante para destaque do cachorro selecionado
    glPushMatrix();
        glColor3f(0.32f, 0.42f, 0.56f);
        glTranslatef(0.0f, -0.03f, 0.0f);
        glScalef(1.0f, 0.08f, 1.0f);
        glutSolidSphere(0.70, 18, 8);
    glPopMatrix();

    // Reutiliza o mesmo drawDogProxy da partida (sem duplicar renderizacao)
    DogRenderState previewDog = game.dogRenderState();
    previewDog.position = Vec3(0.0f, 0.0f, 0.0f);
    previewDog.verticalVelocity = 0.0f;
    previewDog.leanDegrees = 0.0f;
    previewDog.animPhase = 0.0f;
    previewDog.tailPhase = 0.55f;
    previewDog.grounded = true;
    previewDog.ducking = false;
    previewDog.recovering = false;
    previewDog.penaltyTimer = 0.0f;
    previewDog.vulnerable = false;
    previewDog.vulnerabilityTimer = 0.0f;
    previewDog.recoveryFeedbackTimer = 0.0f;
    previewDog.mischiefActive = false;
    previewDog.attracted = false;
    previewDog.attractedTimer = 0.0f;
    previewDog.escaping = false;
    previewDog.caught = false;

    drawDogProxy(previewDog);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glPopAttrib();
}

void Renderer::drawOwnerProxy(const OwnerRenderState& owner) const {
    const Vec3& pos = owner.position;

    const float shadowScale = clamp(1.0f - pos.y * 0.22f, 0.42f, 1.0f);
    drawContactShadow(pos.x, pos.z, 0.40f * shadowScale, 0.40f * shadowScale);

    // Indicadores visuais no solo quando a tutora e controlada pelo jogador
    if (owner.celebrating) {
        drawGroundRing(pos.x, pos.z, 0.90f, 0.26f, 0.95f, 0.54f, 0.82f);
    } else if (owner.vulnerable) {
        const float pulse = 0.45f + 0.35f * std::sin(owner.vulnerabilityTimer * 10.0f);
        drawGroundRing(pos.x, pos.z, 0.82f, 0.98f, 0.48f, 0.16f, pulse);
    } else if (owner.recoveryFeedbackTimer > 0.0f) {
        drawGroundRing(pos.x, pos.z, 0.82f, 0.25f, 0.92f, 0.55f, 0.55f);
    }

    const float stride = std::sin(owner.animPhase);
    const float bobY = (owner.capturing || owner.sliding || !owner.grounded || owner.celebrating)
        ? 0.0f
        : (0.05f * std::fabs(stride));
    const float strideAmp = owner.approaching ? 40.0f :
                            owner.recovering ? 18.0f :
                            (owner.capturing || owner.celebrating) ? 8.0f : 32.0f;
    const float limbAngle = owner.grounded ? (strideAmp * stride) : 26.0f;

    // Postura de deslizamento abaixado coerente com altura AABB de 0.92m (1.72 * 0.535 ~ 0.92m)
    const float scaleY = owner.sliding ? 0.53f : 1.0f;
    const float scaleZ = owner.sliding ? 1.25f : 1.0f;

    float forwardLean = -6.0f;
    if (owner.celebrating) {
        forwardLean = 6.0f;
    } else if (owner.capturing) {
        forwardLean = -26.0f;
    } else if (owner.sliding) {
        forwardLean = 18.0f; // tronco reclinado no deslizamento
    } else if (owner.approaching) {
        forwardLean = -15.0f;
    } else if (owner.recovering) {
        forwardLean = 14.0f;
    }

    const float stumbleRoll = owner.recovering
        ? (12.0f * std::sin(owner.recoverTimer * 20.0f))
        : 0.0f;

    const bool recoverFlash = owner.recovering && (std::sin(owner.recoverTimer * 24.0f) > 0.0f);
    const float sweaterR = recoverFlash ? 0.98f : (owner.approaching ? 0.96f : 0.90f);
    const float sweaterG = recoverFlash ? 0.72f : (owner.approaching ? 0.34f : 0.46f);
    const float sweaterB = recoverFlash ? 0.26f : (owner.approaching ? 0.30f : 0.38f);

    glPushMatrix();
        glTranslatef(pos.x, pos.y + bobY, pos.z);
        glRotatef(owner.leanDegrees + stumbleRoll, 0.0f, 0.0f, 1.0f);
        glScalef(1.0f, scaleY, scaleZ);

        // 1. Pernas (jeans azul + tenis claro)
        for (int side = -1; side <= 1; side += 2) {
            const float xOff = 0.12f * static_cast<float>(side);
            const float angle = owner.sliding
                ? ((side < 0) ? -48.0f : 28.0f)
                : (limbAngle * static_cast<float>(side));

            glPushMatrix();
                glTranslatef(xOff, 0.78f, 0.0f);
                glRotatef(angle, 1.0f, 0.0f, 0.0f);

                glColor3f(0.24f, 0.38f, 0.62f);
                glPushMatrix();
                    glTranslatef(0.0f, -0.35f, 0.0f);
                    drawBox(0.16f, 0.68f, 0.18f);
                glPopMatrix();

                glColor3f(0.95f, 0.94f, 0.90f);
                glPushMatrix();
                    glTranslatef(0.0f, -0.72f, -0.04f);
                    drawBox(0.17f, 0.12f, 0.26f);
                glPopMatrix();
            glPopMatrix();
        }

        // Tronco, bracos e cabeca com postura coerente
        glPushMatrix();
            glTranslatef(0.0f, 0.78f, 0.0f);
            glRotatef(forwardLean, 1.0f, 0.0f, 0.0f);
            glTranslatef(0.0f, -0.78f, 0.0f);

            // 2. Tronco (sueter coral)
            glColor3f(sweaterR, sweaterG, sweaterB);
            glPushMatrix();
                glTranslatef(0.0f, 1.08f, 0.0f);
                drawBox(0.46f, 0.60f, 0.28f);
            glPopMatrix();

            // 3. Bracos articulados
            for (int side = -1; side <= 1; side += 2) {
                const float xOff = 0.31f * static_cast<float>(side);
                float armPitch = -limbAngle * static_cast<float>(side);
                float armSpread = 0.0f;

                if (owner.celebrating) {
                    armPitch = 148.0f; // bracos erguidos comemorando o resgate!
                    armSpread = 22.0f * static_cast<float>(side);
                } else if (owner.capturing) {
                    armPitch = 74.0f;  // ambos os bracos estendidos para frente (-Z)
                } else if (owner.recovering) {
                    armPitch = 28.0f;
                    armSpread = 38.0f * static_cast<float>(side);
                } else if (owner.approaching) {
                    armPitch = 24.0f - limbAngle * 0.75f * static_cast<float>(side);
                }

                glPushMatrix();
                    glTranslatef(xOff, 1.32f, 0.0f);
                    glRotatef(armSpread, 0.0f, 0.0f, 1.0f);
                    glRotatef(armPitch, 1.0f, 0.0f, 0.0f);

                    glColor3f(sweaterR * 0.95f, sweaterG * 0.92f, sweaterB * 0.92f);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.24f, 0.0f);
                        drawBox(0.13f, 0.46f, 0.14f);
                    glPopMatrix();

                    glColor3f(0.96f, 0.80f, 0.68f);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.50f, 0.0f);
                        glutSolidSphere(0.065, 8, 6);
                    glPopMatrix();
                glPopMatrix();
            }

            // 4. Cabeca e coque
            glColor3f(0.96f, 0.80f, 0.68f);
            glPushMatrix();
                glTranslatef(0.0f, 1.56f, 0.0f);
                glutSolidSphere(0.18, 12, 10);

                glColor3f(0.30f, 0.18f, 0.12f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.05f, 0.03f);
                    glutSolidSphere(0.175, 10, 8);
                glPopMatrix();
                glPushMatrix();
                    glTranslatef(0.0f, 0.08f, 0.19f);
                    glutSolidSphere(0.095, 8, 6);
                glPopMatrix();
            glPopMatrix();
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawGroundRing(float x, float z, float radius, float r, float g, float b, float a) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    glLineWidth(2.4f);

    const int slices = 24;
    glBegin(GL_LINE_LOOP);
        for (int i = 0; i < slices; ++i) {
            const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
            glVertex3f(x + std::cos(angle) * radius, 0.03f, z + std::sin(angle) * radius);
        }
    glEnd();

    glPopAttrib();
}

void Renderer::drawContactShadow(float x, float z, float radiusX, float radiusZ) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.06f, 0.07f, 0.10f, 0.34f);

    const int slices = 16;
    glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x, 0.022f, z);
        for (int i = 0; i <= slices; ++i) {
            const float angle = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
            glVertex3f(
                x + std::cos(angle) * radiusX,
                0.022f,
                z + std::sin(angle) * radiusZ
            );
        }
    glEnd();

    glPopAttrib();
}

void Renderer::drawDebugOverlay3D(const Game& game) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glLineWidth(1.5f);

    // 1. AABBs reais do cachorro (ciano) e da tutora (amarelo) nos dois modos
    drawWireframeAABB(game.dogBounds(), 0.10f, 0.95f, 0.95f);
    drawWireframeAABB(game.ownerBounds(), 1.00f, 0.85f, 0.15f);

    // 2. AABBs de obstaculos (cor por tipo) e biscoitos nao coletados
    const World& world = game.world();
    const int count = world.segmentCount();
    for (int i = 0; i < count; ++i) {
        const Segment& seg = world.segmentAtOrder(i);
        for (std::size_t o = 0; o < seg.obstacles.size(); ++o) {
            const Obstacle& obs = seg.obstacles[o];
            switch (obs.type) {
                case ObstacleType::LowJumpable:
                    drawWireframeAABB(obs.bounds, 0.25f, 0.95f, 0.35f);
                    break;
                case ObstacleType::HighBlocking:
                    drawWireframeAABB(obs.bounds, 0.98f, 0.25f, 0.25f);
                    break;
                case ObstacleType::OverheadDuckable:
                    drawWireframeAABB(obs.bounds, 1.00f, 0.62f, 0.12f);
                    break;
                case ObstacleType::NarrowPassage:
                    drawWireframeAABB(obs.bounds, 0.95f, 0.30f, 0.95f);
                    break;
                default:
                    drawWireframeAABB(obs.bounds, 1.0f, 1.0f, 1.0f);
                    break;
            }
        }
        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            if (!seg.biscuits[b].collected) {
                drawWireframeAABB(seg.biscuits[b].bounds, 1.0f, 0.92f, 0.30f);
            }
        }
    }

    // 3. Divisas de segmentos e centros das 3 faixas
    const float roadHalfW = config::kRoadWidth * 0.5f;
    glBegin(GL_LINES);
        glColor3f(0.95f, 0.35f, 0.80f);
        for (int i = 0; i < count; ++i) {
            const Segment& seg = world.segmentAtOrder(i);
            glVertex3f(-roadHalfW, 0.05f, seg.zFront);
            glVertex3f(roadHalfW, 0.05f, seg.zFront);
        }

        glColor3f(0.35f, 0.95f, 0.45f);
        const float minZ = world.minFrontZ();
        const float maxZ = world.maxBackZ();
        for (int lane = config::kMinLaneIndex; lane <= config::kMaxLaneIndex; ++lane) {
            const float lx = config::laneToWorldX(lane);
            glVertex3f(lx, 0.04f, maxZ);
            glVertex3f(lx, 0.04f, minZ);
        }
    glEnd();

    glPopAttrib();
}

void Renderer::drawWireframeAABB(const AABB& box, float r, float g, float b) const {
    if (!box.isValid()) {
        return;
    }

    const Vec3& mn = box.min;
    const Vec3& mx = box.max;

    glColor3f(r, g, b);
    glBegin(GL_LINES);
        glVertex3f(mn.x, mn.y, mn.z); glVertex3f(mx.x, mn.y, mn.z);
        glVertex3f(mx.x, mn.y, mn.z); glVertex3f(mx.x, mn.y, mx.z);
        glVertex3f(mx.x, mn.y, mx.z); glVertex3f(mn.x, mn.y, mx.z);
        glVertex3f(mn.x, mn.y, mx.z); glVertex3f(mn.x, mn.y, mn.z);

        glVertex3f(mn.x, mx.y, mn.z); glVertex3f(mx.x, mx.y, mn.z);
        glVertex3f(mx.x, mx.y, mn.z); glVertex3f(mx.x, mx.y, mx.z);
        glVertex3f(mx.x, mx.y, mx.z); glVertex3f(mn.x, mx.y, mx.z);
        glVertex3f(mn.x, mx.y, mx.z); glVertex3f(mn.x, mx.y, mn.z);

        glVertex3f(mn.x, mn.y, mn.z); glVertex3f(mn.x, mx.y, mn.z);
        glVertex3f(mx.x, mn.y, mn.z); glVertex3f(mx.x, mx.y, mn.z);
        glVertex3f(mx.x, mn.y, mx.z); glVertex3f(mx.x, mx.y, mx.z);
        glVertex3f(mn.x, mn.y, mx.z); glVertex3f(mn.x, mx.y, mx.z);
    glEnd();
}

void Renderer::drawBox(float width, float height, float depth) const {
    const float hx = width * 0.5f;
    const float hy = height * 0.5f;
    const float hz = depth * 0.5f;

    glBegin(GL_QUADS);
        // Frente (+Z)
        glNormal3f(0.0f, 0.0f, 1.0f);
        glVertex3f(-hx, -hy,  hz);
        glVertex3f( hx, -hy,  hz);
        glVertex3f( hx,  hy,  hz);
        glVertex3f(-hx,  hy,  hz);

        // Tras (-Z)
        glNormal3f(0.0f, 0.0f, -1.0f);
        glVertex3f( hx, -hy, -hz);
        glVertex3f(-hx, -hy, -hz);
        glVertex3f(-hx,  hy, -hz);
        glVertex3f( hx,  hy, -hz);

        // Direita (+X)
        glNormal3f(1.0f, 0.0f, 0.0f);
        glVertex3f( hx, -hy,  hz);
        glVertex3f( hx, -hy, -hz);
        glVertex3f( hx,  hy, -hz);
        glVertex3f( hx,  hy,  hz);

        // Esquerda (-X)
        glNormal3f(-1.0f, 0.0f, 0.0f);
        glVertex3f(-hx, -hy, -hz);
        glVertex3f(-hx, -hy,  hz);
        glVertex3f(-hx,  hy,  hz);
        glVertex3f(-hx,  hy, -hz);

        // Topo (+Y)
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(-hx,  hy,  hz);
        glVertex3f( hx,  hy,  hz);
        glVertex3f( hx,  hy, -hz);
        glVertex3f(-hx,  hy, -hz);

        // Base (-Y)
        glNormal3f(0.0f, -1.0f, 0.0f);
        glVertex3f(-hx, -hy, -hz);
        glVertex3f( hx, -hy, -hz);
        glVertex3f( hx, -hy,  hz);
        glVertex3f(-hx, -hy,  hz);
    glEnd();
}

void Renderer::drawPitchedRoof(float width, float height, float depth) const {
    const float hx = width * 0.5f;
    const float hz = depth * 0.5f;
    const Vec3 rightNormal = Vec3(height, hx, 0.0f).normalized();
    const Vec3 leftNormal = Vec3(-height, hx, 0.0f).normalized();

    glBegin(GL_TRIANGLES);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glVertex3f(-hx, 0.0f, hz);
        glVertex3f( hx, 0.0f, hz);
        glVertex3f(0.0f, height, hz);

        glNormal3f(0.0f, 0.0f, -1.0f);
        glVertex3f( hx, 0.0f, -hz);
        glVertex3f(-hx, 0.0f, -hz);
        glVertex3f(0.0f, height, -hz);
    glEnd();

    glBegin(GL_QUADS);
        glNormal3f(rightNormal.x, rightNormal.y, rightNormal.z);
        glVertex3f( hx, 0.0f,  hz);
        glVertex3f( hx, 0.0f, -hz);
        glVertex3f(0.0f, height, -hz);
        glVertex3f(0.0f, height,  hz);

        glNormal3f(leftNormal.x, leftNormal.y, leftNormal.z);
        glVertex3f(-hx, 0.0f, -hz);
        glVertex3f(-hx, 0.0f,  hz);
        glVertex3f(0.0f, height,  hz);
        glVertex3f(0.0f, height, -hz);

        glNormal3f(0.0f, -1.0f, 0.0f);
        glVertex3f(-hx, 0.0f, -hz);
        glVertex3f( hx, 0.0f, -hz);
        glVertex3f( hx, 0.0f,  hz);
        glVertex3f(-hx, 0.0f,  hz);
    glEnd();
}

void Renderer::drawGroundQuad(float x0, float x1, float y, float zFront, float zBack) const {
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(x0, y, zBack);
        glVertex3f(x1, y, zBack);
        glVertex3f(x1, y, zFront);
        glVertex3f(x0, y, zFront);
    glEnd();
}

} // namespace paw
