#include "graphics/Renderer.h"

#include "graphics/DogVisualTuning.h"
#include "graphics/RenderTuning.h"

#include <cmath>

#include "graphics/GlPlatform.h"

namespace paw {

namespace {

struct ColorRGB {
    float r;
    float g;
    float b;
};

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
      mouseWindowX_(0),
      mouseWindowY_(0),
      mousePosValid_(false),
      palette_(makeCozyAfternoonPalette()),
      assets_(),
      hud_(),
      skyDomeList_(0u),
      unitSphereLowList_(0u),
      unitConeLowList_(0u),
      biscuitList_(0u),
      powerUpLists_{{0u, 0u, 0u, 0u}},
      dogBootLists_{{0u, 0u}},
      frameStats_(),
      particles_(),
      nextParticleSlot_(0u),
      lastParticleAnimTime_(0.0f),
      pawDustAccum_(0.0f),
      lastObservedBiscuits_(0) {}

void Renderer::init() {
    glClearColor(palette_.skyHorizon.x, palette_.skyHorizon.y, palette_.skyHorizon.z, 1.0f);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    applyMaterialStyle(MaterialKind::Default);

    const GLfloat globalAmbient[4] = {
        palette_.globalAmbient.x,
        palette_.globalAmbient.y,
        palette_.globalAmbient.z,
        1.0f
    };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);

    glShadeModel(GL_SMOOTH);

    // Carrega modelos OBJ das casas, arvores, veiculos, cachorros e texturas de ambiente
    assets_.init();
    compileProceduralDisplayLists();
}

void Renderer::shutdown() {
    hud_.shutdown();
    destroyProceduralDisplayLists();
    assets_.shutdown();
}

void Renderer::compileProceduralDisplayLists() {
    destroyProceduralDisplayLists();

    // 1. Esfera low-poly compilada para arbustos, colinas distantes e particulas de poeira
    unitSphereLowList_ = glGenLists(1);
    if (unitSphereLowList_ != 0u) {
        glNewList(unitSphereLowList_, GL_COMPILE);
        glutSolidSphere(1.0, 7, 5);
        glEndList();
    }

    // 2. Cone low-poly compilado para silhuetas distantes de pinheiros
    unitConeLowList_ = glGenLists(1);
    if (unitConeLowList_ != 0u) {
        glNewList(unitConeLowList_, GL_COMPILE);
        glutSolidCone(1.0, 1.0, 7, 1);
        glEndList();
    }

    // 3. Cupula do ceu com gradiente de fim de tarde + disco solar pre-compilados em Display List
    skyDomeList_ = glGenLists(1);
    if (skyDomeList_ != 0u) {
        glNewList(skyDomeList_, GL_COMPILE);
        const float kSkyRadius = 140.0f;
        const int kSlices = 28;
        const float elevDeg[6] = {-12.0f, 0.0f, 4.5f, 11.0f, 22.0f, 88.0f};
        const Vec3 ringColors[6] = {
            palette_.fogColor,
            palette_.skyHorizon,
            lerp(palette_.skyHorizon, palette_.skyMid, 0.52f),
            palette_.skyMid,
            palette_.skyTop,
            lerp(palette_.skyTop, Vec3(0.36f, 0.60f, 0.82f), 0.45f)
        };

        for (int r = 0; r < 5; ++r) {
            const float a0 = elevDeg[r] * (kPi / 180.0f);
            const float a1 = elevDeg[r + 1] * (kPi / 180.0f);
            const float y0 = std::sin(a0) * kSkyRadius;
            const float rad0 = std::cos(a0) * kSkyRadius;
            const float y1 = std::sin(a1) * kSkyRadius;
            const float rad1 = std::cos(a1) * kSkyRadius;

            glBegin(GL_QUAD_STRIP);
            for (int s = 0; s <= kSlices; ++s) {
                const float phi = (2.0f * kPi * static_cast<float>(s)) / static_cast<float>(kSlices);
                const float cx = std::cos(phi);
                const float sz = std::sin(phi);

                const float sunAlign = clamp(0.48f * cx - 0.86f * sz, 0.0f, 1.0f);
                const float glowFactor = sunAlign * sunAlign * ((r <= 1) ? 0.36f : (r == 2 ? 0.20f : (r == 3 ? 0.08f : 0.0f)));
                const Vec3 c0 = lerp(ringColors[r], palette_.sunGlow, glowFactor);
                const Vec3 c1 = lerp(ringColors[r + 1], palette_.sunGlow, glowFactor * 0.50f);

                glColor3f(c0.x, c0.y, c0.z);
                glVertex3f(cx * rad0, y0, sz * rad0);
                glColor3f(c1.x, c1.y, c1.z);
                glVertex3f(cx * rad1, y1, sz * rad1);
            }
            glEnd();
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glPushMatrix();
            glTranslatef(56.0f, 34.0f, -108.0f);
            glRotatef(-27.0f, 0.0f, 1.0f, 0.0f);
            glRotatef(14.0f, 1.0f, 0.0f, 0.0f);

            const float haloRadii[3] = {24.0f, 13.5f, 6.2f};
            const float haloAlpha[3] = {0.20f, 0.34f, 0.88f};
            for (int h = 0; h < 3; ++h) {
                glBegin(GL_TRIANGLE_FAN);
                    glColor4f(palette_.sunGlow.x, palette_.sunGlow.y, palette_.sunGlow.z, haloAlpha[h]);
                    glVertex3f(0.0f, 0.0f, 0.0f);
                    glColor4f(palette_.sunColor.x, palette_.sunColor.y, palette_.sunColor.z, (h == 2) ? 0.45f : 0.0f);
                    for (int k = 0; k <= 20; ++k) {
                        const float a = 2.0f * kPi * static_cast<float>(k) / 20.0f;
                        glVertex3f(std::cos(a) * haloRadii[h], std::sin(a) * haloRadii[h], 0.0f);
                    }
                glEnd();
            }
        glPopMatrix();
        glEndList();
    }

    // 4. Biscoito-osso 3D esculpido (haste acinturada + 4 lobulos suaves + relevo creme assado)
    biscuitList_ = glGenLists(1);
    if (biscuitList_ != 0u) {
        glNewList(biscuitList_, GL_COMPILE);
        const int kShaftRings = 6;
        const int kShaftSlices = 16;
        const float kHalfLen = 0.175f;

        glColor3f(0.96f, 0.74f, 0.23f);
        for (int r = 0; r < kShaftRings; ++r) {
            const float t0 = -1.0f + 2.0f * static_cast<float>(r) / static_cast<float>(kShaftRings);
            const float t1 = -1.0f + 2.0f * static_cast<float>(r + 1) / static_cast<float>(kShaftRings);
            const float x0 = t0 * kHalfLen;
            const float x1 = t1 * kHalfLen;
            const float ry0 = 0.044f + 0.025f * t0 * t0;
            const float ry1 = 0.044f + 0.025f * t1 * t1;
            const float rz0 = ry0 * 0.74f;
            const float rz1 = ry1 * 0.74f;

            glBegin(GL_QUAD_STRIP);
            for (int s = 0; s <= kShaftSlices; ++s) {
                const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(kShaftSlices);
                const float ca = std::cos(a);
                const float sa = std::sin(a);
                // Normal suave perpendicular a secao eliptica da haste
                const float ny = ca / ry0;
                const float nz = sa / rz0;
                const float nLen = std::sqrt(ny * ny + nz * nz);
                glNormal3f(0.0f, ny / nLen, nz / nLen);
                glVertex3f(x0, ca * ry0, sa * rz0);

                const float ny1 = ca / ry1;
                const float nz1 = sa / rz1;
                const float nLen1 = std::sqrt(ny1 * ny1 + nz1 * nz1);
                glNormal3f(0.0f, ny1 / nLen1, nz1 / nLen1);
                glVertex3f(x1, ca * ry1, sa * rz1);
            }
            glEnd();
        }

        // Quatro extremidades arredondadas estilizadas (lobulos elipsoidais integrados)
        const float knobOffsets[4][2] = {
            {-0.180f,  0.062f},
            {-0.180f, -0.062f},
            { 0.180f,  0.062f},
            { 0.180f, -0.062f}
        };
        for (int i = 0; i < 4; ++i) {
            glColor3f(0.95f, 0.72f, 0.21f);
            glPushMatrix();
                glTranslatef(knobOffsets[i][0], knobOffsets[i][1], 0.0f);
                glScalef(1.06f, 1.00f, 0.72f);
                glutSolidSphere(0.076, 14, 10);
            glPopMatrix();
        }

        // Relevo central claro (efeito biscoito assado em dois tons) nas duas faces
        glColor3f(1.00f, 0.90f, 0.56f);
        for (int face = -1; face <= 1; face += 2) {
            const float fz = static_cast<float>(face) * 0.036f;
            glPushMatrix();
                glTranslatef(0.0f, 0.0f, fz);
                glScalef(1.65f, 0.44f, 0.26f);
                glutSolidSphere(0.068, 12, 8);
            glPopMatrix();
            for (int end = -1; end <= 1; end += 2) {
                glPushMatrix();
                    glTranslatef(static_cast<float>(end) * 0.175f, 0.0f, fz * 1.15f);
                    glScalef(0.60f, 0.85f, 0.28f);
                    glutSolidSphere(0.042, 10, 6);
                glPopMatrix();
            }
        }
        glEndList();
    }

    // 5. Modelos 3D multi-cor pre-compilados dos 4 Power-ups
    // [0] Coleira Protetora (ciano + fivela prata + escudo dourado com nucleo brilhante)
    powerUpLists_[0] = glGenLists(1);
    if (powerUpLists_[0] != 0u) {
        glNewList(powerUpLists_[0], GL_COMPILE);
        glPushMatrix();
            glRotatef(22.0f, 1.0f, 0.0f, 0.0f);
            glColor3f(0.16f, 0.86f, 0.96f);
            glutSolidTorus(0.056, 0.185, 14, 24);

            // Fivela metalica superior
            glColor3f(0.86f, 0.91f, 0.96f);
            glPushMatrix();
                glTranslatef(0.0f, 0.195f, 0.0f);
                drawBox(0.11f, 0.075f, 0.085f);
            glPopMatrix();

            // Medalhao de escudo dourado na frente
            glColor3f(1.00f, 0.82f, 0.18f);
            glPushMatrix();
                glTranslatef(0.0f, -0.22f, -0.055f);
                glScalef(1.05f, 1.22f, 0.36f);
                glutSolidSphere(0.095, 12, 10);
            glPopMatrix();

            // Nucleo luminoso do escudo
            glColor3f(0.92f, 0.99f, 1.00f);
            glPushMatrix();
                glTranslatef(0.0f, -0.22f, -0.082f);
                glScalef(0.65f, 0.78f, 0.22f);
                glutSolidSphere(0.072, 10, 8);
            glPopMatrix();
        glPopMatrix();
        glEndList();
    }

    // [1] Botinhas Superpulo (par de botinhas verde-esmeralda + solado creme + asinhas douradas)
    powerUpLists_[1] = glGenLists(1);
    if (powerUpLists_[1] != 0u) {
        glNewList(powerUpLists_[1], GL_COMPILE);
        for (int side = -1; side <= 1; side += 2) {
            const float s = static_cast<float>(side);
            glPushMatrix();
                glTranslatef(s * 0.115f, (side < 0) ? -0.02f : 0.04f, (side < 0) ? 0.03f : -0.03f);
                glRotatef(s * -10.0f, 0.0f, 0.0f, 1.0f);
                glRotatef((side < 0) ? 10.0f : -12.0f, 1.0f, 0.0f, 0.0f);

                // Solado creme esportivo
                glColor3f(0.98f, 0.94f, 0.84f);
                glPushMatrix();
                    glTranslatef(0.0f, -0.105f, -0.02f);
                    glScalef(0.88f, 0.42f, 1.48f);
                    glutSolidSphere(0.088, 12, 8);
                glPopMatrix();

                // Corpo da botinha (verde-esmeralda)
                glColor3f(0.16f, 0.86f, 0.48f);
                glPushMatrix();
                    glTranslatef(0.0f, -0.055f, -0.025f);
                    glScalef(0.84f, 0.78f, 1.38f);
                    glutSolidSphere(0.082, 12, 8);
                glPopMatrix();
                glPushMatrix();
                    glTranslatef(0.0f, 0.045f, 0.025f);
                    glScalef(0.80f, 1.25f, 0.86f);
                    glutSolidSphere(0.075, 12, 8);
                glPopMatrix();

                // Faixa branca no tornozelo
                glColor3f(0.98f, 0.99f, 1.00f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.115f, 0.025f);
                    glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
                    glutSolidTorus(0.018, 0.064, 8, 16);
                glPopMatrix();

                // Asinha dourada na lateral externa
                glColor3f(1.00f, 0.84f, 0.18f);
                glPushMatrix();
                    glTranslatef(s * 0.082f, 0.05f, 0.05f);
                    glRotatef(s * -24.0f, 0.0f, 1.0f, 0.0f);
                    glRotatef(22.0f, 1.0f, 0.0f, 0.0f);
                    glScalef(0.26f, 0.72f, 1.45f);
                    glutSolidSphere(0.068, 10, 8);
                glPopMatrix();
            glPopMatrix();
        }
        glEndList();
    }

    // [2] Superfaro (nucleo de ossinho dourado + 2 ondas olfativas concentricas)
    powerUpLists_[2] = glGenLists(1);
    if (powerUpLists_[2] != 0u) {
        glNewList(powerUpLists_[2], GL_COMPILE);
        // Mini ossinho dourado central
        glPushMatrix();
            glRotatef(18.0f, 0.0f, 0.0f, 1.0f);
            glScalef(0.76f, 0.76f, 0.76f);
            if (biscuitList_ != 0u) {
                glCallList(biscuitList_);
            }
        glPopMatrix();

        // Duas ondas olfativas douradas/creme envolvendo o ossinho
        glColor3f(1.00f, 0.78f, 0.18f);
        glPushMatrix();
            glRotatef(35.0f, 1.0f, 0.4f, 0.0f);
            glutSolidTorus(0.022, 0.21f, 10, 24);
        glPopMatrix();

        glColor3f(1.00f, 0.93f, 0.56f);
        glPushMatrix();
            glRotatef(-42.0f, 1.0f, -0.5f, 0.0f);
            glutSolidTorus(0.016, 0.28f, 10, 24);
        glPopMatrix();
        glEndList();
    }

    // [3] Brinquedo Favorito (bolinha rosa-coral estilizada + faixa creme + laco/alca dourada)
    powerUpLists_[3] = glGenLists(1);
    if (powerUpLists_[3] != 0u) {
        glNewList(powerUpLists_[3], GL_COMPILE);
        glColor3f(1.00f, 0.34f, 0.56f);
        glutSolidSphere(0.195, 16, 12);

        // Faixa esportiva creme inclinada ao redor da bola
        glColor3f(0.98f, 0.95f, 0.84f);
        glPushMatrix();
            glRotatef(38.0f, 1.0f, 0.0f, 0.4f);
            glutSolidTorus(0.024, 0.186, 10, 24);
        glPopMatrix();

        // Medalhao/bolinha amarela de destaque na frente e verso
        glColor3f(1.00f, 0.84f, 0.22f);
        for (int face = -1; face <= 1; face += 2) {
            glPushMatrix();
                glTranslatef(0.0f, 0.0f, static_cast<float>(face) * 0.185f);
                glScalef(1.0f, 1.0f, 0.35f);
                glutSolidSphere(0.068, 12, 8);
            glPopMatrix();
        }

        // Alca/laco de mordedor no topo
        glColor3f(1.00f, 0.78f, 0.20f);
        glPushMatrix();
            glTranslatef(0.0f, 0.22f, 0.0f);
            glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
            glutSolidTorus(0.024, 0.075, 10, 18);
        glPopMatrix();
        glEndList();
    }

    // 6. Botinhas individuais do Superpulo acopladas as 4 patas (0 = esquerda, 1 = direita)
    for (int sideIdx = 0; sideIdx < 2; ++sideIdx) {
        const float sideSign = (sideIdx == 0) ? -1.0f : 1.0f;
        dogBootLists_[static_cast<std::size_t>(sideIdx)] = glGenLists(1);
        if (dogBootLists_[static_cast<std::size_t>(sideIdx)] == 0u) {
            continue;
        }
        glNewList(dogBootLists_[static_cast<std::size_t>(sideIdx)], GL_COMPILE);

        const int kSlices = 14;
        auto drawOvalPrism = [&](float cy, float h, float rxBot, float rzBot, float rxTop, float rzTop, float cz) {
            const float yBot = cy;
            const float yTop = cy + h;
            glBegin(GL_QUAD_STRIP);
            for (int s = 0; s <= kSlices; ++s) {
                const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(kSlices);
                const float ca = std::cos(a);
                const float sa = std::sin(a);
                const float nxTop = ca / rxTop;
                const float nzTop = -sa / rzTop;
                const float lenTop = std::sqrt(nxTop * nxTop + nzTop * nzTop);
                glNormal3f(nxTop / lenTop, 0.0f, nzTop / lenTop);
                glVertex3f(ca * rxTop, yTop, cz - sa * rzTop);

                const float nxBot = ca / rxBot;
                const float nzBot = -sa / rzBot;
                const float lenBot = std::sqrt(nxBot * nxBot + nzBot * nzBot);
                glNormal3f(nxBot / lenBot, 0.0f, nzBot / lenBot);
                glVertex3f(ca * rxBot, yBot, cz - sa * rzBot);
            }
            glEnd();

            glBegin(GL_TRIANGLE_FAN);
            glNormal3f(0.0f, 1.0f, 0.0f);
            glVertex3f(0.0f, yTop, cz);
            for (int s = 0; s <= kSlices; ++s) {
                const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(kSlices);
                glVertex3f(std::cos(a) * rxTop, yTop, cz - std::sin(a) * rzTop);
            }
            glEnd();

            glBegin(GL_TRIANGLE_FAN);
            glNormal3f(0.0f, -1.0f, 0.0f);
            glVertex3f(0.0f, yBot, cz);
            for (int s = kSlices; s >= 0; --s) {
                const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(kSlices);
                glVertex3f(std::cos(a) * rxBot, yBot, cz - std::sin(a) * rzBot);
            }
            glEnd();
        };

        // 1) Solado esportivo creme com base plana >= +0.001m (nunca atravessa o chao)
        glColor3f(0.98f, 0.95f, 0.86f);
        drawOvalPrism(0.001f, 0.019f, 0.052f, 0.068f, 0.052f, 0.068f, -0.002f);

        // 2) Biqueira / peito da botinha verde-esmeralda
        glColor3f(0.16f, 0.86f, 0.48f);
        glPushMatrix();
            glTranslatef(0.0f, 0.032f, -0.003f);
            glScalef(0.050f, 0.022f, 0.066f);
            glutSolidSphere(1.0, 14, 10);
        glPopMatrix();

        // 3) Cano / tornozelo verde-esmeralda envolvendo a pata
        drawOvalPrism(0.024f, 0.059f, 0.049f, 0.051f, 0.050f, 0.052f, 0.015f);

        // 4) Faixa branca no tornozelo
        glColor3f(0.98f, 0.99f, 1.00f);
        glPushMatrix();
            glTranslatef(0.0f, 0.082f, 0.015f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            glutSolidTorus(0.0105, 0.043, 8, 16);
        glPopMatrix();

        // 5) Asinha dourada na lateral externa da pata
        glColor3f(1.00f, 0.84f, 0.18f);
        glPushMatrix();
            glTranslatef(sideSign * 0.051f, 0.058f, 0.022f);
            glRotatef(sideSign * -18.0f, 0.0f, 1.0f, 0.0f);
            glRotatef(24.0f, 1.0f, 0.0f, 0.0f);
            glScalef(0.011f, 0.020f, 0.038f);
            glutSolidSphere(1.0, 10, 8);
        glPopMatrix();

        glEndList();
    }
}

void Renderer::destroyProceduralDisplayLists() {
    if (skyDomeList_ != 0u) {
        glDeleteLists(skyDomeList_, 1);
        skyDomeList_ = 0u;
    }
    if (unitSphereLowList_ != 0u) {
        glDeleteLists(unitSphereLowList_, 1);
        unitSphereLowList_ = 0u;
    }
    if (unitConeLowList_ != 0u) {
        glDeleteLists(unitConeLowList_, 1);
        unitConeLowList_ = 0u;
    }
    if (biscuitList_ != 0u) {
        glDeleteLists(biscuitList_, 1);
        biscuitList_ = 0u;
    }
    for (std::size_t i = 0; i < powerUpLists_.size(); ++i) {
        if (powerUpLists_[i] != 0u) {
            glDeleteLists(powerUpLists_[i], 1);
            powerUpLists_[i] = 0u;
        }
    }
    for (std::size_t i = 0; i < dogBootLists_.size(); ++i) {
        if (dogBootLists_[i] != 0u) {
            glDeleteLists(dogBootLists_[i], 1);
            dogBootLists_[i] = 0u;
        }
    }
}

void Renderer::reshape(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    viewportWidth_ = width;
    viewportHeight_ = height;
    glViewport(0, 0, viewportWidth_, viewportHeight_);
}

void Renderer::setMouseCursor(int windowX, int windowY) {
    mouseWindowX_ = windowX;
    mouseWindowY_ = windowY;
    mousePosValid_ = true;
}

void Renderer::clearMouseCursor() {
    mousePosValid_ = false;
}

HudHitAction Renderer::hitTestHud(const Game& game, int windowX, int windowY) const {
    if (viewportWidth_ <= 0 || viewportHeight_ <= 0) {
        return HudHitAction::None;
    }
    const float hudX = static_cast<float>(windowX);
    const float hudY = static_cast<float>(viewportHeight_ - windowY);
    return HUD::hitTest(game.hudSnapshot(), viewportWidth_, viewportHeight_, hudX, hudY);
}

void Renderer::render(const Game& game) const {
    if (viewportWidth_ <= 0 || viewportHeight_ <= 0) {
        return;
    }
    renderNoSwap(game);
    glutSwapBuffers();
}

// APRESENTACAO - Pipeline visual do quadro (OpenGL fixed-function).
// Limpamos cor/profundidade, definimos perspectiva e camera, desenhamos cenario
// e personagens, depois sobrepomos o HUD. Game chega como const: o desenho
// consulta snapshots, sem decidir pontuacao, captura ou movimento dos personagens.
// Depth test resolve oclusao; culling descarta faces traseiras.
void Renderer::renderNoSwap(const Game& game) const {
    if (viewportWidth_ <= 0 || viewportHeight_ <= 0) {
        return;
    }

    frameStats_ = RenderFrameStats();
    frameStats_.loadedModels =
        assets_.houseModelCount() + assets_.treeModelCount() +
        assets_.carModelCount() + assets_.vanModelCount() + assets_.truckModelCount() +
        assets_.sceneryPropCount() +
        (assets_.hasDogModel(DogBreed::Poodle) ? 1 : 0) +
        (assets_.hasDogModel(DogBreed::Corgi) ? 1 : 0) +
        (assets_.hasDogModel(DogBreed::Husky) ? 1 : 0) +
        (assets_.hasDogModel(DogBreed::Beagle) ? 1 : 0) +
        (assets_.hasOwnerModel(OwnerAvatar::Clara) ? 1 : 0) +
        (assets_.hasOwnerModel(OwnerAvatar::Maya) ? 1 : 0) +
        (assets_.hasOwnerModel(OwnerAvatar::Sofia) ? 1 : 0) +
        (assets_.hasOwnerModel(OwnerAvatar::Lia) ? 1 : 0) +
        (assets_.hasBiscuitModel() ? 1 : 0);
    frameStats_.loadedTextures = assets_.loadedTextureCount();

    const RenderDebugOptions& options = game.renderOptions();
    const bool cleanMainMenu =
        game.state() == GameState::Menu &&
        game.menuScreen() == MenuScreen::Main;

    if (cleanMainMenu) {
        glClearColor(0.10f, 0.14f, 0.20f, 1.0f);
    } else {
        glClearColor(palette_.skyHorizon.x, palette_.skyHorizon.y,
                     palette_.skyHorizon.z, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glShadeModel(options.smoothShading ? GL_SMOOTH : GL_FLAT);

    applyProjection(game.camera());
    Vec3 activeCameraEye = game.camera().position();
    bool cullBehindCamera = false;
    if (game.isIntroCutsceneActive()) {
        applyIntroCutsceneCamera(game, activeCameraEye);
    } else if (game.isEndCutsceneActive()) {
        applyGameOverCutsceneCamera(game, activeCameraEye);
    } else if (game.state() == GameState::Menu && !cleanMainMenu) {
        const float menuTime = game.biscuitAnimTime();
        activeCameraEye = Vec3(2.4f * std::sin(menuTime * 0.18f), 4.2f,
                               12.0f + 0.8f * std::cos(menuTime * 0.15f));
        applyMenuCamera(menuTime);
    } else if (!cleanMainMenu) {
        applyCamera(game.camera());
        cullBehindCamera = (game.camera().mode() == CameraMode::ThirdPerson);
    }

    if (!cleanMainMenu) {
        // 1. Ceu estilizado com gradiente de fim de tarde e nuvens em movimento (independente de fog/luz)
        drawSkyDomeAndClouds(activeCameraEye, game.biscuitAnimTime());

        setupLighting(options);
        setupFog(options);

        // 2. Camadas distantes de horizonte (colinas, arvores e baloes aereos sem colisao)
        drawHorizonBackdrop(activeCameraEye, game.biscuitAnimTime(), !cullBehindCamera);

        drawWorld(game.world(), game.biscuitAnimTime(), activeCameraEye, cullBehindCamera, game.player().isMischiefActive());
        const DogRenderState dogState = game.dogRenderState();
        const OwnerRenderState ownerState = game.ownerRenderState();
        drawDogProxy(dogState);
        drawOwnerProxy(ownerState);
        updateAndDrawGameplayParticles(game, dogState, ownerState);

        if (dogState.leashVisible && ownerState.leashVisible) {
            const Vec3 handAnchor = assets_.hasOwnerModel(ownerState.avatar)
                ? computeIntroOwnerHandWorld(ownerState)
                : ownerState.leashHandWorld;
            const Vec3 collarAnchor = assets_.hasDogModel(dogState.breed)
                ? computeIntroDogCollarWorld(dogState)
                : dogState.leashCollarWorld;
            drawIntroLeash(handAnchor, collarAnchor, dogState.collarColor);
        }
        const IntroStimulusRenderState introStimulus = game.introStimulusRenderState();
        if (introStimulus.visible) {
            drawIntroStimulus(introStimulus);
        }
        drawParticles(game.particleSystem());

        if (options.debugOverlay) {
            drawDebugOverlay3D(game);
        }
    }

    // HUD 2D independente da camera 3D
    const DebugHudSnapshot snapshot = game.hudSnapshot();
    const HudHitAction hoveredAction = mousePosValid_
        ? HUD::hitTest(
            snapshot,
            viewportWidth_,
            viewportHeight_,
            static_cast<float>(mouseWindowX_),
            static_cast<float>(viewportHeight_ - mouseWindowY_)
        )
        : HudHitAction::None;
    hud_.render(snapshot, viewportWidth_, viewportHeight_, hoveredAction);

    // Vitrine 3D na tela de selecao de cachorro (reutiliza o mesmo drawDogProxy)
    if (game.state() == GameState::Menu && game.menuScreen() == MenuScreen::DogSelect) {
        drawDogSelectPreview3D(game);
    }
}

// APRESENTACAO - Projecao perspectiva: objetos distantes parecem menores.
// FOV controla a abertura da visao; aspect acompanha a proporcao da janela;
// near/far delimitam o volume visivel. A matriz de projecao nao move o jogador.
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

// APRESENTACAO - gluLookAt monta a transformacao de visualizacao com olho, alvo
// e vetor para cima. A camera muda como vemos o mundo, nao suas coordenadas.
// O shake adiciona deslocamentos pequenos para comunicar impactos.
void Renderer::applyCamera(const Camera& camera) const {
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const Vec3 shake = camera.shakeOffset();
    const Vec3 eye = camera.position() + shake;
    const Vec3 center = camera.target() + shake * 0.55f;
    const Vec3& up = camera.up();
    gluLookAt(
        static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z),
        static_cast<double>(center.x), static_cast<double>(center.y), static_cast<double>(center.z),
        static_cast<double>(up.x), static_cast<double>(up.y), static_cast<double>(up.z)
    );
}

void Renderer::applyMenuCamera(float animTime) const {
    const float angle = animTime * 0.18f;
    const float eyeX = 2.4f * std::sin(angle);
    const float eyeZ = 12.0f + 0.8f * std::cos(animTime * 0.15f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(eyeX, 4.2, eyeZ, 0.0, 1.15, -5.0, 0.0, 1.0, 0.0);
}

void Renderer::applyIntroCutsceneCamera(const Game& game, Vec3& outEye) const {
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    const float introOriginZ = (game.gameMode() == GameMode::Escape) ? 6.0f : 0.0f;
    const float t = game.introAnimTime();
    const float uWalk = clamp(t / config::kIntroPhase2BreakEnd, 0.0f, 1.0f);

    // Aproxima sutilmente na Etapa 2 (borboleta proximo ao cachorro) para leitura clara da motivacao
    float stage2Zoom = 0.0f;
    if (t >= config::kIntroPhase1WalkEnd && t <= config::kIntroPhase2BreakEnd) {
        const float span = config::kIntroPhase2BreakEnd - config::kIntroPhase1WalkEnd;
        const float u2 = (span > kEpsilon) ? clamp((t - config::kIntroPhase1WalkEnd) / span, 0.0f, 1.0f) : 0.0f;
        stage2Zoom = std::sin(u2 * kPi);
    }

    const Vec3 frontEye(
        lerp(2.20f, 1.82f, uWalk) - 0.34f * stage2Zoom,
        lerp(1.52f, 1.40f, uWalk) - 0.24f * stage2Zoom,
        lerp(introOriginZ - 0.55f, introOriginZ - 2.15f, uWalk) + 0.36f * stage2Zoom
    );
    const Vec3 frontTarget(
        lerp(0.55f, 0.22f, uWalk) + 0.14f * stage2Zoom,
        lerp(0.88f, 0.72f, uWalk) - 0.10f * stage2Zoom,
        lerp(introOriginZ + 3.15f, introOriginZ + 0.85f, uWalk)
    );

    Vec3 eye = frontEye;
    Vec3 target = frontTarget;

    if (t >= config::kIntroPhase2BreakEnd) {
        const float denom = config::kIntroCutsceneDuration - config::kIntroPhase2BreakEnd;
        const float rawBlend = (denom > kEpsilon)
            ? clamp((t - config::kIntroPhase2BreakEnd) / denom, 0.0f, 1.0f)
            : 1.0f;
        const float camBlend = rawBlend * rawBlend * (3.0f - 2.0f * rawBlend);
        const Camera& cam = game.camera();
        const float arcWeight = std::sin(camBlend * kPi);
        const Vec3 arcOffset(1.40f * arcWeight, 0.55f * arcWeight, 0.0f);

        eye = lerp(frontEye, cam.position(), camBlend) + arcOffset;
        target = lerp(frontTarget, cam.target(), camBlend);
    }

    outEye = eye;
    const Vec3& up = game.camera().up();
    gluLookAt(
        static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z),
        static_cast<double>(target.x), static_cast<double>(target.y), static_cast<double>(target.z),
        static_cast<double>(up.x), static_cast<double>(up.y), static_cast<double>(up.z)
    );
}

void Renderer::applyGameOverCutsceneCamera(const Game& game, Vec3& outEye) const {
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    const Camera& cam = game.camera();
    const float t = game.gameOverAnimTime();
    const float rawBlend = clamp(t / 0.95f, 0.0f, 1.0f);
    const float camBlend = rawBlend * rawBlend * (3.0f - 2.0f * rawBlend);

    Vec3 cutEye;
    Vec3 charFocus;

    if (game.isRescueGameOverCutsceneActive()) {
        const Vec3 ownerPos = game.player().position();
        const float baseY = game.player().supportHeight();
        const float sideSign = (ownerPos.x > 0.5f) ? -1.0f : 1.0f;

        if (game.gameOverReason() == GameOverReason::DogEscaped) {
            // Enquadra a tutora ofegante/frustrada em 3/4 com a rua a frente visivel (cachorro fugindo)
            cutEye = Vec3(
                ownerPos.x + sideSign * 2.15f,
                baseY + 1.60f,
                ownerPos.z + 2.45f
            );
            charFocus = Vec3(
                ownerPos.x,
                baseY + 1.04f,
                ownerPos.z - 0.45f
            );
        } else {
            // Enquadra a tutora caindo/sentada com estrelas de tontura atras (+Z) do obstaculo batido
            cutEye = Vec3(
                ownerPos.x + sideSign * 2.25f,
                baseY + 1.38f,
                ownerPos.z + 2.75f
            );
            charFocus = Vec3(
                ownerPos.x,
                baseY + 0.74f,
                ownerPos.z + 0.68f
            );
        }
    } else {
        const Vec3 dogPos = (game.gameMode() == GameMode::Rescue)
            ? game.dogAI().position()
            : game.player().position();
        const float baseY = (game.gameMode() == GameMode::Rescue)
            ? game.dogAI().supportHeight()
            : game.player().supportHeight();
        // Fica no lado aberto da pista e atras (+Z) do obstaculo batido para jamais atravessar veiculos
        const float sideSign = (dogPos.x > 0.5f) ? -1.0f : 1.0f;

        cutEye = Vec3(
            dogPos.x + sideSign * 2.45f,
            baseY + 1.62f,
            dogPos.z + 2.25f
        );
        charFocus = Vec3(
            dogPos.x,
            baseY + 0.98f,
            dogPos.z + 0.28f
        );
    }

    // Quando o card FIM DE JOGO aparece na esquerda (t >= 1.55s), desloca levemente o foco
    // para que a tutora segurando o cachorro fique perfeitamente enquadrada na metade direita
    const float rawPan = clamp((t - 1.55f) / 0.45f, 0.0f, 1.0f);
    const float panBlend = rawPan * rawPan * (3.0f - 2.0f * rawPan);
    const Vec3 forward = (charFocus - cutEye).normalized();
    const Vec3 right = cross(forward, Vec3(0.0f, 1.0f, 0.0f)).normalized();
    const Vec3 cutTarget = charFocus - right * (0.72f * panBlend);

    const Vec3 eye = lerp(cam.position(), cutEye, camBlend);
    const Vec3 target = lerp(cam.target(), cutTarget, camBlend);
    outEye = eye;
    const Vec3& up = cam.up();

    gluLookAt(
        static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z),
        static_cast<double>(target.x), static_cast<double>(target.y), static_cast<double>(target.z),
        static_cast<double>(up.x), static_cast<double>(up.y), static_cast<double>(up.z)
    );
}

// APRESENTACAO - Iluminacao por normais e materiais, sem shaders programaveis.
// A componente ambiente evita preto absoluto; a difusa evidencia o volume;
// a especular produz brilho. Nas luzes abaixo, w=0 representa uma direcao
// distante (sol/preenchimento), em vez de uma lampada em um ponto.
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

    // Sol direcional de fim de tarde (incidencia diagonal lateral-superior em coordenadas do mundo)
    const GLfloat sunDir[4] = {0.64f, 0.72f, 0.36f, 0.0f};
    const GLfloat sunDiffuse[4] = {
        palette_.sunDiffuse.x, palette_.sunDiffuse.y, palette_.sunDiffuse.z, 1.0f
    };
    const GLfloat sunAmbient[4] = {
        palette_.sunAmbient.x, palette_.sunAmbient.y, palette_.sunAmbient.z, 1.0f
    };
    const GLfloat sunSpecular[4] = {
        palette_.sunSpecular.x, palette_.sunSpecular.y, palette_.sunSpecular.z, 1.0f
    };

    glLightfv(GL_LIGHT0, GL_POSITION, sunDir);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, sunDiffuse);
    glLightfv(GL_LIGHT0, GL_AMBIENT, sunAmbient);
    glLightfv(GL_LIGHT0, GL_SPECULAR, sunSpecular);

    // Preenchimento celeste frio de baixa intensidade no lado oposto (evita sombras pretas sem achatar contraste)
    const GLfloat fillDir[4] = {-0.62f, 0.38f, -0.52f, 0.0f};
    const GLfloat fillDiffuse[4] = {
        palette_.fillDiffuse.x, palette_.fillDiffuse.y, palette_.fillDiffuse.z, 1.0f
    };
    const GLfloat fillAmbient[4] = {
        palette_.fillAmbient.x, palette_.fillAmbient.y, palette_.fillAmbient.z, 1.0f
    };
    const GLfloat fillSpecular[4] = {0.0f, 0.0f, 0.0f, 1.0f};

    glLightfv(GL_LIGHT1, GL_POSITION, fillDir);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fillDiffuse);
    glLightfv(GL_LIGHT1, GL_AMBIENT, fillAmbient);
    glLightfv(GL_LIGHT1, GL_SPECULAR, fillSpecular);
}

// APRESENTACAO - A neblina linear mistura objetos distantes com a cor do horizonte.
// Ela reforca profundidade e suaviza o limite visivel dos segmentos da pista.
void Renderer::setupFog(const RenderDebugOptions& options) const {
    if (!options.fogEnabled) {
        glDisable(GL_FOG);
        return;
    }

    const GLfloat fogColor[4] = {
        palette_.fogColor.x,
        palette_.fogColor.y,
        palette_.fogColor.z,
        1.0f
    };
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_START, config::kFogStart);
    glFogf(GL_FOG_END, config::kFogEnd);
}

void Renderer::drawSkyDomeAndClouds(const Vec3& cameraEye, float animTime) const {
    glPushAttrib(
        GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT |
        GL_CURRENT_BIT | GL_POLYGON_BIT
    );
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);

    glPushMatrix();
    glTranslatef(cameraEye.x, cameraEye.y - 2.0f, cameraEye.z);

    // 1. Cupula de ceu com gradiente + halo solar pre-compilados em Display List
    if (skyDomeList_ != 0u) {
        glCallList(skyDomeList_);
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 2. Nuvens cartoon estilizadas com deriva lenta dependente do tempo acumulado
    const GLuint cloudTex = assets_.environmentTextureId(EnvironmentTexture::Cloud);
    if (cloudTex != 0u) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, cloudTex);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

        struct CloudSpec {
            float azimuthDeg;
            float heightY;
            float dist;
            float width;
            float height;
            float speedDeg;
            float alpha;
        };
        const CloudSpec kClouds[12] = {
            {-52.0f, 31.0f, 118.0f, 29.0f, 13.5f, 0.24f, 0.90f},
            {-28.0f, 24.0f, 122.0f, 24.0f, 11.2f, 0.19f, 0.86f},
            { -6.0f, 36.0f, 114.0f, 32.0f, 14.5f, 0.22f, 0.88f},
            { 16.0f, 21.0f, 124.0f, 26.0f, 11.8f, 0.17f, 0.84f},
            { 39.0f, 34.0f, 116.0f, 30.0f, 13.6f, 0.25f, 0.92f},
            { 64.0f, 26.0f, 120.0f, 25.0f, 11.4f, 0.20f, 0.85f},
            {102.0f, 30.0f, 118.0f, 28.0f, 12.8f, 0.18f, 0.80f},
            {148.0f, 28.0f, 120.0f, 26.0f, 12.0f, 0.21f, 0.78f},
            {-140.0f, 33.0f, 118.0f, 30.0f, 13.0f, 0.23f, 0.78f},
            { -95.0f, 25.0f, 122.0f, 24.0f, 11.0f, 0.19f, 0.82f},
            { -18.0f, 44.0f, 108.0f, 22.0f, 10.2f, 0.28f, 0.76f},
            {  26.0f, 42.0f, 110.0f, 23.0f, 10.6f, 0.26f, 0.78f}
        };

        for (int i = 0; i < 12; ++i) {
            const CloudSpec& c = kClouds[i];
            const float az = (c.azimuthDeg + animTime * c.speedDeg) * (kPi / 180.0f);
            const float cx = std::sin(az) * c.dist;
            const float cz = -std::cos(az) * c.dist;
            const float yawDeg = -c.azimuthDeg - animTime * c.speedDeg;
            const float hw = c.width * 0.5f;
            const float hh = c.height * 0.5f;

            glPushMatrix();
                glTranslatef(cx, c.heightY, cz);
                glRotatef(yawDeg, 0.0f, 1.0f, 0.0f);
                glColor4f(1.0f, 0.98f, 0.94f, c.alpha);
                glBegin(GL_QUADS);
                    glTexCoord2f(0.0f, 0.0f); glVertex3f(-hw, -hh, 0.0f);
                    glTexCoord2f(1.0f, 0.0f); glVertex3f( hw, -hh, 0.0f);
                    glTexCoord2f(1.0f, 1.0f); glVertex3f( hw,  hh, 0.0f);
                    glTexCoord2f(0.0f, 1.0f); glVertex3f(-hw,  hh, 0.0f);
                glEnd();
            glPopMatrix();
        }
        glBindTexture(GL_TEXTURE_2D, 0u);
        glDisable(GL_TEXTURE_2D);
    }

    glPopMatrix();
    glPopAttrib();
}

void Renderer::drawHorizonBackdrop(const Vec3& cameraEye, float animTime, bool includeRearBackdrop) const {
    // Terreno estendido + colinas suaves + silhuetas distantes acompanhando o avanco em Z
    // (sem colisoes, baixo custo geometrico, derretendo suavemente na neblina do horizonte)
    const float baseZ = std::floor(cameraEye.z / 36.0f) * 36.0f;
    const float roadOuterGrassX = config::kRoadWidth * 0.5f + config::kSidewalkWidth + config::kGrassWidth + 14.0f;
    const float rearGrassLimit = includeRearBackdrop ? (baseZ + 175.0f) : (baseZ + 45.0f);

    applyMaterialStyle(MaterialKind::MatteTerrain);

    // 1. Extensao suave do campo alem dos lotes residenciais (elimina o corte abrupto do gramado)
    glColor3f(palette_.farHillNear.x, palette_.farHillNear.y, palette_.farHillNear.z);
    drawGroundQuad(-130.0f, -roadOuterGrassX + 0.2f, -0.04f, baseZ - 175.0f, rearGrassLimit);
    drawGroundQuad(roadOuterGrassX - 0.2f, 130.0f, -0.04f, baseZ - 175.0f, rearGrassLimit);

    // 2. Silhuetas suaves de arvores e colinas distantes nos dois lados do bairro (deterministicas por bloco Z)
    const int kMaxBlock = includeRearBackdrop ? 4 : 1;
    for (int side = -1; side <= 1; side += 2) {
        const float s = static_cast<float>(side);
        for (int k = -4; k <= kMaxBlock; ++k) {
            const float blockZ = baseZ + static_cast<float>(k) * 36.0f;
            const int hash = static_cast<int>(std::fabs(blockZ * 0.37f)) + (side < 0 ? 11 : 29);

            // Colina baixa arredondada atras das casas (usando Display List pre-compilada)
            const float hillX = s * (58.0f + static_cast<float>((hash * 7) % 14));
            const float hillH = 8.5f + static_cast<float>((hash * 13) % 7);
            const float hillR = 26.0f + static_cast<float>((hash * 5) % 10);
            glColor3f(palette_.farHillMid.x, palette_.farHillMid.y, palette_.farHillMid.z);
            glPushMatrix();
                glTranslatef(hillX, -2.0f, blockZ - 10.0f);
                glScalef(hillR * 0.70f, hillH, hillR);
                if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 7, 5); }
            glPopMatrix();

            // Silhuetas suaves de arvores distantes (Display List de cone low-poly)
            const float treeBandX = s * (35.5f + static_cast<float>((hash * 11) % 10));
            glColor3f(palette_.farHillNear.x * 0.90f, palette_.farHillNear.y * 0.92f, palette_.farHillNear.z * 0.94f);
            glPushMatrix();
                glTranslatef(treeBandX, 0.0f, blockZ - 4.0f);
                glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
                glScalef(2.6f, 2.6f, 5.4f);
                if (unitConeLowList_ != 0u) { glCallList(unitConeLowList_); } else { glutSolidCone(1.0, 1.0, 7, 1); }
            glPopMatrix();

            glColor3f(palette_.farHillMid.x * 0.94f, palette_.farHillMid.y * 0.96f, palette_.farHillMid.z * 0.96f);
            glPushMatrix();
                glTranslatef(treeBandX + s * 4.4f, 0.0f, blockZ - 21.0f);
                glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
                glScalef(2.9f, 2.9f, 6.0f);
                if (unitConeLowList_ != 0u) { glCallList(unitConeLowList_); } else { glutSolidCone(1.0, 1.0, 7, 1); }
            glPopMatrix();

            // Casinha simplificada ao fundo (silhueta de bairro residencial amplo)
            const float bgHouseX = s * (31.5f + static_cast<float>((hash * 3) % 7));
            glColor3f(palette_.farSilhouetteWall.x, palette_.farSilhouetteWall.y, palette_.farSilhouetteWall.z);
            glPushMatrix();
                glTranslatef(bgHouseX, 2.0f, blockZ - 14.0f);
                drawBox(4.8f, 4.0f, 5.4f);
            glPopMatrix();
            glColor3f(palette_.farSilhouetteRoof.x, palette_.farSilhouetteRoof.y, palette_.farSilhouetteRoof.z);
            glPushMatrix();
                glTranslatef(bgHouseX, 4.0f, blockZ - 14.0f);
                drawPitchedRoof(5.2f, 1.6f, 5.8f);
            glPopMatrix();

            frameStats_.renderedObjects += 5;
        }
    }

    // 3. Cordilheira suave ao fundo do horizonte (-Z distante, e +Z quando a camera olha para tras nas cutscenes)
    const float farZ = cameraEye.z - 142.0f;
    glColor3f(palette_.farHillFar.x, palette_.farHillFar.y, palette_.farHillFar.z);
    for (int i = -3; i <= 3; ++i) {
        const float hx = static_cast<float>(i) * 38.0f;
        const float hh = 11.0f + ((i * i) % 3) * 4.5f;
        glPushMatrix();
            glTranslatef(hx, -2.5f, farZ - ((i % 2 == 0) ? 4.0f : 0.0f));
            glScalef(28.0f, hh, 16.0f);
            if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 7, 5); }
        glPopMatrix();
        ++frameStats_.renderedObjects;
    }
    if (includeRearBackdrop) {
        const float rearFarZ = cameraEye.z + 142.0f;
        for (int i = -3; i <= 3; ++i) {
            const float hx = static_cast<float>(i) * 38.0f;
            const float hh = 11.0f + (((i + 1) * (i + 1)) % 3) * 4.5f;
            glPushMatrix();
                glTranslatef(hx, -2.5f, rearFarZ + ((i % 2 == 0) ? 4.0f : 0.0f));
                glScalef(28.0f, hh, 16.0f);
                if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 7, 5); }
            glPopMatrix();
            ++frameStats_.renderedObjects;
        }
    }

    // 4. Baloes de ar quente 3D estilizados flutuando alto no ceu de fim de tarde (sem colisao)
    const SceneryPropAsset* balloonA = assets_.sceneryProp(SceneryPropKind::SkyBalloonA);
    const SceneryPropAsset* balloonB = assets_.sceneryProp(SceneryPropKind::SkyBalloonB);
    if (balloonA != nullptr || balloonB != nullptr) {
        struct BalloonPlacement {
            float x;
            float baseY;
            float zAhead;
            float scaleMul;
            float bobPhase;
            bool useA;
        };
        const BalloonPlacement kBalloons[3] = {
            {-28.0f, 18.5f, 88.0f, 0.92f, 0.0f, true},
            { 34.0f, 22.0f, 112.0f, 1.00f, 2.1f, false},
            {-14.0f, 25.0f, 128.0f, 0.85f, 4.3f, false}
        };
        applyMaterialStyle(MaterialKind::Default);
        for (int i = 0; i < 3; ++i) {
            const SceneryPropKind kind = kBalloons[i].useA
                ? (balloonA != nullptr ? SceneryPropKind::SkyBalloonA : SceneryPropKind::SkyBalloonB)
                : (balloonB != nullptr ? SceneryPropKind::SkyBalloonB : SceneryPropKind::SkyBalloonA);
            const SceneryPropAsset* bAsset = assets_.sceneryProp(kind);
            if (bAsset == nullptr) {
                continue;
            }
            const float bob = 1.15f * std::sin(animTime * 0.65f + kBalloons[i].bobPhase);
            const float swayX = 1.40f * std::sin(animTime * 0.30f + kBalloons[i].bobPhase * 1.3f);
            const float yaw = 18.0f * std::sin(animTime * 0.25f + kBalloons[i].bobPhase);
            const float sc = bAsset->recommendedScale * kBalloons[i].scaleMul;
            glPushMatrix();
                glTranslatef(kBalloons[i].x + swayX, kBalloons[i].baseY + bob, cameraEye.z - kBalloons[i].zAhead);
                glRotatef(yaw, 0.0f, 1.0f, 0.0f);
                glScalef(sc, sc, sc);
                assets_.drawSceneryProp(kind);
            glPopMatrix();
            ++frameStats_.renderedObjects;
        }
    }

    applyMaterialStyle(MaterialKind::Default);
}

void Renderer::drawWorld(
    const World& world,
    float biscuitAnimTime,
    const Vec3& cameraEye,
    bool cullBehindCamera,
    bool mischiefActive
) const {
    const int count = world.segmentCount();
    float maxZBack = -1e9f;
    for (int i = 0; i < count; ++i) {
        const Segment& seg = world.segmentAtOrder(i);
        if (seg.zBack > maxZBack) {
            maxZBack = seg.zBack;
        }
        // Frustum/distance culling de segmento totalmente atras da camera em 3a pessoa
        if (cullBehindCamera && seg.zFront > cameraEye.z + 10.0f) {
            frameStats_.culledObjects += 10;
            continue;
        }
        drawSegment(world, seg, biscuitAnimTime, cameraEye, cullBehindCamera, mischiefActive);
    }

    // Extensao visual continua da rua e vizinhanca atras do primeiro segmento (+Z)
    // para eliminar limites visiveis do mapa em cutscenes e cameras laterais/orbitais
    if (!cullBehindCamera && count > 0) {
        drawRearStreetExtension(world, maxZBack, biscuitAnimTime);
    }
}

void Renderer::drawRearStreetExtension(const World& world, float maxZBack, float biscuitAnimTime) const {
    const int count = world.segmentCount();
    if (count <= 0) {
        return;
    }

    const float segLen = config::kSegmentLength;
    const float roadHalfW = config::kRoadWidth * 0.5f;
    const float sidewalkOuterX = roadHalfW + config::kSidewalkWidth;
    const float grassOuterX = sidewalkOuterX + config::kGrassWidth + 14.0f;
    const float swY = config::kSidewalkHeight;
    const float curbW = 0.22f;
    const float shoulderX = roadHalfW - 0.30f;
    const float lineHalfW = config::kLaneLineWidth * 0.5f;
    const float dividerLeftX = -config::kLaneWidth * 0.5f;
    const float dividerRightX = config::kLaneWidth * 0.5f;
    const float dashStep = config::kLaneDashLength + config::kLaneDashGap;
    const float gutterW = 0.24f;

    const GLuint asphaltTex = assets_.environmentTextureId(EnvironmentTexture::Asphalt);
    const GLuint sidewalkTex = assets_.environmentTextureId(EnvironmentTexture::Sidewalk);
    const GLuint grassTex = assets_.environmentTextureId(EnvironmentTexture::Grass);

    const int kRearSlices = 6; // +108 m atras do segmento inicial, fundindo-se na neblina
    for (int slice = 0; slice < kRearSlices; ++slice) {
        const float zFront = maxZBack + static_cast<float>(slice) * segLen;
        const float zBack = zFront + segLen;
        const Segment& tmpl = world.segmentAtOrder((slice + 1) % count);

        applyMaterialStyle(MaterialKind::MatteTerrain);

        // Asfalto continuo
        if (asphaltTex != 0u) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, asphaltTex);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glColor3f(0.98f, 0.98f, 0.99f);
            drawTexturedGroundQuad(
                -roadHalfW, roadHalfW, 0.0f, zFront, zBack,
                -roadHalfW / 4.8f, roadHalfW / 4.8f,
                -zFront / 4.8f, -zBack / 4.8f
            );
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        } else {
            glColor3f(palette_.asphalt.x, palette_.asphalt.y, palette_.asphalt.z);
            drawGroundQuad(-roadHalfW, roadHalfW, 0.0f, zFront, zBack);
        }

        // Sarjetas + linhas de acostamento + faixas tracejadas
        glColor3f(palette_.gutter.x, palette_.gutter.y, palette_.gutter.z);
        drawGroundQuad(-roadHalfW, -roadHalfW + gutterW, 0.004f, zFront, zBack);
        drawGroundQuad(roadHalfW - gutterW, roadHalfW, 0.004f, zFront, zBack);

        glColor3f(palette_.shoulderLine.x, palette_.shoulderLine.y, palette_.shoulderLine.z);
        drawGroundQuad(-shoulderX - lineHalfW, -shoulderX + lineHalfW, 0.012f, zFront, zBack);
        drawGroundQuad(shoulderX - lineHalfW, shoulderX + lineHalfW, 0.012f, zFront, zBack);

        glColor3f(palette_.laneMarking.x, palette_.laneMarking.y, palette_.laneMarking.z);
        const int kFirst = static_cast<int>(std::floor(-zBack / dashStep)) - 1;
        const int kLast = static_cast<int>(std::ceil(-zFront / dashStep)) + 1;
        for (int k = kFirst; k <= kLast; ++k) {
            const float rawBack = -(static_cast<float>(k) * dashStep + 0.6f);
            const float rawFront = rawBack - config::kLaneDashLength;
            const float dashBack = (rawBack < zBack) ? rawBack : zBack;
            const float dashFront = (rawFront > zFront) ? rawFront : zFront;
            if (dashBack - dashFront > 0.04f) {
                drawGroundQuad(dividerLeftX - lineHalfW, dividerLeftX + lineHalfW, 0.014f, dashFront, dashBack);
                drawGroundQuad(dividerRightX - lineHalfW, dividerRightX + lineHalfW, 0.014f, dashFront, dashBack);
            }
        }

        // Calcadas, meio-fio e gramado escuro
        for (int side = -1; side <= 1; side += 2) {
            const bool isLeft = (side < 0);
            const float innerX = isLeft ? -(roadHalfW + curbW) : (roadHalfW + curbW);
            const float outerX = isLeft ? -sidewalkOuterX : sidewalkOuterX;
            const float x0 = isLeft ? outerX : innerX;
            const float x1 = isLeft ? innerX : outerX;

            if (sidewalkTex != 0u) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, sidewalkTex);
                glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
                glColor3f(0.99f, 0.98f, 0.97f);
                drawTexturedGroundQuad(x0, x1, swY, zFront, zBack, 0.0f, 1.0f, -zFront / 5.2f, -zBack / 5.2f);
                glBindTexture(GL_TEXTURE_2D, 0u);
                glDisable(GL_TEXTURE_2D);
            } else {
                glColor3f(palette_.sidewalk.x, palette_.sidewalk.y, palette_.sidewalk.z);
                drawGroundQuad(x0, x1, swY, zFront, zBack);
            }

            const float curbX0 = isLeft ? -(roadHalfW + curbW) : roadHalfW;
            const float curbX1 = isLeft ? -roadHalfW : (roadHalfW + curbW);
            glColor3f(palette_.curb.x, palette_.curb.y, palette_.curb.z);
            drawGroundQuad(curbX0, curbX1, swY + 0.002f, zFront, zBack);

            const float gx0 = isLeft ? -grassOuterX : sidewalkOuterX;
            const float gx1 = isLeft ? -sidewalkOuterX : grassOuterX;
            if (grassTex != 0u) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, grassTex);
                glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
                glColor3f(0.98f, 0.99f, 0.96f);
                drawTexturedGroundQuad(gx0, gx1, 0.02f, zFront, zBack, gx0 / 7.5f, gx1 / 7.5f, -zFront / 7.5f, -zBack / 7.5f);
                glBindTexture(GL_TEXTURE_2D, 0u);
                glDisable(GL_TEXTURE_2D);
            } else {
                glColor3f(palette_.grassPrimary.x, palette_.grassPrimary.y, palette_.grassPrimary.z);
                drawGroundQuad(gx0, gx1, 0.02f, zFront, zBack);
            }
        }

        // Casas, cercas, arvores e postes continuos atras da cutscene (apenas visual, sem colisao)
        applyMaterialStyle(MaterialKind::Default);
        const float houseBaseX = sidewalkOuterX + 4.4f;
        const float leftHouseZ = zBack + tmpl.leftHouse.localZ;
        const float rightHouseZ = zBack + tmpl.rightHouse.localZ;
        drawHouse(tmpl.leftHouse, -houseBaseX, leftHouseZ, true);
        drawHouse(tmpl.rightHouse, houseBaseX, rightHouseZ, false);

        const float fenceX = sidewalkOuterX + 0.35f;
        if (tmpl.hasFenceLeft) {
            drawFence(-fenceX, zFront, zBack, tmpl.leftHouse.fenceStyle, leftHouseZ, 1.15f);
        }
        if (tmpl.hasFenceRight) {
            drawFence(fenceX, zFront, zBack, tmpl.rightHouse.fenceStyle, rightHouseZ, 1.15f);
        }

        for (std::size_t i = 0; i < tmpl.leftTrees.size(); ++i) {
            const TreeProp& t = tmpl.leftTrees[i];
            drawTree(t, -(roadHalfW + t.offsetFromRoadEdge), zBack + t.localZ, biscuitAnimTime);
        }
        for (std::size_t i = 0; i < tmpl.rightTrees.size(); ++i) {
            const TreeProp& t = tmpl.rightTrees[i];
            drawTree(t, roadHalfW + t.offsetFromRoadEdge, zBack + t.localZ, biscuitAnimTime);
        }

        const float lampX = roadHalfW + 0.55f;
        const float segMidZ = 0.5f * (zFront + zBack);
        if (tmpl.hasLampLeft) {
            drawStreetLamp(-lampX, segMidZ, true);
        }
        if (tmpl.hasLampRight) {
            drawStreetLamp(lampX, segMidZ, false);
        }
    }
}

void Renderer::drawSegment(
    const World& world,
    const Segment& segment,
    float biscuitAnimTime,
    const Vec3& cameraEye,
    bool cullBehindCamera,
    bool mischiefActive
) const {
    const float roadHalfW = config::kRoadWidth * 0.5f;
    const float sidewalkOuterX = roadHalfW + config::kSidewalkWidth;
    const float grassOuterX = sidewalkOuterX + config::kGrassWidth + 14.0f;
    const float zFront = segment.zFront;
    const float zBack = segment.zBack;
    const float segMidZ = 0.5f * (zFront + zBack);

    applyMaterialStyle(MaterialKind::MatteTerrain);

    // 1. Asfalto da pista de 3 faixas com textura continua em coordenadas globais (zero emenda entre segmentos)
    const GLuint asphaltTex = assets_.environmentTextureId(EnvironmentTexture::Asphalt);
    if (asphaltTex != 0u) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, asphaltTex);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor3f(0.98f, 0.98f, 0.99f);
        drawTexturedGroundQuad(
            -roadHalfW, roadHalfW, 0.0f, zFront, zBack,
            -roadHalfW / 4.8f, roadHalfW / 4.8f,
            -zFront / 4.8f, -zBack / 4.8f
        );
        glBindTexture(GL_TEXTURE_2D, 0u);
        glDisable(GL_TEXTURE_2D);
    } else {
        glColor3f(palette_.asphalt.x, palette_.asphalt.y, palette_.asphalt.z);
        drawGroundQuad(-roadHalfW, roadHalfW, 0.0f, zFront, zBack);
    }

    // 1b. Sarjetas discretas integrando o asfalto ao meio-fio
    const float gutterW = 0.24f;
    glColor3f(palette_.gutter.x, palette_.gutter.y, palette_.gutter.z);
    drawGroundQuad(-roadHalfW, -roadHalfW + gutterW, 0.004f, zFront, zBack);
    drawGroundQuad(roadHalfW - gutterW, roadHalfW, 0.004f, zFront, zBack);

    // 2. Linhas continuas de acostamento (amarelo quente suave)
    const float shoulderX = roadHalfW - 0.30f;
    const float lineHalfW = config::kLaneLineWidth * 0.5f;
    glColor3f(palette_.shoulderLine.x, palette_.shoulderLine.y, palette_.shoulderLine.z);
    drawGroundQuad(-shoulderX - lineHalfW, -shoulderX + lineHalfW, 0.012f, zFront, zBack);
    drawGroundQuad(shoulderX - lineHalfW, shoulderX + lineHalfW, 0.012f, zFront, zBack);

    // 3. Marcacoes tracejadas alinhadas globalmente em Z (#F3EBD9, sem saltos na reciclagem)
    const float dividerLeftX = -config::kLaneWidth * 0.5f;
    const float dividerRightX = config::kLaneWidth * 0.5f;
    const float dashStep = config::kLaneDashLength + config::kLaneDashGap;
    glColor3f(palette_.laneMarking.x, palette_.laneMarking.y, palette_.laneMarking.z);
    const int kFirst = static_cast<int>(std::floor(-zBack / dashStep)) - 1;
    const int kLast = static_cast<int>(std::ceil(-zFront / dashStep)) + 1;
    for (int k = kFirst; k <= kLast; ++k) {
        const float rawBack = -(static_cast<float>(k) * dashStep + 0.6f);
        const float rawFront = rawBack - config::kLaneDashLength;
        const float dashBack = (rawBack < zBack) ? rawBack : zBack;
        const float dashFront = (rawFront > zFront) ? rawFront : zFront;
        if (dashBack - dashFront > 0.04f) {
            drawGroundQuad(dividerLeftX - lineHalfW, dividerLeftX + lineHalfW, 0.014f, dashFront, dashBack);
            drawGroundQuad(dividerRightX - lineHalfW, dividerRightX + lineHalfW, 0.014f, dashFront, dashBack);
        }
    }

    // 4. Calcadas pavimentadas com placas de concreto (#D7CEC0) + meio-fio distinto (#B7AEA1)
    const float curbW = 0.22f;
    const float swY = config::kSidewalkHeight;
    const GLuint sidewalkTex = assets_.environmentTextureId(EnvironmentTexture::Sidewalk);
    for (int side = -1; side <= 1; side += 2) {
        const bool isLeft = (side < 0);
        const float innerX = isLeft ? -(roadHalfW + curbW) : (roadHalfW + curbW);
        const float outerX = isLeft ? -sidewalkOuterX : sidewalkOuterX;
        const float x0 = isLeft ? outerX : innerX;
        const float x1 = isLeft ? innerX : outerX;

        // Superficie superior texturizada com placas e juntas
        if (sidewalkTex != 0u) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, sidewalkTex);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glColor3f(0.99f, 0.98f, 0.97f);
            drawTexturedGroundQuad(
                x0, x1, swY, zFront, zBack,
                0.0f, 1.0f,
                -zFront / 5.2f, -zBack / 5.2f
            );
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        } else {
            glColor3f(palette_.sidewalk.x, palette_.sidewalk.y, palette_.sidewalk.z);
            drawGroundQuad(x0, x1, swY, zFront, zBack);
        }

        // Topo do meio-fio (#B7AEA1)
        const float curbX0 = isLeft ? -(roadHalfW + curbW) : roadHalfW;
        const float curbX1 = isLeft ? -roadHalfW : (roadHalfW + curbW);
        glColor3f(palette_.curb.x, palette_.curb.y, palette_.curb.z);
        drawGroundQuad(curbX0, curbX1, swY + 0.002f, zFront, zBack);

        // Face vertical do meio-fio voltada para a pista (sombreada pela direcao do sol)
        glColor3f(palette_.curb.x * 0.90f, palette_.curb.y * 0.90f, palette_.curb.z * 0.92f);
        glBegin(GL_QUADS);
            if (isLeft) {
                glNormal3f(1.0f, 0.0f, 0.0f);
                glVertex3f(-roadHalfW, 0.0f, zBack);
                glVertex3f(-roadHalfW, 0.0f, zFront);
                glVertex3f(-roadHalfW, swY, zFront);
                glVertex3f(-roadHalfW, swY, zBack);
            } else {
                glNormal3f(-1.0f, 0.0f, 0.0f);
                glVertex3f(roadHalfW, 0.0f, zFront);
                glVertex3f(roadHalfW, 0.0f, zBack);
                glVertex3f(roadHalfW, swY, zBack);
                glVertex3f(roadHalfW, swY, zFront);
            }
        glEnd();

        // Face vertical externa da calcada para o gramado (evita fresta sob a calcada)
        glColor3f(palette_.curb.x * 0.86f, palette_.curb.y * 0.86f, palette_.curb.z * 0.86f);
        glBegin(GL_QUADS);
            if (isLeft) {
                glNormal3f(-1.0f, 0.0f, 0.0f);
                glVertex3f(-sidewalkOuterX, 0.0f, zFront);
                glVertex3f(-sidewalkOuterX, 0.0f, zBack);
                glVertex3f(-sidewalkOuterX, swY, zBack);
                glVertex3f(-sidewalkOuterX, swY, zFront);
            } else {
                glNormal3f(1.0f, 0.0f, 0.0f);
                glVertex3f(sidewalkOuterX, 0.0f, zBack);
                glVertex3f(sidewalkOuterX, 0.0f, zFront);
                glVertex3f(sidewalkOuterX, swY, zFront);
                glVertex3f(sidewalkOuterX, swY, zBack);
            }
        glEnd();
    }

    // 5. Gramados residenciais estilizados com textura continua em coordenadas globais (#91B36B/#A1BC7C)
    const GLuint grassTex = assets_.environmentTextureId(EnvironmentTexture::Grass);
    if (grassTex != 0u) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, grassTex);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor3f(0.98f, 0.99f, 0.96f);
        drawTexturedGroundQuad(
            -grassOuterX, -sidewalkOuterX, 0.02f, zFront, zBack,
            -grassOuterX / 7.5f, -sidewalkOuterX / 7.5f,
            -zFront / 7.5f, -zBack / 7.5f
        );
        drawTexturedGroundQuad(
            sidewalkOuterX, grassOuterX, 0.02f, zFront, zBack,
            sidewalkOuterX / 7.5f, grassOuterX / 7.5f,
            -zFront / 7.5f, -zBack / 7.5f
        );
        glBindTexture(GL_TEXTURE_2D, 0u);
        glDisable(GL_TEXTURE_2D);
    } else {
        glColor3f(palette_.grassPrimary.x, palette_.grassPrimary.y, palette_.grassPrimary.z);
        drawGroundQuad(-grassOuterX, -sidewalkOuterX, 0.02f, zFront, zBack);
        drawGroundQuad(sidewalkOuterX, grassOuterX, 0.02f, zFront, zBack);
    }

    applyMaterialStyle(MaterialKind::Default);
    frameStats_.renderedObjects += 5;

    // 5b. Pequenos detalhes urbanos (distance culling para detalhes finos distantes na neblina)
    const float segDistAhead = cameraEye.z - segMidZ;
    if (segDistAhead < 86.0f) {
        drawStreetDetails(segment);
        drawResidentialLot(segment.leftHouse, zFront, zBack, true);
        drawResidentialLot(segment.rightHouse, zFront, zBack, false);
    } else {
        frameStats_.culledObjects += 3;
    }

    // 6. Cercas residenciais com abertura automatica nos portoes/entradas e 3 estilos variados
    const float fenceX = sidewalkOuterX + 0.35f;
    if (segDistAhead < 92.0f) {
        if (segment.hasFenceLeft) {
            const float gapZ = zBack + (segment.leftHouse.hasDriveway
                ? segment.leftHouse.drivewayLocalZ
                : segment.leftHouse.walkwayLocalZ);
            const float gapHalf = segment.leftHouse.hasDriveway ? 1.55f : 0.95f;
            drawFence(-fenceX, zFront, zBack, segment.leftHouse.fenceStyle, gapZ, gapHalf);
        }
        if (segment.hasFenceRight) {
            const float gapZ = zBack + (segment.rightHouse.hasDriveway
                ? segment.rightHouse.drivewayLocalZ
                : segment.rightHouse.walkwayLocalZ);
            const float gapHalf = segment.rightHouse.hasDriveway ? 1.55f : 0.95f;
            drawFence(fenceX, zFront, zBack, segment.rightHouse.fenceStyle, gapZ, gapHalf);
        }
    } else {
        frameStats_.culledObjects += 2;
    }

    // 7. Casas low-poly (com recuo variado por terreno e culling atras da camera)
    const float houseBaseX = sidewalkOuterX + 4.4f;
    const float leftHouseZ = zBack + segment.leftHouse.localZ;
    if (!cullBehindCamera || leftHouseZ < cameraEye.z + 8.0f) {
        drawHouse(segment.leftHouse, -houseBaseX, leftHouseZ, true);
    } else {
        ++frameStats_.culledObjects;
    }
    const float rightHouseZ = zBack + segment.rightHouse.localZ;
    if (!cullBehindCamera || rightHouseZ < cameraEye.z + 8.0f) {
        drawHouse(segment.rightHouse, houseBaseX, rightHouseZ, false);
    } else {
        ++frameStats_.culledObjects;
    }

    // 7b. Arbustos e canteiros floridos (distance culling > 66m para manter desempenho alto)
    for (std::size_t i = 0; i < segment.leftBushes.size(); ++i) {
        const BushProp& b = segment.leftBushes[i];
        const float bz = zBack + b.localZ;
        const float d = cameraEye.z - bz;
        if ((!cullBehindCamera || bz < cameraEye.z + 5.0f) && d < 66.0f) {
            drawBush(b, -(sidewalkOuterX + b.offsetFromSidewalk), bz, biscuitAnimTime);
        } else {
            ++frameStats_.culledObjects;
        }
    }
    for (std::size_t i = 0; i < segment.rightBushes.size(); ++i) {
        const BushProp& b = segment.rightBushes[i];
        const float bz = zBack + b.localZ;
        const float d = cameraEye.z - bz;
        if ((!cullBehindCamera || bz < cameraEye.z + 5.0f) && d < 66.0f) {
            drawBush(b, sidewalkOuterX + b.offsetFromSidewalk, bz, biscuitAnimTime);
        } else {
            ++frameStats_.culledObjects;
        }
    }

    // 8. Arvores estilizadas com leve balanco de brisa
    for (std::size_t i = 0; i < segment.leftTrees.size(); ++i) {
        const TreeProp& t = segment.leftTrees[i];
        const float tz = zBack + t.localZ;
        if (!cullBehindCamera || tz < cameraEye.z + 6.0f) {
            drawTree(t, -(roadHalfW + t.offsetFromRoadEdge), tz, biscuitAnimTime);
        } else {
            ++frameStats_.culledObjects;
        }
    }
    for (std::size_t i = 0; i < segment.rightTrees.size(); ++i) {
        const TreeProp& t = segment.rightTrees[i];
        const float tz = zBack + t.localZ;
        if (!cullBehindCamera || tz < cameraEye.z + 6.0f) {
            drawTree(t, roadHalfW + t.offsetFromRoadEdge, tz, biscuitAnimTime);
        } else {
            ++frameStats_.culledObjects;
        }
    }

    // 9. Postes de iluminacao
    const float lampX = roadHalfW + 0.55f;
    if (segment.hasLampLeft && (!cullBehindCamera || segMidZ < cameraEye.z + 6.0f)) {
        drawStreetLamp(-lampX, segMidZ, true);
    }
    if (segment.hasLampRight && (!cullBehindCamera || segMidZ < cameraEye.z + 6.0f)) {
        drawStreetLamp(lampX, segMidZ, false);
    }

    // 9b. Mobiliario urbano 3D na calcada e itens de jardim nos lotes (sem novas construcoes)
    if (segment.leftSidewalkProp.active) {
        const float pz = zBack + segment.leftSidewalkProp.localZ;
        const float d = cameraEye.z - pz;
        if ((!cullBehindCamera || pz < cameraEye.z + 5.0f) && d < 84.0f) {
            drawSceneryPropPlacement(
                segment.leftSidewalkProp,
                -(roadHalfW + segment.leftSidewalkProp.offsetFromRoadEdge),
                config::kSidewalkHeight,
                pz
            );
        } else {
            ++frameStats_.culledObjects;
        }
    }
    if (segment.rightSidewalkProp.active) {
        const float pz = zBack + segment.rightSidewalkProp.localZ;
        const float d = cameraEye.z - pz;
        if ((!cullBehindCamera || pz < cameraEye.z + 5.0f) && d < 84.0f) {
            drawSceneryPropPlacement(
                segment.rightSidewalkProp,
                roadHalfW + segment.rightSidewalkProp.offsetFromRoadEdge,
                config::kSidewalkHeight,
                pz
            );
        } else {
            ++frameStats_.culledObjects;
        }
    }
    if (segment.leftYardProp.active) {
        const float pz = zBack + segment.leftYardProp.localZ;
        const float d = cameraEye.z - pz;
        if ((!cullBehindCamera || pz < cameraEye.z + 5.0f) && d < 78.0f) {
            drawSceneryPropPlacement(
                segment.leftYardProp,
                -(roadHalfW + segment.leftYardProp.offsetFromRoadEdge),
                0.02f,
                pz
            );
        } else {
            ++frameStats_.culledObjects;
        }
    }
    if (segment.rightYardProp.active) {
        const float pz = zBack + segment.rightYardProp.localZ;
        const float d = cameraEye.z - pz;
        if ((!cullBehindCamera || pz < cameraEye.z + 5.0f) && d < 78.0f) {
            drawSceneryPropPlacement(
                segment.rightYardProp,
                roadHalfW + segment.rightYardProp.offsetFromRoadEdge,
                0.02f,
                pz
            );
        } else {
            ++frameStats_.culledObjects;
        }
    }

    // 10. Obstaculos da pista (incluindo veiculos/plataformas transitaveis)
    for (std::size_t i = 0; !world.isSuppressingObstacles() &&
                            i < segment.obstacles.size(); ++i) {
        glPushAttrib(GL_LIGHTING_BIT);
        if (mischiefActive && !segment.obstacles[i].destroyed) {
            const GLfloat glow[] = {0.75f + 0.20f * std::sin(biscuitAnimTime * 7.0f), 0.58f, 0.02f, 1.0f};
            glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, glow);
        }
        drawObstacle(segment.obstacles[i]);
        glPopAttrib();
    }

    // 10b. Rampas de acesso inclinadas (superficies transitaveis inclinadas)
    for (std::size_t i = 0; !world.isSuppressingObstacles() &&
                            i < segment.surfaces.size(); ++i) {
        const WalkableSurface& surface = segment.surfaces[i];
        if (surface.active && surface.type == SurfaceType::Ramp) {
            drawRampSurface(surface);
        }
    }

    // 10c. Trampolins interativos (chao ou plataformas elevadas)
    for (std::size_t i = 0; !world.isSuppressingObstacles() &&
                            i < segment.trampolines.size(); ++i) {
        if (segment.trampolines[i].active) {
            drawTrampoline(segment.trampolines[i]);
        }
    }

    // 10d. Obstaculos dinamicos essenciais e pilhas de folhas
    for (std::size_t i = 0; !world.isSuppressingObstacles() &&
                            i < segment.dynamicProps.size(); ++i) {
        glPushAttrib(GL_LIGHTING_BIT);
        if (mischiefActive && !segment.dynamicProps[i].destroyed &&
            (segment.dynamicProps[i].type == DynamicPropType::LeafPile ||
             segment.dynamicProps[i].type == DynamicPropType::TimedGate)) {
            const GLfloat glow[] = {0.75f + 0.20f * std::sin(biscuitAnimTime * 7.0f), 0.58f, 0.02f, 1.0f};
            glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, glow);
        }
        drawDynamicProp(segment.dynamicProps[i], biscuitAnimTime);
        glPopAttrib();
    }

    // 10e. Power-ups e Brinquedo Favorito
    for (std::size_t i = 0; i < segment.powerUps.size(); ++i) {
        if (!segment.powerUps[i].collected) {
            const PowerUpItem& p = segment.powerUps[i];
            const float shadowY = SurfaceSystem::queryShadowHeightUnder(
                world, p.position.x, p.position.z, 0.35f, 0.35f, p.position.y
            );
            drawPowerUpItem(p, biscuitAnimTime, shadowY);
        }
    }

    // 11. Biscoitos colecionaveis nao coletados (com sombra projetada na superficie abaixo)
    for (std::size_t i = 0; i < segment.biscuits.size(); ++i) {
        if (!segment.biscuits[i].collected) {
            const Biscuit& b = segment.biscuits[i];
            const float shadowY = SurfaceSystem::queryShadowHeightUnder(
                world,
                b.position.x,
                b.position.z,
                config::kBiscuitHalfSize,
                config::kBiscuitHalfSize,
                b.position.y
            );
            drawBiscuit(b, biscuitAnimTime, shadowY);
        }
    }
}

void Renderer::drawObstacle(const Obstacle& obstacle) const {
    if (obstacle.destroyed && obstacle.visualStyle != ObstacleVisualStyle::InteractiveTrashBin) {
        return;
    }
    switch (obstacle.visualStyle) {
        case ObstacleVisualStyle::Cone:                 drawConeObstacle(obstacle); break;
        case ObstacleVisualStyle::SmallCrate:           drawSmallCrateObstacle(obstacle); break;
        case ObstacleVisualStyle::LowFence:             drawLowFenceObstacle(obstacle); break;
        case ObstacleVisualStyle::CardboardBox:         drawCardboardBoxObstacle(obstacle); break;
        case ObstacleVisualStyle::InteractiveTrashBin:  drawInteractiveTrashBinObstacle(obstacle); break;
        case ObstacleVisualStyle::ParkedCar:            drawParkedCarObstacle(obstacle); break;
        case ObstacleVisualStyle::LargeTrashBin:        drawLargeTrashBinObstacle(obstacle); break;
        case ObstacleVisualStyle::HighBarrier:          drawHighBarrierObstacle(obstacle); break;
        case ObstacleVisualStyle::OverheadBarrier:      drawOverheadBarrierObstacle(obstacle); break;
        case ObstacleVisualStyle::GardenBench:          drawGardenBenchObstacle(obstacle); break;
        case ObstacleVisualStyle::DogGatePassage:       drawDogGatePassageObstacle(obstacle); break;
        case ObstacleVisualStyle::ParkedTruck:          drawParkedTruckObstacle(obstacle); break;
        case ObstacleVisualStyle::ParkedVan:            drawParkedVanObstacle(obstacle); break;
        case ObstacleVisualStyle::LoadingTrailer:       drawLoadingTrailerObstacle(obstacle); break;
        case ObstacleVisualStyle::ConstructionPlatform: drawConstructionPlatformObstacle(obstacle); break;
        case ObstacleVisualStyle::BrickWall:
        case ObstacleVisualStyle::HighWoodFence:
        case ObstacleVisualStyle::ConstructionHoarding: drawHighWallObstacle(obstacle); break;
        default:                                        drawConeObstacle(obstacle); break;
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

    if (assets_.hasCarModels()) {
        const int variant = static_cast<int>(obs.id % static_cast<std::uint64_t>(assets_.carModelCount()));
        const VehicleModelAsset* asset = assets_.carModel(variant);
        if (asset != nullptr && asset->localWidth > 0.01f && asset->localHeight > 0.01f && asset->localLength > 0.01f) {
            const float targetW = 1.74f;
            const float targetH = 1.56f;
            const float targetD = 3.35f;
            glPushMatrix();
                glTranslatef(obs.position.x, 0.0f, obs.position.z);
                glScalef(targetW / asset->localWidth, targetH / asset->localHeight, targetD / asset->localLength);
                if (asset->yawOffsetDeg != 0.0f) {
                    glRotatef(asset->yawOffsetDeg, 0.0f, 1.0f, 0.0f);
                }
                assets_.drawCarModel(variant);
            glPopMatrix();
            return;
        }
    }

    const ColorRGB& body = kCarPalette[obs.id % 4u];

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        glScalef(1.0f, 1.56f / 2.0f, 1.0f);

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

void Renderer::drawHighWallObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const float halfW = w * 0.5f;
    const float halfD = d * 0.5f;

    drawContactShadow(obs.position.x, obs.position.z, halfW + 0.14f, halfD + 0.18f);

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        if (obs.visualStyle == ObstacleVisualStyle::HighWoodFence) {
            // Variante futura preparada: cerca alta de madeira
            glColor3f(0.42f, 0.27f, 0.15f);
            glPushMatrix();
                glTranslatef(0.0f, 0.14f, 0.0f);
                drawBox(w, 0.28f, d);
            glPopMatrix();

            const int planks = 6;
            const float plankW = (w - 0.12f) / static_cast<float>(planks);
            for (int p = 0; p < planks; ++p) {
                const float px = -halfW + 0.06f + plankW * (static_cast<float>(p) + 0.5f);
                const float shade = ((p % 2) == 0) ? 1.0f : 0.90f;
                glColor3f(0.68f * shade, 0.44f * shade, 0.24f * shade);
                glPushMatrix();
                    glTranslatef(px, h * 0.5f, 0.0f);
                    drawBox(plankW * 0.88f, h, d * 0.72f);
                glPopMatrix();
            }
            glColor3f(0.46f, 0.30f, 0.16f);
            for (int b = 0; b < 3; ++b) {
                const float by = 0.55f + static_cast<float>(b) * 0.78f;
                glPushMatrix();
                    glTranslatef(0.0f, by, 0.0f);
                    drawBox(w + 0.02f, 0.14f, d * 0.96f);
                glPopMatrix();
            }
            glPopMatrix();
            return;
        }

        // Muro de tijolos (BrickWall) — altura visual 100% coerente com AABB (2.60m)
        const float baseH = 0.22f;
        const float capH = 0.18f;
        const float bodyH = (h > baseH + capH + 0.2f) ? (h - baseH - capH) : (h * 0.75f);

        // 1. Base de concreto clara
        glColor3f(0.64f, 0.65f, 0.68f);
        glPushMatrix();
            glTranslatef(0.0f, baseH * 0.5f, 0.0f);
            drawBox(w + 0.04f, baseH, d + 0.04f);
        glPopMatrix();

        // 2. Miolo de argamassa creme (revela rejuntes entre os tijolos)
        glColor3f(0.84f, 0.79f, 0.72f);
        glPushMatrix();
            glTranslatef(0.0f, baseH + bodyH * 0.5f, 0.0f);
            drawBox(w * 0.98f, bodyH, d * 0.92f);
        glPopMatrix();

        // 3. Fiadas alternadas de tijolos terracota (estetica cozy sem texturas externas)
        const int courses = 8;
        const float courseH = bodyH / static_cast<float>(courses);
        const float brickH = courseH * 0.82f;
        for (int row = 0; row < courses; ++row) {
            const float cy = baseH + courseH * (static_cast<float>(row) + 0.5f);
            const bool odd = ((row % 2) == 1);
            const int cols = odd ? 4 : 3;
            const float brickW = (w - 0.08f) / static_cast<float>(cols);
            for (int col = 0; col < cols; ++col) {
                const float bx = -halfW + 0.04f + brickW * (static_cast<float>(col) + 0.5f);
                const float tint = (((row + col) % 3) == 0) ? 1.02f : ((((row + col) % 3) == 1) ? 0.92f : 0.84f);
                glColor3f(0.78f * tint, 0.34f * tint, 0.24f * tint);
                glPushMatrix();
                    glTranslatef(bx, cy, 0.0f);
                    drawBox(brickW * 0.92f, brickH, d);
                glPopMatrix();
            }
        }

        // 4. Pilaretes laterais e pingadeira de pedra no topo (2.60m exatos)
        glColor3f(0.76f, 0.74f, 0.70f);
        glPushMatrix();
            glTranslatef(-halfW + 0.07f, baseH + bodyH * 0.5f, 0.0f);
            drawBox(0.14f, bodyH, d + 0.04f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(halfW - 0.07f, baseH + bodyH * 0.5f, 0.0f);
            drawBox(0.14f, bodyH, d + 0.04f);
        glPopMatrix();

        // Pingadeira superior com detalhe de contraste para leitura clara da altura maxima
        glColor3f(0.86f, 0.84f, 0.78f);
        glPushMatrix();
            glTranslatef(0.0f, h - capH * 0.5f, 0.0f);
            drawBox(w + 0.08f, capH, d + 0.08f);
        glPopMatrix();

        // Faixa amarela/coral discreta no topo frontal destacando altura intransponivel sem trampolim
        glColor3f(0.96f, 0.74f, 0.22f);
        glPushMatrix();
            glTranslatef(0.0f, h - capH - 0.05f, halfD + 0.02f);
            drawBox(w - 0.24f, 0.07f, 0.03f);
        glPopMatrix();
    glPopMatrix();
}

void Renderer::drawTrampoline(const Trampoline& trampoline) const {
    const float rx = trampoline.width * 0.5f;
    const float rz = trampoline.length * 0.5f;
    const float baseY = trampoline.baseY;
    const float padH = trampoline.padHeight;

    drawContactShadow(trampoline.position.x, trampoline.position.z, rx + 0.08f, rz + 0.08f, baseY);

    // Animacao de compressao e retorno elastico sincronizada com o passo fixo (pausa limpa)
    float matOffsetY = 0.0f;
    float rimScale = 1.0f;
    if (trampoline.bounceAnimTimer > 0.0f && trampoline.bounceAnimDuration > kEpsilon) {
        const float u = 1.0f - clamp(trampoline.bounceAnimTimer / trampoline.bounceAnimDuration, 0.0f, 1.0f);
        const float damp = std::exp(-3.4f * u);
        matOffsetY = -0.12f * std::sin(u * 2.5f * kPi) * damp;
        rimScale = 1.0f + 0.05f * std::sin(u * 2.5f * kPi) * damp;
    }

    glPushMatrix();
        glTranslatef(trampoline.position.x, baseY, trampoline.position.z);

        // 1. Quatro pes metalicos de sustentacao com sapatas cinza
        glColor3f(0.42f, 0.46f, 0.52f);
        const int legCount = 4;
        for (int i = 0; i < legCount; ++i) {
            const float a = (static_cast<float>(i) + 0.5f) * (2.0f * kPi / static_cast<float>(legCount));
            const float lx = std::cos(a) * rx * 0.88f;
            const float lz = std::sin(a) * rz * 0.88f;
            glPushMatrix();
                glTranslatef(lx, padH * 0.45f, lz);
                drawBox(0.11f, padH * 0.90f, 0.11f);
            glPopMatrix();

            glColor3f(0.24f, 0.27f, 0.32f);
            glPushMatrix();
                glTranslatef(lx, 0.03f, lz);
                drawBox(0.16f, 0.06f, 0.16f);
            glPopMatrix();
            glColor3f(0.42f, 0.46f, 0.52f);
        }

        // 2. Estrutura circular metalica e 12 molas estilizadas ao redor da borda
        const int slices = 16;
        glColor3f(0.62f, 0.66f, 0.72f);
        for (int i = 0; i < 12; ++i) {
            const float a = static_cast<float>(i) * (2.0f * kPi / 12.0f);
            const float mx = std::cos(a) * rx * 0.80f;
            const float mz = std::sin(a) * rz * 0.80f;
            glPushMatrix();
                glTranslatef(mx, padH - 0.03f + matOffsetY * 0.45f, mz);
                glRotatef(-a * kRadToDeg, 0.0f, 1.0f, 0.0f);
                drawBox(0.16f, 0.045f, 0.055f);
            glPopMatrix();
        }

        // 3. Borda acolchoada colorida (azul-turquesa vibrante) alinhada com activePadBounds
        const float rimTopY = padH + matOffsetY * 0.35f;
        const float rimBottomY = padH - 0.08f + matOffsetY * 0.35f;
        const float outerScale = rimScale;
        const float innerRatio = 0.76f;

        glColor3f(0.14f, 0.68f, 0.90f);
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= slices; ++i) {
            const float a = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
            const float ca = std::cos(a);
            const float sa = std::sin(a);
            glNormal3f(0.0f, 1.0f, 0.0f);
            glVertex3f(ca * rx * outerScale, rimTopY, sa * rz * outerScale);
            glVertex3f(ca * rx * innerRatio, rimTopY, sa * rz * innerRatio);
        }
        glEnd();

        // Lateral externa da borda acolchoada (para volume 3D solido)
        glColor3f(0.10f, 0.52f, 0.74f);
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= slices; ++i) {
            const float a = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
            const float ca = std::cos(a);
            const float sa = std::sin(a);
            glNormal3f(ca, 0.15f, sa);
            glVertex3f(ca * rx * outerScale, rimTopY, sa * rz * outerScale);
            glVertex3f(ca * rx * outerScale, rimBottomY, sa * rz * outerScale);
        }
        glEnd();

        // 4. Superficie elastica central escura (comprime no centro durante a animacao!)
        const float matY = padH - 0.008f + matOffsetY;
        const float centerDipY = matY + matOffsetY * 0.45f;
        glColor3f(0.16f, 0.19f, 0.24f);
        glBegin(GL_TRIANGLE_FAN);
            glNormal3f(0.0f, 1.0f, 0.0f);
            glVertex3f(0.0f, centerDipY, 0.0f);
            for (int i = 0; i <= slices; ++i) {
                const float a = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
                glVertex3f(std::cos(a) * rx * (innerRatio + 0.02f), matY, std::sin(a) * rz * (innerRatio + 0.02f));
            }
        glEnd();

        // 5. Marcacoes contrastantes amarelo-douradas (anel alvo + seta de lancamento apontando -Z)
        glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 0.86f, 0.22f);
        const float markY = centerDipY + 0.016f;
        glBegin(GL_TRIANGLES);
            glVertex3f(0.0f, markY, -rz * 0.48f);
            glVertex3f(-rx * 0.32f, markY, rz * 0.08f);
            glVertex3f(rx * 0.32f, markY, rz * 0.08f);
        glEnd();
        glBegin(GL_QUADS);
            glVertex3f(-rx * 0.13f, markY, rz * 0.05f);
            glVertex3f(rx * 0.13f, markY, rz * 0.05f);
            glVertex3f(rx * 0.13f, markY, rz * 0.42f);
            glVertex3f(-rx * 0.13f, markY, rz * 0.42f);
        glEnd();
        glPopAttrib();
    glPopMatrix();
}

void Renderer::drawParkedTruckObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const float halfW = w * 0.5f;
    const float halfD = d * 0.5f;

    drawContactShadow(obs.position.x, obs.position.z, halfW + 0.10f, halfD + 0.14f);

    if (assets_.hasTruckModels()) {
        const int variant = static_cast<int>(obs.id % static_cast<std::uint64_t>(assets_.truckModelCount()));
        const VehicleModelAsset* asset = assets_.truckModel(variant);
        if (asset != nullptr && asset->localWidth > 0.01f && asset->localHeight > 0.01f && asset->localLength > 0.01f) {
            glPushMatrix();
                glTranslatef(obs.position.x, 0.0f, obs.position.z);
                glPushMatrix();
                    glScalef(w / asset->localWidth, h / asset->localHeight, d / asset->localLength);
                    if (asset->yawOffsetDeg != 0.0f) {
                        glRotatef(asset->yawOffsetDeg, 0.0f, 1.0f, 0.0f);
                    }
                    assets_.drawTruckModel(variant);
                glPopMatrix();
            glPopMatrix();
            return;
        }
    }

    static const ColorRGB kTruckBodyPalette[3] = {
        {0.26f, 0.54f, 0.78f}, // Azul entregas cozy
        {0.88f, 0.52f, 0.26f}, // Laranja padaria/mudanca
        {0.34f, 0.66f, 0.54f}  // Verde menta bairro
    };
    const ColorRGB& accent = kTruckBodyPalette[obs.id % 3u];

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // 6 rodas (eixo dianteiro + duplo traseiro)
        glColor3f(0.14f, 0.15f, 0.18f);
        const float wheelZ[3] = {-halfD + 1.15f, halfD - 2.35f, halfD - 1.15f};
        for (int i = 0; i < 3; ++i) {
            for (int side = -1; side <= 1; side += 2) {
                glPushMatrix();
                    glTranslatef(static_cast<float>(side) * (halfW - 0.14f), 0.34f, wheelZ[i]);
                    drawBox(0.28f, 0.68f, 0.68f);
                glPopMatrix();
            }
        }

        // Chassi escuro inferior
        glColor3f(0.22f, 0.24f, 0.28f);
        glPushMatrix();
            glTranslatef(0.0f, 0.44f, 0.0f);
            drawBox(w - 0.20f, 0.26f, d - 0.18f);
        glPopMatrix();

        // Bau principal de carga (ocupa traseira e se estende ate a cabine com teto nivelado em h)
        const float cabLen = 1.65f;
        const float boxLen = d - cabLen;
        const float boxCenterZ = cabLen * 0.5f;
        const float bodyBottomY = 0.56f;
        const float roofPlateH = 0.08f;
        const float bodyH = (h - roofPlateH) - bodyBottomY;

        glColor3f(0.95f, 0.93f, 0.88f);
        glPushMatrix();
            glTranslatef(0.0f, bodyBottomY + bodyH * 0.5f, boxCenterZ);
            drawBox(w - 0.04f, bodyH, boxLen - 0.04f);
        glPopMatrix();

        // Faixa lateral colorida do bau
        glColor3f(accent.r, accent.g, accent.b);
        glPushMatrix();
            glTranslatef(0.0f, bodyBottomY + bodyH * 0.45f, boxCenterZ);
            drawBox(w, 0.42f, boxLen - 0.02f);
        glPopMatrix();

        // Cabine dianteira (-Z) com teto alinhado exatamente a altura transitavel h
        const float cabCenterZ = -halfD + cabLen * 0.5f;
        glColor3f(accent.r, accent.g, accent.b);
        glPushMatrix();
            glTranslatef(0.0f, bodyBottomY + bodyH * 0.5f, cabCenterZ);
            drawBox(w - 0.08f, bodyH, cabLen - 0.06f);
        glPopMatrix();

        // Para-brisa dianteiro (-Z) e farois
        glColor3f(0.68f, 0.86f, 0.96f);
        glPushMatrix();
            glTranslatef(0.0f, h - 0.56f, -halfD + 0.02f);
            drawBox(w - 0.34f, 0.62f, 0.06f);
        glPopMatrix();

        glColor3f(1.0f, 0.95f, 0.65f);
        for (int side = -1; side <= 1; side += 2) {
            glPushMatrix();
                glTranslatef(static_cast<float>(side) * (halfW - 0.32f), 0.78f, -halfD + 0.02f);
                drawBox(0.30f, 0.18f, 0.06f);
            glPopMatrix();
        }

        // Porta traseira (+Z), para-choque e lanternas (face visivel ao aproximar sem rampa)
        glColor3f(0.84f, 0.82f, 0.78f);
        glPushMatrix();
            glTranslatef(0.0f, bodyBottomY + bodyH * 0.52f, halfD - 0.01f);
            drawBox(w - 0.24f, bodyH - 0.18f, 0.04f);
        glPopMatrix();

        glColor3f(0.95f, 0.22f, 0.18f);
        for (int side = -1; side <= 1; side += 2) {
            glPushMatrix();
                glTranslatef(static_cast<float>(side) * (halfW - 0.28f), 0.72f, halfD + 0.01f);
                drawBox(0.32f, 0.18f, 0.05f);
            glPopMatrix();
        }

        // Faixa refletiva traseira de alerta (sinaliza parede frontal fatal)
        glColor3f(0.96f, 0.76f, 0.18f);
        glPushMatrix();
            glTranslatef(0.0f, 0.52f, halfD + 0.01f);
            drawBox(w - 0.18f, 0.12f, 0.06f);
        glPopMatrix();

        // Teto transitavel em alto contraste alinhado exatamente a y = h (FlatPlatform)
        glColor3f(0.76f, 0.84f, 0.90f);
        glPushMatrix();
            glTranslatef(0.0f, h - roofPlateH * 0.5f, 0.0f);
            drawBox(w, roofPlateH, d);
        glPopMatrix();

        // Faixas laterais amarelas e pista central clara no topo (leitura clara de teto transitavel)
        glColor3f(0.98f, 0.82f, 0.24f);
        for (int side = -1; side <= 1; side += 2) {
            drawGroundQuad(
                static_cast<float>(side) * (halfW - 0.14f) - 0.06f,
                static_cast<float>(side) * (halfW - 0.14f) + 0.06f,
                h + 0.010f,
                -halfD + 0.10f,
                halfD - 0.10f
            );
        }
        glColor3f(0.94f, 0.96f, 0.98f);
        drawGroundQuad(-0.12f, 0.12f, h + 0.010f, -halfD + 0.30f, halfD - 0.30f);
    glPopMatrix();
}

void Renderer::drawParkedVanObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const float halfW = w * 0.5f;
    const float halfD = d * 0.5f;

    drawContactShadow(obs.position.x, obs.position.z, halfW + 0.08f, halfD + 0.12f);

    if (assets_.hasVanModels()) {
        const int variant = static_cast<int>(obs.id % static_cast<std::uint64_t>(assets_.vanModelCount()));
        const VehicleModelAsset* asset = assets_.vanModel(variant);
        if (asset != nullptr && asset->localWidth > 0.01f && asset->localHeight > 0.01f && asset->localLength > 0.01f) {
            glPushMatrix();
                glTranslatef(obs.position.x, 0.0f, obs.position.z);
                glPushMatrix();
                    glScalef(w / asset->localWidth, h / asset->localHeight, d / asset->localLength);
                    if (asset->yawOffsetDeg != 0.0f) {
                        glRotatef(asset->yawOffsetDeg, 0.0f, 1.0f, 0.0f);
                    }
                    assets_.drawVanModel(variant);
                glPopMatrix();
            glPopMatrix();
            return;
        }
    }

    static const ColorRGB kVanPalette[3] = {
        {0.24f, 0.68f, 0.72f}, // Turquesa retro
        {0.92f, 0.44f, 0.38f}, // Coral pastel
        {0.46f, 0.62f, 0.88f}  // Azul lavanda
    };
    const ColorRGB& body = kVanPalette[obs.id % 3u];

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // 4 rodas
        glColor3f(0.14f, 0.15f, 0.18f);
        const float wheelZ[2] = {-halfD + 0.98f, halfD - 0.98f};
        for (int i = 0; i < 2; ++i) {
            for (int side = -1; side <= 1; side += 2) {
                glPushMatrix();
                    glTranslatef(static_cast<float>(side) * (halfW - 0.12f), 0.28f, wheelZ[i]);
                    drawBox(0.24f, 0.56f, 0.56f);
                glPopMatrix();
            }
        }

        // Metade inferior colorida da van
        const float lowerBottomY = 0.28f;
        const float lowerH = 0.62f;
        glColor3f(body.r, body.g, body.b);
        glPushMatrix();
            glTranslatef(0.0f, lowerBottomY + lowerH * 0.5f, 0.0f);
            drawBox(w - 0.04f, lowerH, d - 0.06f);
        glPopMatrix();

        // Metade superior creme ate o deck do teto
        const float roofPlateH = 0.07f;
        const float upperBottomY = lowerBottomY + lowerH;
        const float upperH = (h - roofPlateH) - upperBottomY;
        glColor3f(0.96f, 0.94f, 0.88f);
        glPushMatrix();
            glTranslatef(0.0f, upperBottomY + upperH * 0.5f, 0.0f);
            drawBox(w - 0.10f, upperH, d - 0.12f);
        glPopMatrix();

        // Janelas laterais, dianteira e traseira
        glColor3f(0.64f, 0.84f, 0.95f);
        glPushMatrix();
            glTranslatef(0.0f, upperBottomY + upperH * 0.52f, 0.0f);
            drawBox(w - 0.06f, upperH * 0.62f, d - 0.64f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, upperBottomY + upperH * 0.52f, -halfD + 0.04f);
            drawBox(w - 0.36f, upperH * 0.62f, 0.06f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, upperBottomY + upperH * 0.52f, halfD - 0.04f);
            drawBox(w - 0.38f, upperH * 0.56f, 0.06f);
        glPopMatrix();

        // Lanternas traseiras (+Z) e farois (-Z)
        glColor3f(0.95f, 0.22f, 0.18f);
        for (int side = -1; side <= 1; side += 2) {
            glPushMatrix();
                glTranslatef(static_cast<float>(side) * (halfW - 0.26f), 0.58f, halfD - 0.01f);
                drawBox(0.28f, 0.16f, 0.05f);
            glPopMatrix();
        }
        glColor3f(1.0f, 0.95f, 0.65f);
        for (int side = -1; side <= 1; side += 2) {
            glPushMatrix();
                glTranslatef(static_cast<float>(side) * (halfW - 0.26f), 0.58f, -halfD + 0.01f);
                drawBox(0.28f, 0.16f, 0.05f);
            glPopMatrix();
        }

        // Teto plano transitavel exatamente em y = h
        glColor3f(0.84f, 0.90f, 0.92f);
        glPushMatrix();
            glTranslatef(0.0f, h - roofPlateH * 0.5f, 0.0f);
            drawBox(w, roofPlateH, d);
        glPopMatrix();

        // Detalhe de bagageiro plano (faixas laterais contrastantes)
        glColor3f(0.96f, 0.78f, 0.24f);
        for (int side = -1; side <= 1; side += 2) {
            drawGroundQuad(
                static_cast<float>(side) * (halfW - 0.13f) - 0.05f,
                static_cast<float>(side) * (halfW - 0.13f) + 0.05f,
                h + 0.010f,
                -halfD + 0.12f,
                halfD - 0.12f
            );
        }
    glPopMatrix();
}

void Renderer::drawLoadingTrailerObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const float halfW = w * 0.5f;
    const float halfD = d * 0.5f;

    drawContactShadow(obs.position.x, obs.position.z, halfW + 0.08f, halfD + 0.10f);

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // 4 rodas compactas de reboque utilitario
        glColor3f(0.14f, 0.15f, 0.18f);
        const float wheelZ[2] = {-0.75f, 0.75f};
        for (int i = 0; i < 2; ++i) {
            for (int side = -1; side <= 1; side += 2) {
                glPushMatrix();
                    glTranslatef(static_cast<float>(side) * (halfW - 0.14f), 0.26f, wheelZ[i]);
                    drawBox(0.24f, 0.52f, 0.52f);
                glPopMatrix();
            }
        }

        // Estrutura metalica azul-ardosia de sustentacao
        glColor3f(0.28f, 0.34f, 0.42f);
        glPushMatrix();
            glTranslatef(0.0f, 0.42f, 0.0f);
            drawBox(w - 0.18f, 0.36f, d - 0.16f);
        glPopMatrix();

        // Pe de apoio dianteiro (-Z) e traseiro (+Z)
        glColor3f(0.22f, 0.25f, 0.30f);
        glPushMatrix();
            glTranslatef(0.0f, 0.22f, -halfD + 0.30f);
            drawBox(0.24f, 0.44f, 0.24f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.22f, halfD - 0.30f);
            drawBox(0.24f, 0.44f, 0.24f);
        glPopMatrix();

        // Deck superior de madeira clara exatamente em y = h (plataforma baixa saltavel!)
        const float deckH = 0.16f;
        glColor3f(0.84f, 0.64f, 0.36f);
        glPushMatrix();
            glTranslatef(0.0f, h - deckH * 0.5f, 0.0f);
            drawBox(w, deckH, d);
        glPopMatrix();

        // Faixas de borda amarela/preta no reboque e marcacao superior
        glColor3f(0.98f, 0.80f, 0.20f);
        glPushMatrix();
            glTranslatef(0.0f, h - deckH * 0.5f, halfD + 0.01f);
            drawBox(w - 0.10f, 0.10f, 0.04f);
        glPopMatrix();
        for (int side = -1; side <= 1; side += 2) {
            drawGroundQuad(
                static_cast<float>(side) * (halfW - 0.11f) - 0.05f,
                static_cast<float>(side) * (halfW - 0.11f) + 0.05f,
                h + 0.010f,
                -halfD + 0.08f,
                halfD - 0.08f
            );
        }
    glPopMatrix();
}

void Renderer::drawConstructionPlatformObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const float halfW = w * 0.5f;
    const float halfD = d * 0.5f;
    const float deckH = 0.18f;
    const float legH = h - deckH;

    drawContactShadow(obs.position.x, obs.position.z, halfW + 0.08f, halfD + 0.10f);

    glPushMatrix();
        glTranslatef(obs.position.x, 0.0f, obs.position.z);

        // 6 pilares metalicos de andaime/obra
        glColor3f(0.32f, 0.36f, 0.42f);
        const float legZ[3] = {-halfD + 0.24f, 0.0f, halfD - 0.24f};
        for (int i = 0; i < 3; ++i) {
            for (int side = -1; side <= 1; side += 2) {
                glPushMatrix();
                    glTranslatef(static_cast<float>(side) * (halfW - 0.16f), legH * 0.5f, legZ[i]);
                    drawBox(0.16f, legH, 0.16f);
                glPopMatrix();
            }
        }

        // Painel interno estrutural (caixotes/escoras sinalizando volume solido abaixo do deck)
        glColor3f(0.62f, 0.44f, 0.24f);
        glPushMatrix();
            glTranslatef(0.0f, legH * 0.5f, 0.0f);
            drawBox(w - 0.36f, legH * 0.86f, d - 0.46f);
        glPopMatrix();

        // Vigas de alerta laranja-amarelo nas laterais e na frente (+Z)
        glColor3f(0.96f, 0.62f, 0.16f);
        glPushMatrix();
            glTranslatef(0.0f, legH * 0.52f, halfD - 0.06f);
            drawBox(w - 0.12f, 0.24f, 0.10f);
        glPopMatrix();

        // Deck superior de pranchas de madeira exatamente em y = h
        glColor3f(0.86f, 0.66f, 0.38f);
        glPushMatrix();
            glTranslatef(0.0f, h - deckH * 0.5f, 0.0f);
            drawBox(w, deckH, d);
        glPopMatrix();

        // Faixas contrastantes de guia sobre o deck
        glColor3f(0.98f, 0.84f, 0.24f);
        for (int side = -1; side <= 1; side += 2) {
            drawGroundQuad(
                static_cast<float>(side) * (halfW - 0.12f) - 0.06f,
                static_cast<float>(side) * (halfW - 0.12f) + 0.06f,
                h + 0.010f,
                -halfD + 0.10f,
                halfD - 0.10f
            );
        }
    glPopMatrix();
}

void Renderer::drawRampSurface(const WalkableSurface& ramp) const {
    const float x0 = ramp.minX;
    const float x1 = ramp.maxX;
    const float zF = ramp.zFront;
    const float zB = ramp.zBack;
    const float yB = ramp.startHeight;
    const float yF = ramp.endHeight;
    const float cx = 0.5f * (x0 + x1);
    const float cz = 0.5f * (zF + zB);
    const float w = x1 - x0;
    const float len = zB - zF;

    drawContactShadow(cx, cz, w * 0.52f, len * 0.52f, 0.0f);

    // 1. Piso superior inclinado da rampa (orientacao CCW coerente com GL_CULL_FACE)
    glColor3f(0.86f, 0.64f, 0.30f);
    glBegin(GL_QUADS);
        glNormal3f(ramp.normal.x, ramp.normal.y, ramp.normal.z);
        glVertex3f(x0, yB, zB);
        glVertex3f(x1, yB, zB);
        glVertex3f(x1, yF, zF);
        glVertex3f(x0, yF, zF);
    glEnd();

    // 2. Paredes laterais solidas (cunha) e fechamento frontal (-Z)
    glColor3f(0.42f, 0.46f, 0.52f);
    if (yB <= 0.005f) {
        glBegin(GL_TRIANGLES);
            // Lateral direita (+X)
            glNormal3f(1.0f, 0.0f, 0.0f);
            glVertex3f(x1, 0.0f, zB);
            glVertex3f(x1, 0.0f, zF);
            glVertex3f(x1, yF, zF);

            // Lateral esquerda (-X)
            glNormal3f(-1.0f, 0.0f, 0.0f);
            glVertex3f(x0, 0.0f, zF);
            glVertex3f(x0, 0.0f, zB);
            glVertex3f(x0, yF, zF);
        glEnd();
    } else {
        glBegin(GL_QUADS);
            // Lateral direita (+X)
            glNormal3f(1.0f, 0.0f, 0.0f);
            glVertex3f(x1, 0.0f, zB);
            glVertex3f(x1, 0.0f, zF);
            glVertex3f(x1, yF, zF);
            glVertex3f(x1, yB, zB);

            // Lateral esquerda (-X)
            glNormal3f(-1.0f, 0.0f, 0.0f);
            glVertex3f(x0, 0.0f, zF);
            glVertex3f(x0, 0.0f, zB);
            glVertex3f(x0, yB, zB);
            glVertex3f(x0, yF, zF);

            // Parede traseira (+Z)
            glNormal3f(0.0f, 0.0f, 1.0f);
            glVertex3f(x0, 0.0f, zB);
            glVertex3f(x1, 0.0f, zB);
            glVertex3f(x1, yB, zB);
            glVertex3f(x0, yB, zB);
        glEnd();
    }

    // Fechamento frontal vertical em zFront (-Z)
    if (yF > 0.005f) {
        glColor3f(0.32f, 0.36f, 0.42f);
        glBegin(GL_QUADS);
            glNormal3f(0.0f, 0.0f, -1.0f);
            glVertex3f(x1, 0.0f, zF);
            glVertex3f(x0, 0.0f, zF);
            glVertex3f(x0, yF, zF);
            glVertex3f(x1, yF, zF);
        glEnd();
    }

    // 3. Faixas laterais amarelas de seguranca e setas direcionais (^) sobre o deck da rampa
    const float nOffY = ramp.normal.y * 0.016f;
    const float nOffZ = ramp.normal.z * 0.016f;
    const float stripW = 0.14f;

    glColor3f(0.98f, 0.82f, 0.18f);
    glBegin(GL_QUADS);
        glNormal3f(ramp.normal.x, ramp.normal.y, ramp.normal.z);
        // Faixa esquerda
        glVertex3f(x0 + 0.02f, yB + nOffY, zB + nOffZ);
        glVertex3f(x0 + 0.02f + stripW, yB + nOffY, zB + nOffZ);
        glVertex3f(x0 + 0.02f + stripW, yF + nOffY, zF + nOffZ);
        glVertex3f(x0 + 0.02f, yF + nOffY, zF + nOffZ);

        // Faixa direita
        glVertex3f(x1 - 0.02f - stripW, yB + nOffY, zB + nOffZ);
        glVertex3f(x1 - 0.02f, yB + nOffY, zB + nOffZ);
        glVertex3f(x1 - 0.02f, yF + nOffY, zF + nOffZ);
        glVertex3f(x1 - 0.02f - stripW, yF + nOffY, zF + nOffZ);
    glEnd();

    // 3 setas direcionais claras apontando no sentido de subida (-Z)
    glColor3f(0.98f, 0.96f, 0.84f);
    for (int i = 0; i < 3; ++i) {
        const float tBase = 0.16f + static_cast<float>(i) * 0.28f;
        const float tTip = tBase + 0.16f;
        const float zBase = zB - len * tBase;
        const float zTip = zB - len * tTip;
        const float yBase = yB + (yF - yB) * tBase + nOffY * 1.25f;
        const float yTip = yB + (yF - yB) * tTip + nOffY * 1.25f;

        glBegin(GL_TRIANGLES);
            glNormal3f(ramp.normal.x, ramp.normal.y, ramp.normal.z);
            glVertex3f(cx - 0.34f, yBase, zBase + nOffZ * 1.25f);
            glVertex3f(cx + 0.34f, yBase, zBase + nOffZ * 1.25f);
            glVertex3f(cx, yTip, zTip + nOffZ * 1.25f);
        glEnd();
    }
}

// APRESENTACAO - A oscilacao e o giro destacam o item coletavel visualmente.
// Esses deslocamentos de desenho nao mudam a AABB usada pela simulacao.
// No Superfaro, a posicao fisica se aproxima do cachorro; o item continua
// visivel ate CollisionSystem marcar a coleta.
void Renderer::drawBiscuit(const Biscuit& biscuit, float animTime, float shadowY) const {
    const float phase = static_cast<float>(biscuit.id % 17u) * 0.6f;
    const float bobY = 0.06f * std::sin(animTime * 3.8f + phase);
    const float rotY = std::fmod(animTime * 110.0f + phase * 45.0f, 360.0f);

    const float heightAboveShadow = (biscuit.position.y > shadowY) ? (biscuit.position.y - shadowY) : 0.0f;
    const float shadowScale = clamp(1.0f - heightAboveShadow * 0.18f, 0.45f, 1.0f);
    drawContactShadow(biscuit.position.x, biscuit.position.z, 0.22f * shadowScale, 0.22f * shadowScale, shadowY);

    applyMaterialStyle(MaterialKind::Glossy);
    glPushMatrix();
        glTranslatef(biscuit.position.x, biscuit.position.y + bobY, biscuit.position.z);
        glRotatef(rotY, 0.0f, 1.0f, 0.0f);
        glRotatef(10.0f * std::sin(animTime * 2.6f + phase), 0.0f, 0.0f, 1.0f);

        if (assets_.hasBiscuitModel()) {
            // O OBJ esta deitado no plano XZ (eixo maior em X); +90 em X coloca Z na vertical
            // mantendo o comprimento maior na horizontal e preservando o giro no eixo Y.
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            assets_.drawBiscuitModel();
        } else if (biscuitList_ != 0u) {
            glCallList(biscuitList_);
        } else {
            glColor3f(0.98f, 0.79f, 0.28f);
            drawBox(0.38f, 0.11f, 0.12f);
        }
    glPopMatrix();

    applyMaterialStyle(MaterialKind::Default);
    ++frameStats_.renderedObjects;
}

void Renderer::drawStreetDetails(const Segment& segment) const {
    const float roadHalfW = config::kRoadWidth * 0.5f;

    applyMaterialStyle(MaterialKind::MatteTerrain);

    // 1. Faixa de pedestres discreta (baixa saturacao para nunca competir com obstaculos/trampolins)
    if (segment.hasCrosswalk) {
        const float cwZBack = segment.zBack - 1.6f;
        const float cwZFront = cwZBack - 2.2f;
        glColor3f(
            palette_.laneMarking.x * 0.86f,
            palette_.laneMarking.y * 0.85f,
            palette_.laneMarking.z * 0.84f
        );
        const int stripeCount = 6;
        const float span = config::kRoadWidth - 1.2f;
        const float step = span / static_cast<float>(stripeCount);
        const float stripeW = step * 0.48f;
        for (int i = 0; i < stripeCount; ++i) {
            const float cx = -span * 0.5f + step * (static_cast<float>(i) + 0.5f);
            drawGroundQuad(cx - stripeW * 0.5f, cx + stripeW * 0.5f, 0.011f, cwZFront, cwZBack);
        }
        ++frameStats_.renderedObjects;
    }

    // 2. Bueiros metalicos discretos encaixados na sarjeta
    const float drainZ = 0.5f * (segment.zFront + segment.zBack) + 3.2f;
    if (segment.hasStormDrainLeft) {
        const float dx0 = -roadHalfW + 0.04f;
        const float dx1 = -roadHalfW + 0.24f;
        glColor3f(0.24f, 0.26f, 0.30f);
        drawGroundQuad(dx0, dx1, 0.008f, drainZ - 0.36f, drainZ + 0.36f);
        glColor3f(0.14f, 0.16f, 0.19f);
        for (int s = -2; s <= 2; ++s) {
            const float sz = drainZ + static_cast<float>(s) * 0.12f;
            drawGroundQuad(dx0 + 0.03f, dx1 - 0.03f, 0.010f, sz - 0.025f, sz + 0.025f);
        }
        ++frameStats_.renderedObjects;
    }
    if (segment.hasStormDrainRight) {
        const float dx0 = roadHalfW - 0.24f;
        const float dx1 = roadHalfW - 0.04f;
        glColor3f(0.24f, 0.26f, 0.30f);
        drawGroundQuad(dx0, dx1, 0.008f, drainZ - 0.36f, drainZ + 0.36f);
        glColor3f(0.14f, 0.16f, 0.19f);
        for (int s = -2; s <= 2; ++s) {
            const float sz = drainZ + static_cast<float>(s) * 0.12f;
            drawGroundQuad(dx0 + 0.03f, dx1 - 0.03f, 0.010f, sz - 0.025f, sz + 0.025f);
        }
        ++frameStats_.renderedObjects;
    }

    applyMaterialStyle(MaterialKind::Default);
}

void Renderer::drawResidentialLot(const HouseProp& house, float zFront, float zBack, bool isLeft) const {
    const float roadHalfW = config::kRoadWidth * 0.5f;
    const float sidewalkOuterX = roadHalfW + config::kSidewalkWidth;
    const float yardDepth = house.yardSetback + 1.25f;
    const float xNear = isLeft ? -(sidewalkOuterX + yardDepth) : sidewalkOuterX;
    const float xFar  = isLeft ? -sidewalkOuterX : (sidewalkOuterX + yardDepth);

    const GLuint paverTex = assets_.environmentTextureId(EnvironmentTexture::Driveway);
    applyMaterialStyle(MaterialKind::MatteTerrain);

    auto drawPavedStrip = [&](float x0, float x1, float z0, float z1, float y) {
        if (paverTex != 0u) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, paverTex);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glColor3f(0.97f, 0.96f, 0.94f);
            drawTexturedGroundQuad(x0, x1, y, z0, z1, x0 / 2.2f, x1 / 2.2f, -z0 / 2.2f, -z1 / 2.2f);
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        } else {
            glColor3f(palette_.drivewayStone.x, palette_.drivewayStone.y, palette_.drivewayStone.z);
            drawGroundQuad(x0, x1, y, z0, z1);
        }
    };

    // 1. Caminho de entrada pavimentado conectando o portao da calcada a porta da casa
    const float walkZ = clamp(zBack + house.walkwayLocalZ, zFront + 1.2f, zBack - 1.2f);
    drawPavedStrip(xNear, xFar, walkZ - 0.65f, walkZ + 0.65f, 0.028f);

    // 2. Entrada de garagem conectada a calcada com pequeno patio de acesso
    if (house.hasDriveway) {
        const float drvZ = clamp(zBack + house.drivewayLocalZ, zFront + 1.8f, zBack - 1.8f);
        drawPavedStrip(xNear, xFar, drvZ - 1.32f, drvZ + 1.32f, 0.029f);
        // Rampa discreta na calcada sinalizando a entrada de garagem voltada para a rua
        const float apX0 = isLeft ? -sidewalkOuterX : (roadHalfW + 0.24f);
        const float apX1 = isLeft ? -(roadHalfW + 0.24f) : sidewalkOuterX;
        glColor3f(palette_.curb.x * 1.05f, palette_.curb.y * 1.04f, palette_.curb.z * 1.02f);
        drawGroundQuad(apX0, apX1, config::kSidewalkHeight + 0.005f, drvZ - 1.25f, drvZ + 1.25f);
        ++frameStats_.renderedObjects;
    }

    // 3. Canteiro de terra sutil junto a fachada da casa (integra a base da casa ao gramado)
    const float bedX0 = isLeft ? -(sidewalkOuterX + house.yardSetback + 0.45f) : (sidewalkOuterX + house.yardSetback - 0.55f);
    const float bedX1 = isLeft ? -(sidewalkOuterX + house.yardSetback - 0.55f) : (sidewalkOuterX + house.yardSetback + 0.45f);
    const float houseZ = clamp(zBack + house.localZ, zFront + 2.5f, zBack - 2.5f);
    glColor3f(palette_.earth.x, palette_.earth.y, palette_.earth.z);
    drawGroundQuad(bedX0, bedX1, 0.025f, houseZ - 2.6f, houseZ + 2.6f);

    applyMaterialStyle(MaterialKind::Default);
    ++frameStats_.renderedObjects;
}

void Renderer::drawHouse(const HouseProp& house, float baseX, float baseZ, bool facingRight) const {
    // Usa os modelos 3D OBJ texturizados do pack residencial quando carregados com sucesso
    if (assets_.hasHouseModels()) {
        const HouseModelAsset* asset = assets_.houseModel(house.modelVariant);
        if (asset != nullptr) {
            const float sidewalkOuterX = config::kRoadWidth * 0.5f + config::kSidewalkWidth;
            const float frontYardSetback = house.yardSetback; // Recuo variado por terreno atras da cerca e jardim
            const float sideSign = facingRight ? -1.0f : 1.0f;
            const float centerX = sideSign * (sidewalkOuterX + frontYardSetback + asset->scaledDepth * 0.5f);
            // No pack OBJ, a fachada frontal aponta para +Z; rotacionamos para encarar a rua (+X ou -X)
            const float yawDeg = facingRight ? 90.0f : -90.0f;

            // Sombra ambiental suave sob a casa deslocada na direcao oposta ao sol
            drawContactShadow(
                centerX,
                baseZ,
                asset->scaledDepth * 0.62f,
                asset->scaledWidth * 0.58f,
                0.024f,
                0.42f,
                -0.85f,
                -0.42f
            );

            glPushMatrix();
                glTranslatef(centerX, 0.02f, baseZ);
                glRotatef(yawDeg, 0.0f, 1.0f, 0.0f);
                glScalef(asset->recommendedScale, asset->recommendedScale, asset->recommendedScale);
                assets_.drawHouseModel(house.modelVariant);
            glPopMatrix();
            ++frameStats_.renderedObjects;
            return;
        }
    }

    // Fallback geometrico provisorio caso o arquivo .obj nao esteja disponivel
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

void Renderer::drawTree(const TreeProp& tree, float baseX, float baseZ, float animTime) const {
    // Leve balanco periodico de brisa na copa (dependente do tempo acumulado, respeita pausa)
    const float phase = baseZ * 0.21f + baseX * 0.37f;
    const float swayDeg = 1.35f * std::sin(animTime * 1.45f + phase);

    if (assets_.hasTreeModels()) {
        const TreeModelAsset* asset = assets_.treeModel(tree.modelVariant);
        if (asset != nullptr) {
            // Variacao sutil de altura (~0.85x..1.12x) baseada no trunkHeight deterministico
            const float heightVar = clamp(0.65f + tree.trunkHeight * 0.22f, 0.85f, 1.12f);
            const float scale = asset->recommendedScale * heightVar;
            const float crownShadowR = clamp(asset->scaledRadius * heightVar * 1.05f, 0.95f, 2.25f);
            // Sombra suave da copa projetada na grama na direcao oposta ao sol
            drawContactShadow(
                baseX,
                baseZ,
                crownShadowR,
                crownShadowR * 0.92f,
                0.026f,
                0.38f,
                -0.52f,
                -0.28f
            );
            glPushMatrix();
                glTranslatef(baseX, 0.02f, baseZ);
                glRotatef(swayDeg, 0.0f, 0.0f, 1.0f);
                glRotatef(tree.yawDeg, 0.0f, 1.0f, 0.0f);
                glScalef(scale, scale, scale);
                assets_.drawTreeModel(tree.modelVariant);
            glPopMatrix();
            ++frameStats_.renderedObjects;
            return;
        }
    }

    const ColorRGB& foliage = kFoliagePalette[tree.foliageColorIndex % 3];

    glPushMatrix();
        glTranslatef(baseX, 0.02f, baseZ);
        glRotatef(swayDeg, 0.0f, 0.0f, 1.0f);

        glColor3f(palette_.wood.x, palette_.wood.y, palette_.wood.z);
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

void Renderer::drawBush(const BushProp& bush, float baseX, float baseZ, float animTime) const {
    const float r = bush.radius;
    const float sway = 0.025f * std::sin(animTime * 2.1f + baseZ * 0.45f + baseX);

    drawContactShadow(baseX, baseZ, r * 1.25f, r * 1.15f, 0.026f, 0.30f, -0.14f, -0.06f);

    applyMaterialStyle(MaterialKind::MatteTerrain);
    Vec3 col = palette_.foliageLight;
    if (bush.colorIndex == 0) {
        col = palette_.foliageDark;
    } else if (bush.colorIndex == 2) {
        col = lerp(palette_.foliageDark, palette_.foliageLight, 0.55f);
    }

    glPushMatrix();
        glTranslatef(baseX, 0.02f, baseZ);
        glColor3f(col.x, col.y, col.z);
        glPushMatrix();
            glTranslatef(sway, r * 0.62f, 0.0f);
            glScalef(r * 1.12f, r * 0.86f, r * 1.08f);
            if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 7, 5); }
        glPopMatrix();
        glPushMatrix();
            glTranslatef(r * 0.52f + sway * 0.7f, r * 0.46f, r * 0.32f);
            glScalef(r * 0.68f, r * 0.58f, r * 0.68f);
            if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 7, 5); }
        glPopMatrix();

        if (bush.hasFlowers) {
            glColor3f(0.96f, 0.76f, 0.42f);
            glPushMatrix();
                glTranslatef(-r * 0.25f + sway, r * 1.12f, r * 0.28f);
                glScalef(0.085f, 0.085f, 0.085f);
                if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 6, 4); }
            glPopMatrix();
            glColor3f(0.95f, 0.52f, 0.64f);
            glPushMatrix();
                glTranslatef(r * 0.30f + sway, r * 0.95f, -r * 0.20f);
                glScalef(0.075f, 0.075f, 0.075f);
                if (unitSphereLowList_ != 0u) { glCallList(unitSphereLowList_); } else { glutSolidSphere(1.0, 6, 4); }
            glPopMatrix();
        }
    glPopMatrix();
    applyMaterialStyle(MaterialKind::Default);
    ++frameStats_.renderedObjects;
}

void Renderer::drawSceneryPropPlacement(
    const SceneryPropPlacement& placement,
    float worldX,
    float baseY,
    float worldZ
) const {
    if (!placement.active || placement.kind < 0 || placement.kind >= static_cast<int>(SceneryPropKind::FenceWood)) {
        return;
    }
    const SceneryPropKind kind = static_cast<SceneryPropKind>(placement.kind);
    const SceneryPropAsset* asset = assets_.sceneryProp(kind);
    if (asset == nullptr) {
        return;
    }

    const float rx = clamp(asset->scaledWidth * 0.55f, 0.28f, 1.35f);
    const float rz = clamp(asset->scaledDepth * 0.55f, 0.28f, 1.35f);
    drawContactShadow(worldX, worldZ, rx, rz, baseY + 0.004f, 0.36f, -0.18f, -0.09f);

    applyMaterialStyle(MaterialKind::Default);
    glPushMatrix();
        glTranslatef(worldX, baseY, worldZ);
        glRotatef(placement.yawDeg, 0.0f, 1.0f, 0.0f);
        glScalef(asset->recommendedScale, asset->recommendedScale, asset->recommendedScale);
        assets_.drawSceneryProp(kind);
    glPopMatrix();
    ++frameStats_.renderedObjects;
}

void Renderer::drawFenceSegment(float x, float z0, float z1, int fenceStyle) const {
    const float len = z1 - z0;
    if (len <= 0.25f) {
        return;
    }
    const float midZ = 0.5f * (z0 + z1);

    drawContactShadow(x, midZ, 0.32f, len * 0.50f, 0.024f, 0.26f, -0.16f, 0.0f);

    if (fenceStyle == 2) {
        // Sebe viva aparada (variacao organica de jardim)
        applyMaterialStyle(MaterialKind::MatteTerrain);
        glColor3f(palette_.foliageDark.x * 1.08f, palette_.foliageDark.y * 1.08f, palette_.foliageDark.z * 1.05f);
        glPushMatrix();
            glTranslatef(x, 0.38f, midZ);
            drawBox(0.36f, 0.76f, len);
        glPopMatrix();
        glColor3f(palette_.foliageLight.x, palette_.foliageLight.y, palette_.foliageLight.z);
        glPushMatrix();
            glTranslatef(x, 0.78f, midZ);
            drawBox(0.30f, 0.08f, len);
        glPopMatrix();
        applyMaterialStyle(MaterialKind::Default);
        return;
    }

    // Usa cercas 3D low-poly do pack quando disponiveis (alinhadas ao longo de Z via rotacao 90 deg)
    const SceneryPropKind fenceKind = (fenceStyle == 1)
        ? SceneryPropKind::FenceWood
        : SceneryPropKind::FencePicket;
    const SceneryPropAsset* fenceAsset = assets_.sceneryProp(fenceKind);
    if (fenceAsset != nullptr && fenceAsset->scaledWidth > 0.35f) {
        const float tileSpan = fenceAsset->scaledWidth;
        const int count = static_cast<int>(std::floor(len / tileSpan + 0.5f));
        const int safeCount = (count < 1) ? 1 : count;
        const float actualSpan = len / static_cast<float>(safeCount);
        const float scaleAlongZ = (actualSpan / tileSpan) * fenceAsset->recommendedScale;
        const float scaleY = fenceAsset->recommendedScale;

        applyMaterialStyle(MaterialKind::Wood);
        for (int i = 0; i < safeCount; ++i) {
            const float cz = z0 + (static_cast<float>(i) + 0.5f) * actualSpan;
            glPushMatrix();
                glTranslatef(x, 0.02f, cz);
                glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
                glScalef(scaleAlongZ, scaleY, scaleY);
                assets_.drawSceneryProp(fenceKind);
            glPopMatrix();
        }
        applyMaterialStyle(MaterialKind::Default);
        return;
    }

    applyMaterialStyle(MaterialKind::Wood);
    if (fenceStyle == 1) {
        glColor3f(palette_.wood.x * 1.12f, palette_.wood.y * 1.10f, palette_.wood.z * 1.08f);
    } else {
        glColor3f(palette_.fenceWarmWhite.x, palette_.fenceWarmWhite.y, palette_.fenceWarmWhite.z);
    }

    glPushMatrix();
        glTranslatef(x, 0.34f, midZ);
        drawBox(0.08f, 0.08f, len);
    glPopMatrix();

    glPushMatrix();
        glTranslatef(x, 0.70f, midZ);
        drawBox(0.08f, 0.08f, len);
    glPopMatrix();

    for (float z = z0 + 0.55f; z < z1 - 0.15f; z += 1.45f) {
        glPushMatrix();
            glTranslatef(x, 0.47f, z);
            drawBox(0.10f, 0.94f, 0.13f);
        glPopMatrix();
    }

    // Pilares de portao nas extremidades do trecho
    glPushMatrix();
        glTranslatef(x, 0.52f, z0 + 0.08f);
        drawBox(0.16f, 1.04f, 0.16f);
    glPopMatrix();
    glPushMatrix();
        glTranslatef(x, 0.52f, z1 - 0.08f);
        drawBox(0.16f, 1.04f, 0.16f);
    glPopMatrix();
    applyMaterialStyle(MaterialKind::Default);
}

void Renderer::drawFence(
    float x,
    float zFront,
    float zBack,
    int fenceStyle,
    float gapCenterZ,
    float gapHalfW
) const {
    const float g0 = clamp(gapCenterZ - gapHalfW, zFront, zBack);
    const float g1 = clamp(gapCenterZ + gapHalfW, zFront, zBack);
    drawFenceSegment(x, zFront, g0, fenceStyle);
    drawFenceSegment(x, g1, zBack, fenceStyle);
    ++frameStats_.renderedObjects;
}

void Renderer::drawStreetLamp(float x, float z, bool armPointsRight) const {
    const float dir = armPointsRight ? 1.0f : -1.0f;

    // Sombra suave na base do poste sobre a calcada
    drawContactShadow(x, z, 0.34f, 0.34f, config::kSidewalkHeight + 0.002f, 0.36f, -0.22f, -0.10f);

    applyMaterialStyle(MaterialKind::Metal);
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

        applyMaterialStyle(MaterialKind::Glossy);
        glColor3f(1.0f, 0.92f, 0.68f);
        glPushMatrix();
            glTranslatef(dir * 0.85f, 3.98f, 0.0f);
            glutSolidSphere(0.20, 8, 6);
        glPopMatrix();
    glPopMatrix();
    applyMaterialStyle(MaterialKind::Default);
    ++frameStats_.renderedObjects;
}

void Renderer::drawDogProxy(const DogRenderState& dog) const {
    const Vec3& pos = dog.position;

    const float rawSlide = dog.heldByOwner ? 0.0f : clamp(dog.slideBlend, 0.0f, 1.0f);
    const float slideT = rawSlide * rawSlide * (3.0f - 2.0f * rawSlide);

    // Sombra de contato suave projetada na superficie imediatamente abaixo (chao, rampa ou caminhao):
    // quando o personagem salta, a sombra se expande discretamente e suaviza a opacidade
    const float heightAboveSupport = (pos.y > dog.supportShadowY) ? (pos.y - dog.supportShadowY) : 0.0f;
    const float shadowSpread = clamp(1.0f + heightAboveSupport * 0.11f, 1.0f, 1.42f);
    const float shadowOpacity = clamp(0.56f * std::exp(-heightAboveSupport * 0.30f), 0.14f, 0.56f);
    drawContactShadow(
        pos.x,
        pos.z,
        0.42f * shadowSpread * (1.0f + 0.14f * slideT),
        0.64f * shadowSpread * (1.0f + 0.32f * slideT),
        dog.supportShadowY,
        shadowOpacity,
        -0.08f - 0.04f * heightAboveSupport,
        -0.04f
    );

    if (dog.grounded && slideT > 0.15f) {
        drawSlideDustEffect(pos.x, dog.supportShadowY, pos.z, slideT, dog.slideElapsed, 0.72f);
    }
    if (dog.boostedJump && dog.timeSinceLaunch < 0.48f) {
        drawBoostLaunchEffect(pos.x, pos.y, pos.z, dog.timeSinceLaunch, 0.85f);
    }
    if (dog.grounded && dog.landingImpactTimer > 0.0f) {
        drawLandingDustRing(pos.x, dog.supportShadowY, pos.z, dog.landingImpactTimer, 0.65f);
    }

    // Indicadores visuais na superficie de apoio por estado (nao alteram AABB logica)
    if (dog.heldByOwner) {
        // Sem anel de alerta no chao enquanto aninhado no colo da tutora
    } else if (dog.caught) {
        drawGroundRing(pos.x, pos.z, 0.86f, 0.28f, 0.96f, 0.56f, 0.82f, dog.supportShadowY);
    } else if (dog.attracted) {
        const float pulse = 0.50f + 0.35f * std::sin(dog.attractedTimer * 12.0f);
        drawGroundRing(pos.x, pos.z, 0.82f, 1.0f, 0.84f, 0.22f, pulse, dog.supportShadowY);
    } else if (dog.escaping) {
        drawGroundRing(pos.x, pos.z, 0.80f, 0.22f, 0.90f, 0.96f, 0.62f, dog.supportShadowY);
    } else if (dog.vulnerable) {
        const float pulse = 0.45f + 0.35f * std::sin(dog.vulnerabilityTimer * 10.0f);
        drawGroundRing(pos.x, pos.z, 0.78f, 0.98f, 0.48f, 0.16f, pulse, dog.supportShadowY);
    } else if (dog.recoveryFeedbackTimer > 0.0f) {
        drawGroundRing(pos.x, pos.z, 0.78f, 0.25f, 0.92f, 0.55f, 0.55f, dog.supportShadowY);
    }
    if (dog.protectiveCollarActive && !dog.heldByOwner) {
        const float pulse = 0.50f + 0.28f * std::sin(dog.tailPhase * 0.7f);
        drawGroundRing(pos.x, pos.z, 0.88f, 0.24f, 0.92f, 0.98f, pulse, dog.supportShadowY);
    }
    if (dog.shieldBreakTimer > 0.0f) {
        const float u = 1.0f - clamp(dog.shieldBreakTimer / 0.55f, 0.0f, 1.0f);
        drawGroundRing(pos.x, pos.z, 0.75f + 1.25f * u, 0.36f, 0.96f, 1.0f, (1.0f - u) * 0.90f, dog.supportShadowY);
    }

    const float gallop = std::sin(dog.animPhase);
    const float bobY = (dog.grounded && !dog.caught && !dog.heldByOwner)
        ? (0.032f * std::fabs(gallop) * (1.0f - slideT) +
           0.007f * slideT * std::sin(dog.slideElapsed * 36.0f))
        : 0.0f;
    const float legSwing = dog.heldByOwner
        ? (18.0f * gallop)
        : (dog.caught ? 0.0f : (dog.grounded ? (28.0f * gallop) : 34.0f));
    const float earBounce = 11.0f * std::sin(dog.animPhase + 0.7f) * (1.0f - 0.65f * slideT);
    const float tailAmp = (dog.mischiefActive || dog.attracted || dog.caught || dog.heldByOwner || dog.boostedJump)
        ? 46.0f
        : (dog.escaping ? 34.0f : (dog.vulnerable ? 14.0f : 22.0f));
    const float tailWag = tailAmp * std::sin(dog.tailPhase);

    float pitchDegrees = 0.0f;
    if (dog.heldByOwner) {
        pitchDegrees = 4.0f; // postura aninhada no colo
    } else if (!dog.grounded) {
        pitchDegrees = dog.boostedJump
            ? clamp(dog.verticalVelocity * 2.0f, -24.0f, 30.0f)
            : clamp(dog.verticalVelocity * 2.2f, -18.0f, 22.0f);
    } else {
        pitchDegrees = clamp(dog.slopeDegrees, -26.0f, 26.0f);
        if (dog.recovering) {
            pitchDegrees += -10.0f * std::sin(dog.penaltyTimer * 16.0f);
        } else if (dog.escaping) {
            pitchDegrees += -5.0f;
        } else if (dog.caught) {
            pitchDegrees += 10.0f; // postura feliz sentado/capturado
        }
    }
    pitchDegrees += dog.introPitchDegrees;

    const float stumbleRoll = dog.recovering
        ? (11.0f * std::sin(dog.penaltyTimer * 24.0f))
        : 0.0f;

    // Alongamento natural no deslize de barriga ("sploot") sem achamento excessivo da silhueta fofa
    const float scaleX = lerp(1.0f, 1.07f, slideT);
    const float scaleY = lerp(1.0f, 0.84f, slideT);
    const float scaleZ = lerp(1.0f, 1.14f, slideT);
    const float bodyDropY = 0.14f * slideT;

    const bool hitFlash = dog.recovering && (std::sin(dog.penaltyTimer * 28.0f) > 0.0f);
    const bool boostTint = (dog.mischiefActive || dog.escaping);
    const bool isPoodle = (dog.breed == DogBreed::Poodle);
    const bool isCorgi = (dog.breed == DogBreed::Corgi);
    const bool isBeagle = (dog.breed == DogBreed::Beagle);
    const bool isPointyEarBreed = isCorgi || (dog.breed == DogBreed::Husky);
    const DogVisualTuning visualTuning = dogVisualTuning(dog.breed);
    const float breedScaleX = isCorgi ? 1.08f : (isBeagle ? 1.16f : 1.0f);
    const float breedScaleY = isCorgi ? 0.88f :
        ((dog.breed == DogBreed::Husky) ? 1.14f : (isBeagle ? 1.24f : 1.0f));
    const float breedScaleZ = isCorgi ? 1.12f : (isBeagle ? 1.16f : 1.0f);

    const float bodyR = hitFlash ? 0.96f : clamp(dog.primaryColor.x + (boostTint ? 0.05f : 0.0f), 0.0f, 1.0f);
    const float bodyG = hitFlash ? 0.36f : clamp(dog.primaryColor.y + (boostTint ? 0.04f : 0.0f), 0.0f, 1.0f);
    const float bodyB = hitFlash ? 0.28f : clamp(dog.primaryColor.z - (boostTint ? 0.06f : 0.0f), 0.0f, 1.0f);

    const float trimR = hitFlash ? 0.88f : dog.secondaryColor.x;
    const float trimG = hitFlash ? 0.30f : dog.secondaryColor.y;
    const float trimB = hitFlash ? 0.24f : dog.secondaryColor.z;

    const float puffR = hitFlash ? 0.98f : dog.accentColor.x;
    const float puffG = hitFlash ? 0.46f : dog.accentColor.y;
    const float puffB = hitFlash ? 0.36f : dog.accentColor.z;

    bool overrideCollarColor = false;
    Vec3 collarOverrideColor = dog.collarColor;
    if (dog.mischiefActive || dog.attracted) {
        overrideCollarColor = true;
        collarOverrideColor = Vec3(1.0f, 0.86f, 0.18f);
    } else if (dog.escaping) {
        overrideCollarColor = true;
        collarOverrideColor = Vec3(0.22f, 0.92f, 0.98f);
    } else if (dog.caught || dog.recoveryFeedbackTimer > 0.0f) {
        overrideCollarColor = true;
        collarOverrideColor = Vec3(0.26f, 0.94f, 0.52f);
    } else if (dog.vulnerable) {
        overrideCollarColor = true;
        collarOverrideColor = Vec3(0.98f, 0.52f, 0.16f);
    }

    const bool useArticulatedDog = assets_.hasDogModel(dog.breed);

    glPushMatrix();
        glTranslatef(pos.x, pos.y + bobY, pos.z);
        if (dog.heldByOwner) {
            glRotatef(dog.heldYawDegrees, 0.0f, 1.0f, 0.0f);
            glRotatef(dog.heldRollDegrees, 0.0f, 0.0f, 1.0f);
        }
        glRotatef(dog.yawDegrees, 0.0f, 1.0f, 0.0f);
        glRotatef(dog.leanDegrees + stumbleRoll + dog.stunnedRollDegrees, 0.0f, 0.0f, 1.0f);
        glRotatef(pitchDegrees, 1.0f, 0.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.y, 0.0f, 1.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.x, 1.0f, 0.0f, 0.0f);
        glRotatef(dog.modelRotationDeg.z, 0.0f, 0.0f, 1.0f);
        if (useArticulatedDog) {
            const float pScaleX = lerp(1.0f, 1.04f, slideT);
            const float pScaleY = lerp(1.0f, 0.86f, slideT);
            const float pScaleZ = lerp(1.0f, 1.08f, slideT);
            glScalef(dog.modelScale.x * breedScaleX * visualTuning.overallScale * pScaleX,
                     dog.modelScale.y * breedScaleY * visualTuning.overallScale * pScaleY,
                     dog.modelScale.z * breedScaleZ * visualTuning.overallScale * pScaleZ);
            drawArticulatedDog(
                dog,
                slideT,
                gallop,
                legSwing,
                earBounce,
                tailWag,
                hitFlash,
                boostTint,
                overrideCollarColor,
                collarOverrideColor
            );
        } else {
        glScalef(dog.modelScale.x * breedScaleX * visualTuning.overallScale * scaleX,
                 dog.modelScale.y * breedScaleY * visualTuning.overallScale * scaleY,
                 dog.modelScale.z * breedScaleZ * visualTuning.overallScale * scaleZ);

        // 1. Corpo com volumes arredondados (abaixa rente ao chao no deslize mantendo pelagem fofa)
        glColor3f(bodyR, bodyG, bodyB);
        // Peito fofo frontal
        glPushMatrix();
            glTranslatef(0.0f, 0.34f - bodyDropY, -0.18f - 0.03f * slideT);
            glScalef(1.06f, 0.98f, 1.10f);
            glutSolidSphere(0.195, 12, 10);
        glPopMatrix();

        // Tronco arredondado central
        glPushMatrix();
            glTranslatef(0.0f, 0.31f - bodyDropY, 0.07f);
            glScalef(0.92f, 0.88f, 1.42f);
            glutSolidSphere(0.175, 12, 10);
        glPopMatrix();

        // Quadril arredondado
        glPushMatrix();
            glTranslatef(0.0f, 0.32f - bodyDropY, 0.28f + 0.03f * slideT);
            glScalef(0.96f, 0.92f, 1.00f);
            glutSolidSphere(0.165, 10, 8);
        glPopMatrix();

        if (isPoodle) {
            // Tufo de pelagem no peito (silhueta caracteristica do Poodle)
            glColor3f(puffR, puffG, puffB);
            glPushMatrix();
                glTranslatef(0.0f, 0.31f - bodyDropY, -0.34f - 0.03f * slideT);
                glutSolidSphere(0.125, 10, 8);
            glPopMatrix();
        } else {
            // Peitoral claro caracteristico de Corgi, Husky e Beagle
            glColor3f(puffR, puffG, puffB);
            glPushMatrix();
                glTranslatef(0.0f, 0.30f - bodyDropY, -0.25f - 0.03f * slideT);
                glScalef(0.88f, 0.96f, 0.80f);
                glutSolidSphere(0.150, 10, 8);
            glPopMatrix();

            if (isBeagle) {
                // Sela dorsal escura do Beagle
                glColor3f(trimR, trimG, trimB);
                glPushMatrix();
                    glTranslatef(0.0f, 0.37f - bodyDropY, 0.11f);
                    glScalef(0.95f, 0.56f, 1.24f);
                    glutSolidSphere(0.155, 10, 8);
                glPopMatrix();
            }
        }

        // 2. Coleira (cor varia conforme estado ativo de gameplay)
        if (dog.protectiveCollarActive) {
            glColor3f(0.24f, 0.94f, 0.98f);
        } else if (dog.mischiefActive || dog.attracted) {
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
            glTranslatef(0.0f, 0.40f - bodyDropY * 1.15f, -0.34f - 0.05f * slideT);
            glRotatef(22.0f + 16.0f * slideT, 1.0f, 0.0f, 0.0f);
            glScalef(1.12f, 0.92f, 0.65f);
            glutSolidSphere(0.145, 10, 8);
        glPopMatrix();

        // Pingente dourado da coleira
        glColor3f(0.98f, 0.82f, 0.24f);
        glPushMatrix();
            glTranslatef(0.0f, 0.27f - bodyDropY * 1.10f, -0.43f - 0.05f * slideT);
            glutSolidSphere(0.040, 8, 6);
        glPopMatrix();

        // 3. Cabeca arredondada (abaixa e estica o pescoco para frente no deslize mantendo o olhar na pista)
        glPushMatrix();
            glTranslatef(0.0f, 0.48f - 0.24f * slideT, -0.43f - 0.08f * slideT);
            glRotatef(dog.headYawDegrees, 0.0f, 1.0f, 0.0f);
            glRotatef(11.0f * slideT, 1.0f, 0.0f, 0.0f);
            glScalef(visualTuning.headWidthScale, 1.0f, 1.0f);

            // Cranio
            glColor3f(bodyR, bodyG, bodyB);
            glutSolidSphere(0.148, 12, 10);

            if (isPoodle) {
                // Topete encaracolado caracteristico do Poodle (mantido dentro da AABB)
                glColor3f(puffR, puffG, puffB);
                glPushMatrix();
                    glTranslatef(0.0f, 0.105f, -0.005f);
                    glScalef(1.06f, 0.84f, 1.04f);
                    glutSolidSphere(0.098, 10, 8);
                glPopMatrix();
            }

            if (dog.breed == DogBreed::Husky) {
                glColor3f(puffR, puffG, puffB);
                glPushMatrix();
                    glTranslatef(0.0f, -0.015f, -0.103f);
                    glScalef(0.98f, 0.74f, 0.80f);
                    glutSolidSphere(0.090, 10, 8);
                glPopMatrix();
                glPushMatrix();
                    glTranslatef(0.0f, 0.073f, -0.122f);
                    glScalef(0.30f, 1.45f, 0.48f);
                    glutSolidSphere(0.055, 8, 6);
                glPopMatrix();
            }

            glColor3f(puffR * 0.96f, puffG * 0.95f, puffB * 0.94f);
            glPushMatrix();
                const float muzzleDepth = isBeagle ? 1.52f : (isCorgi ? 1.42f : 1.18f);
                const float muzzleWidth = isBeagle ? 1.08f : (isCorgi ? 1.18f : 0.88f);
                glTranslatef(0.0f, -0.028f, -0.140f - (isBeagle || isCorgi ? 0.018f : 0.0f));
                glScalef(muzzleWidth, isBeagle ? 0.90f : 0.76f,
                         muzzleDepth * visualTuning.muzzleDepthScale);
                glutSolidSphere(isBeagle ? 0.080 : 0.075, 10, 8);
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

            // Orelhas diferenciadas por raca: erguidas (Corgi/Husky) ou caidas (Poodle/Beagle)
            const float earExtra = (18.0f * slideT) + (dog.grounded ? 0.0f : 15.0f);
            const float earWindPitch = -42.0f * slideT + 5.5f * slideT * std::sin(dog.slideElapsed * 28.0f);
            if (isPointyEarBreed) {
                const float earHeight = isCorgi ? 0.145f : 0.125f;
                for (int side = -1; side <= 1; side += 2) {
                    const float s = static_cast<float>(side);
                    glPushMatrix();
                        glTranslatef(s * 0.088f, 0.105f, 0.015f);
                        glRotatef(-s * (14.0f + earBounce * 0.4f), 0.0f, 0.0f, 1.0f);
                        glRotatef(-90.0f + earWindPitch * 0.30f, 1.0f, 0.0f, 0.0f);
                        glColor3f(bodyR * 0.92f, bodyG * 0.92f, bodyB * 0.92f);
                        glutSolidCone(0.056, earHeight, 8, 2);
                        glColor3f(puffR, puffG, puffB);
                        glPushMatrix();
                            glTranslatef(0.0f, 0.018f, 0.012f);
                            glutSolidCone(0.032, earHeight * 0.72f, 6, 2);
                        glPopMatrix();
                    glPopMatrix();
                }
            } else {
                glColor3f(trimR, trimG, trimB);
                for (int side = -1; side <= 1; side += 2) {
                    const float s = static_cast<float>(side);
                    glPushMatrix();
                        glTranslatef(s * 0.140f, 0.015f, 0.015f);
                        glRotatef(earWindPitch, 1.0f, 0.0f, 0.0f);
                        glRotatef(-s * (14.0f + earExtra + earBounce), 0.0f, 0.0f, 1.0f);
                        glPushMatrix();
                            glTranslatef(0.0f, -0.055f, 0.0f);
                            glScalef(0.75f, isBeagle ? 1.30f : 1.15f, 0.92f);
                            glutSolidSphere(0.075, 10, 8);
                        glPopMatrix();
                        glPushMatrix();
                            glTranslatef(0.0f, isBeagle ? -0.165f : -0.145f, 0.01f);
                            glScalef(0.80f, 1.05f, 0.92f);
                            glutSolidSphere(isPoodle ? 0.072 : 0.062, 10, 8);
                        glPopMatrix();
                    glPopMatrix();
                }
            }
        glPopMatrix();

        // 4. Quatro patas ageis: no deslize esticam para frente e para tras rente ao chao ("sploot")!
        const float legPositions[4][3] = {
            {-0.115f, 0.21f, -0.24f},
            { 0.115f, 0.21f, -0.24f},
            {-0.115f, 0.21f,  0.25f},
            { 0.115f, 0.21f,  0.25f}
        };
        const float legSign[4] = {1.0f, -1.0f, -1.0f, 1.0f};
        for (int i = 0; i < 4; ++i) {
            const float runAngle = (dog.grounded || dog.heldByOwner)
                ? (legSwing * legSign[i])
                : ((i < 2) ? 35.0f : -35.0f);
            const float slideLegAngle = (i < 2) ? 78.0f : -78.0f;
            const float angle = lerp(runAngle, slideLegAngle, slideT);
            const float sideSign = (i == 0 || i == 2) ? -1.0f : 1.0f;
            const float splayRoll = sideSign * ((i < 2) ? 15.0f : 13.0f) * slideT;
            const float legZShift = ((i < 2) ? -0.05f : 0.06f) * slideT;

            glPushMatrix();
                glTranslatef(
                    legPositions[i][0],
                    legPositions[i][1] - 0.115f * slideT,
                    legPositions[i][2] + legZShift
                );
                glRotatef(splayRoll, 0.0f, 0.0f, 1.0f);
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

                // Botinhas estilizadas de cachorro quando Superpulo esta ativo
                if (dog.superJumpActive) {
                    const std::size_t sideIdx = (i == 1 || i == 3) ? 1u : 0u;
                    if (dogBootLists_[sideIdx] != 0u) {
                        applyMaterialStyle(MaterialKind::Glossy);
                        glPushMatrix();
                            glTranslatef(0.0f, -0.21f, -0.01f);
                            glCallList(dogBootLists_[sideIdx]);
                        glPopMatrix();
                        applyMaterialStyle(MaterialKind::Default);
                    } else {
                        glColor3f(0.16f, 0.86f, 0.48f);
                        glPushMatrix();
                            glTranslatef(0.0f, -0.195f, -0.015f);
                            drawBox(0.092f, 0.068f, 0.118f);
                        glPopMatrix();
                        glColor3f(1.00f, 0.84f, 0.18f);
                        glPushMatrix();
                            glTranslatef(0.0f, -0.150f, 0.0f);
                            drawBox(0.088f, 0.028f, 0.092f);
                        glPopMatrix();
                    }
                }
            glPopMatrix();
        }

        // 5. Cauda animada na traseira (+Z): abaixa e esvoaca para tras durante o deslize
        glPushMatrix();
            glTranslatef(0.0f, 0.36f - bodyDropY, 0.40f + 0.04f * slideT);
            glRotatef(tailWag, 0.0f, 1.0f, 0.0f);
            glRotatef(lerp(-40.0f, 64.0f, slideT), 1.0f, 0.0f, 0.0f);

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
        }
    glPopMatrix();

    // Estrelinhas douradas girando sobre a cabeca apos impacto no Game Over (antes do colo)
    if (dog.dizzyActive) {
        drawDizzyStars(pos.x, pos.y + 0.76f, pos.z - 0.34f, dog.dizzyPhase, 0.23f);
    }

    // Feedback visual flutuante acima do cachorro quando atraido por petisco ou brinquedo favorito
    if (dog.favoriteToyAttracted) {
        const float floatY = 1.12f + 0.09f * std::sin(dog.attractedTimer * 11.0f);
        glPushMatrix();
            glTranslatef(pos.x, pos.y + floatY, pos.z);
            glRotatef(dog.attractedTimer * 240.0f, 0.0f, 1.0f, 0.0f);
            glColor3f(1.00f, 0.38f, 0.56f);
            if (!assets_.drawExpansionProp(ExpansionPropMesh::FavoriteToy, 0.34f)) {
                glutSolidSphere(0.14, 10, 8);
                glColor3f(1.0f, 0.88f, 0.25f);
                drawBox(0.32f, 0.08f, 0.08f);
            }
        glPopMatrix();
    } else if (dog.attracted) {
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

    // Ponto de exclamacao dourado quando a tutora chama o cachorro pelo nome [Q]
    if (dog.calledHesitating) {
        const float pulse = 1.0f + 0.12f * std::sin(dog.animPhase * 2.5f);
        glPushMatrix();
            glTranslatef(pos.x, pos.y + 1.08f, pos.z - 0.12f);
            glScalef(pulse, pulse, pulse);
            glColor3f(1.0f, 0.90f, 0.22f);
            glPushMatrix();
                glTranslatef(0.0f, 0.12f, 0.0f);
                drawBox(0.07f, 0.20f, 0.07f);
            glPopMatrix();
            glPushMatrix();
                glTranslatef(0.0f, -0.05f, 0.0f);
                glutSolidSphere(0.045, 8, 6);
            glPopMatrix();
        glPopMatrix();
    }

    // Aura 3D clara da Coleira Protetora ao redor do cachorro (anel + cupula translucida ciano)
    if (dog.protectiveCollarActive && !dog.heldByOwner) {
        const float pulseR = 0.62f + 0.04f * std::sin(dog.protectiveCollarTimer * 7.0f);
        drawGroundRing(pos.x, pos.z, pulseR, 0.22f, 0.92f, 0.96f, 0.72f, pos.y + 0.02f);


        glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        const float bubbleAlpha = (dog.protectiveCollarTimer < 2.5f)
            ? (0.10f + 0.09f * std::fabs(std::sin(dog.protectiveCollarTimer * 12.0f)))
            : 0.16f;
        glColor4f(0.24f, 0.92f, 0.98f, bubbleAlpha);
        glPushMatrix();
            glTranslatef(pos.x, pos.y + 0.36f, pos.z);
            glScalef(0.56f, 0.50f, 0.68f);
            glutSolidSphere(1.0, 14, 10);
        glPopMatrix();
        glPopAttrib();
    }

    // Aura verde-esmeralda nas patas (no chao e no ar) quando Botinhas Superpulo estao ativas
    if (dog.superJumpActive && !dog.heldByOwner) {
        const float pulse = 0.50f + 0.25f * std::sin(dog.superJumpTimer * 9.0f);
        drawGroundRing(pos.x, pos.z, dog.grounded ? 0.54f : 0.44f, 0.20f, 0.92f, 0.54f, pulse, pos.y + 0.02f);
        if (!dog.grounded) {
            drawGroundRing(pos.x, pos.z, 0.64f, 0.55f, 1.00f, 0.72f, 0.48f, pos.y - 0.08f);
        }
    }
}

// APRESENTACAO - Animacao hierarquica por partes rigidas do modelo.
// O corpo estabelece a transformacao base; patas, orelhas e cauda recebem
// rotacoes locais em torno de seus pivos. Push/PopMatrix isolam cada parte.
// Fases de corrida geram movimentos periodicos; nao usamos skinning por shader.
void Renderer::drawArticulatedDog(
    const DogRenderState& dog,
    float slideT,
    float gallop,
    float legSwing,
    float earBounce,
    float tailWag,
    bool hitFlash,
    bool boostTint,
    bool overrideCollarColor,
    const Vec3& collarOverrideColor
) const {
    const DogBreed breed = dog.breed;
    const bool isCorgi = (breed == DogBreed::Corgi);
    const bool isHusky = (breed == DogBreed::Husky);
    const bool hasUprightEars = isCorgi || isHusky;

    const Vec3 furTint = hitFlash
        ? Vec3(1.00f, 0.45f, 0.38f)
        : (boostTint ? Vec3(1.04f, 0.99f, 0.88f) : Vec3(1.00f, 1.00f, 1.00f));

    // Abaixamento vertical da raiz durante agachamento/deslize ("sploot") calibrado por altura de pata
    const float bodySlideDropY = (isCorgi ? -0.090f : -0.115f) * slideT;

    glPushMatrix();
        glTranslatef(0.0f, bodySlideDropY, 0.0f);

        // 1. Tronco (raiz da hierarquia articulada)
        assets_.drawDogPart(breed, DogPart::Body, furTint, false, collarOverrideColor);

        // 2. Ramo hierarquico: neck -> (head -> ear_left/ear_right) + (collar -> collar_tag)
        const Vec3 neckPivot = assets_.dogPartLocalPivot(breed, DogPart::Neck);
        const float neckPitchDeg = -20.0f * slideT - 3.5f * gallop * (1.0f - slideT);
        glPushMatrix();
            glTranslatef(neckPivot.x, neckPivot.y, neckPivot.z);
            glRotatef(neckPitchDeg, 1.0f, 0.0f, 0.0f);
            assets_.drawDogPart(breed, DogPart::Neck, furTint, false, collarOverrideColor);

            // 2a. Cabeca e orelhas (erguidas em Corgi/Husky vs caidas em Poodle/Beagle)
            const Vec3 headPivot = assets_.dogPartLocalPivot(breed, DogPart::Head);
            const float headPitchDeg = 22.0f * slideT + 4.0f * gallop * (1.0f - slideT);
            const float headRollDeg = dog.leanDegrees * 0.22f;
            glPushMatrix();
                glTranslatef(headPivot.x, headPivot.y, headPivot.z);
                glRotatef(headPitchDeg, 1.0f, 0.0f, 0.0f);
                glRotatef(headRollDeg, 0.0f, 0.0f, 1.0f);
                glPushMatrix();
                    const DogVisualTuning visualTuning = dogVisualTuning(breed);
                    glScalef(visualTuning.headWidthScale, 1.0f,
                             visualTuning.muzzleDepthScale);
                    assets_.drawDogPart(breed, DogPart::Head, furTint, false,
                                        collarOverrideColor);
                glPopMatrix();

                const DogPart earParts[2] = {DogPart::EarLeft, DogPart::EarRight};
                const float earSides[2] = {-1.0f, 1.0f};
                if (hasUprightEars) {
                    // Orelhas erguidas (+Y): rotacao +X inclina pontas para tras (+Z) no vento;
                    // rotacao -side*Z abre suavemente as pontas para fora sem cruzar sobre a testa
                    const float uprightWindPitch =
                        24.0f * slideT
                        + (dog.grounded ? (3.5f * std::fabs(gallop)) : 12.0f)
                        - 3.0f * slideT * std::sin(dog.slideElapsed * 28.0f);
                    const float uprightFlare = 2.0f + (8.0f * slideT) + (dog.grounded ? 0.0f : 6.0f) + earBounce * 0.45f;
                    for (int e = 0; e < 2; ++e) {
                        const Vec3 earPivot = assets_.dogPartLocalPivot(breed, earParts[e]);
                        glPushMatrix();
                            glTranslatef(earPivot.x, earPivot.y, earPivot.z);
                            glRotatef(uprightWindPitch, 1.0f, 0.0f, 0.0f);
                            glRotatef(-earSides[e] * uprightFlare, 0.0f, 0.0f, 1.0f);
                            assets_.drawDogPart(breed, earParts[e], furTint, false, collarOverrideColor);
                        glPopMatrix();
                    }
                } else {
                    // Orelhas caidas (-Y): rotacao -X esvoaca pontas para tras (+Z);
                    // rotacao +side*Z abre as orelhas para fora sem penetrar as bochechas
                    const float earExtra = (14.0f * slideT) + (dog.grounded ? 0.0f : 14.0f);
                    const float earWindPitch =
                        -36.0f * slideT
                        - (dog.grounded ? (5.0f * std::fabs(gallop)) : 18.0f)
                        + 5.0f * slideT * std::sin(dog.slideElapsed * 28.0f);
                    for (int e = 0; e < 2; ++e) {
                        const Vec3 earPivot = assets_.dogPartLocalPivot(breed, earParts[e]);
                        glPushMatrix();
                            glTranslatef(earPivot.x, earPivot.y, earPivot.z);
                            glRotatef(earWindPitch, 1.0f, 0.0f, 0.0f);
                            glRotatef(earSides[e] * (4.0f + earExtra + earBounce), 0.0f, 0.0f, 1.0f);
                            assets_.drawDogPart(breed, earParts[e], furTint, false, collarOverrideColor);
                        glPopMatrix();
                    }
                }
            glPopMatrix();

            // 2b. Coleira e pingente dourado
            const Vec3 collarPivot = assets_.dogPartLocalPivot(breed, DogPart::Collar);
            glPushMatrix();
                glTranslatef(collarPivot.x, collarPivot.y, collarPivot.z);
                assets_.drawDogPart(breed, DogPart::Collar, furTint, overrideCollarColor, collarOverrideColor);

                const Vec3 tagPivot = assets_.dogPartLocalPivot(breed, DogPart::CollarTag);
                const float tagPitchDeg = 10.0f * gallop * (1.0f - slideT) + 28.0f * slideT;
                const float tagRollDeg = -dog.leanDegrees * 0.65f;
                glPushMatrix();
                    glTranslatef(tagPivot.x, tagPivot.y, tagPivot.z);
                    glRotatef(tagPitchDeg, 1.0f, 0.0f, 0.0f);
                    glRotatef(tagRollDeg, 0.0f, 0.0f, 1.0f);
                    assets_.drawDogPart(breed, DogPart::CollarTag, furTint, false, collarOverrideColor);
                glPopMatrix();
            glPopMatrix();
        glPopMatrix();

        // 3. Quatro patas articuladas com galope, salto e deslize ("sploot") nos pivos anatomicos
        const DogPart legParts[4] = {
            DogPart::FrontLegLeft,
            DogPart::FrontLegRight,
            DogPart::RearLegLeft,
            DogPart::RearLegRight
        };
        const float legSign[4] = {1.0f, -1.0f, -1.0f, 1.0f};
        const float legSide[4] = {-1.0f, 1.0f, -1.0f, 1.0f};
        const DogBootVisualTuning bootTuning = dogBootVisualTuning(breed);
        for (int i = 0; i < 4; ++i) {
            const Vec3 legPivot = assets_.dogPartLocalPivot(breed, legParts[i]);
            const float runAngle = (dog.grounded || dog.heldByOwner)
                ? (legSwing * legSign[i])
                : ((i < 2) ? 36.0f : -36.0f);
            const float slideLegAngle = (i < 2) ? 72.0f : -74.0f;
            const float pitchAngle = lerp(runAngle, slideLegAngle, slideT);
            const float splayRoll = legSide[i] * 12.0f * slideT;

            glPushMatrix();
                glTranslatef(legPivot.x, legPivot.y, legPivot.z);
                glRotatef(splayRoll, 0.0f, 0.0f, 1.0f);
                glRotatef(pitchAngle, 1.0f, 0.0f, 0.0f);
                assets_.drawDogPart(breed, legParts[i], furTint, false, collarOverrideColor);

                if (dog.superJumpActive) {
                    const std::size_t sideIdx = (i == 1 || i == 3) ? 1u : 0u;
                    const float bootOffsetZ = (i >= 2) ? bootTuning.rearOffsetZ : bootTuning.frontOffsetZ;
                    if (dogBootLists_[sideIdx] != 0u) {
                        applyMaterialStyle(MaterialKind::Glossy);
                        glPushMatrix();
                            glTranslatef(0.0f, -legPivot.y + bootTuning.offsetY, bootOffsetZ);
                            glScalef(bootTuning.scale.x, bootTuning.scale.y, bootTuning.scale.z);
                            glCallList(dogBootLists_[sideIdx]);
                        glPopMatrix();
                        applyMaterialStyle(MaterialKind::Default);
                    }
                }
            glPopMatrix();
        }

        // 4. Cauda articulada na traseira (+Z)
        const Vec3 tailPivot = assets_.dogPartLocalPivot(breed, DogPart::Tail);
        const float tailSlidePitch = isHusky ? 38.0f : 48.0f;
        const float tailAirPitch = isHusky ? -10.0f : -14.0f;
        const float tailPitchDeg = lerp(dog.grounded ? 0.0f : tailAirPitch, tailSlidePitch, slideT);
        const float tailWagDeg = isCorgi ? (tailWag * 1.15f) : tailWag;
        glPushMatrix();
            glTranslatef(tailPivot.x, tailPivot.y, tailPivot.z);
            glRotatef(tailWagDeg, 0.0f, 1.0f, 0.0f);
            glRotatef(tailPitchDeg, 1.0f, 0.0f, 0.0f);
            assets_.drawDogPart(breed, DogPart::Tail, furTint, false, collarOverrideColor);
        glPopMatrix();
    glPopMatrix();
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
    // Iluminacao frontal suave de estudio exclusiva da vitrine 3D (isolada por GL_LIGHTING_BIT)
    if (game.renderOptions().lightingEnabled) {
        const GLfloat previewKeyPos[4] = {1.5f, 2.2f, -2.6f, 0.0f};
        const GLfloat previewFillPos[4] = {-1.8f, 1.1f, -1.6f, 0.0f};
        glLightfv(GL_LIGHT0, GL_POSITION, previewKeyPos);
        glLightfv(GL_LIGHT1, GL_POSITION, previewFillPos);
    }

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
    previewDog.supportShadowY = 0.0f;
    previewDog.slopeDegrees = 0.0f;
    previewDog.verticalVelocity = 0.0f;
    previewDog.leanDegrees = 0.0f;
    previewDog.animPhase = 0.0f;
    previewDog.tailPhase = 0.55f;
    previewDog.grounded = true;
    previewDog.ducking = false;
    previewDog.slideBlend = 0.0f;
    previewDog.slideElapsed = 0.0f;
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
    previewDog.heldByOwner = false;
    previewDog.heldYawDegrees = 0.0f;
    previewDog.heldRollDegrees = 0.0f;
    previewDog.dizzyActive = false;
    previewDog.dizzyPhase = 0.0f;
    previewDog.stunnedRollDegrees = 0.0f;
    previewDog.leashVisible = false;
    previewDog.introPitchDegrees = 0.0f;

    drawDogProxy(previewDog);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glPopAttrib();

    // Segunda vitrine 3D: Avatar da Tutora selecionado (reutiliza drawOwnerProxy)
    int ovX = 0;
    int ovY = 0;
    int ovW = 0;
    int ovH = 0;
    HUD::ownerSelectPreviewRect(viewportWidth_, viewportHeight_, ovX, ovY, ovW, ovH);

    const int ox = clamp(ovX + 2, 0, viewportWidth_);
    const int oy = clamp(ovY + 2, 0, viewportHeight_);
    const int oMaxW = viewportWidth_ - ox;
    const int oMaxH = viewportHeight_ - oy;
    const int ow = clamp(ovW - 4, 0, oMaxW);
    const int oh = clamp(ovH - 4, 0, oMaxH);
    if (ow <= 8 || oh <= 8) {
        return;
    }

    glPushAttrib(
        GL_VIEWPORT_BIT | GL_SCISSOR_BIT | GL_ENABLE_BIT |
        GL_DEPTH_BUFFER_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT
    );

    glEnable(GL_SCISSOR_TEST);
    glScissor(ox, oy, ow, oh);
    glViewport(ox, oy, ow, oh);
    glClear(GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glShadeModel(game.renderOptions().smoothShading ? GL_SMOOTH : GL_FLAT);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluPerspective(38.0, static_cast<double>(ow) / static_cast<double>(oh), 0.1, 20.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    gluLookAt(
        1.20, 1.28, -2.60,
        0.00, 0.92,  0.00,
        0.00, 1.00,  0.00
    );

    setupLighting(game.renderOptions());
    // Iluminacao frontal suave de estudio para destacar rosto, cabelo e roupas das 4 tutoras
    if (game.renderOptions().lightingEnabled) {
        const GLfloat previewKeyPos[4] = {1.5f, 2.3f, -2.8f, 0.0f};
        const GLfloat previewFillPos[4] = {-1.8f, 1.2f, -1.8f, 0.0f};
        const GLfloat previewFillDiff[4] = {0.42f, 0.44f, 0.48f, 1.0f};
        glLightfv(GL_LIGHT0, GL_POSITION, previewKeyPos);
        glLightfv(GL_LIGHT1, GL_POSITION, previewFillPos);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, previewFillDiff);
    }

    glPushMatrix();
        glColor3f(0.28f, 0.44f, 0.42f);
        glTranslatef(0.0f, -0.03f, 0.0f);
        glScalef(1.0f, 0.08f, 1.0f);
        glutSolidSphere(0.68, 18, 8);
    glPopMatrix();

    OwnerRenderState previewOwner = game.ownerRenderState();
    previewOwner.position = Vec3(0.0f, 0.0f, 0.0f);
    previewOwner.supportShadowY = 0.0f;
    previewOwner.slopeDegrees = 0.0f;
    previewOwner.verticalVelocity = 0.0f;
    previewOwner.leanDegrees = 0.0f;
    previewOwner.animPhase = 0.0f;
    previewOwner.grounded = true;
    previewOwner.sliding = false;
    previewOwner.slideBlend = 0.0f;
    previewOwner.slideElapsed = 0.0f;
    previewOwner.recovering = false;
    previewOwner.recoverTimer = 0.0f;
    previewOwner.vulnerable = false;
    previewOwner.vulnerabilityTimer = 0.0f;
    previewOwner.recoveryFeedbackTimer = 0.0f;
    previewOwner.approaching = false;
    previewOwner.capturing = false;
    previewOwner.celebrating = false;
    previewOwner.pickupAnimActive = false;
    previewOwner.defeatAnimActive = false;
    previewOwner.dizzyActive = false;
    previewOwner.boostedJump = false;
    previewOwner.landingImpactTimer = 0.0f;
    previewOwner.introWalkAnimActive = false;
    previewOwner.leashVisible = false;

    drawOwnerProxy(previewOwner);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glPopAttrib();
}

void Renderer::drawOwnerProxy(const OwnerRenderState& owner) const {
    const Vec3& pos = owner.position;

    const float rawSlide = (owner.pickupAnimActive || owner.defeatAnimActive) ? 0.0f : clamp(owner.slideBlend, 0.0f, 1.0f);
    const float slideT = rawSlide * rawSlide * (3.0f - 2.0f * rawSlide);
    const float defeatSitT = (owner.defeatAnimActive && owner.defeatSeated)
        ? clamp(owner.defeatSitBlend, 0.0f, 1.0f)
        : 0.0f;

    const float heightAboveSupport = (pos.y > owner.supportShadowY) ? (pos.y - owner.supportShadowY) : 0.0f;
    const float shadowSpread = clamp(1.0f + heightAboveSupport * 0.11f, 1.0f, 1.42f);
    const float shadowOpacity = clamp(0.56f * std::exp(-heightAboveSupport * 0.28f), 0.14f, 0.56f);
    drawContactShadow(
        pos.x,
        pos.z,
        0.46f * shadowSpread * (1.0f + 0.20f * slideT + 0.18f * defeatSitT),
        0.46f * shadowSpread * (1.0f + 0.90f * slideT + 0.62f * defeatSitT),
        owner.supportShadowY,
        shadowOpacity,
        -0.10f - 0.04f * heightAboveSupport,
        -0.05f
    );

    if (owner.grounded && slideT > 0.15f) {
        drawSlideDustEffect(pos.x, owner.supportShadowY, pos.z, slideT, owner.slideElapsed, 1.05f);
    }
    if (owner.boostedJump && owner.timeSinceLaunch < 0.48f) {
        drawBoostLaunchEffect(pos.x, pos.y, pos.z, owner.timeSinceLaunch, 1.08f);
    }
    if (owner.grounded && owner.landingImpactTimer > 0.0f) {
        drawLandingDustRing(pos.x, owner.supportShadowY, pos.z, owner.landingImpactTimer, 0.90f);
    }

    // Indicadores visuais na superficie de apoio quando a tutora e controlada pelo jogador
    if (owner.celebrating) {
        drawGroundRing(pos.x, pos.z, 0.90f, 0.26f, 0.95f, 0.54f, 0.82f, owner.supportShadowY);
    } else if (owner.vulnerable) {
        const float pulse = 0.45f + 0.35f * std::sin(owner.vulnerabilityTimer * 10.0f);
        drawGroundRing(pos.x, pos.z, 0.82f, 0.98f, 0.48f, 0.16f, pulse, owner.supportShadowY);
    } else if (owner.recoveryFeedbackTimer > 0.0f) {
        drawGroundRing(pos.x, pos.z, 0.82f, 0.25f, 0.92f, 0.55f, 0.55f, owner.supportShadowY);
    }

    const float stride = std::sin(owner.animPhase);
    const float runBob = (owner.capturing || !owner.grounded || owner.celebrating ||
                          owner.defeatAnimActive ||
                          (owner.pickupAnimActive && !owner.approaching))
        ? 0.0f
        : (0.05f * std::fabs(stride));
    const float slideSkim = (owner.grounded && slideT > 0.1f)
        ? (0.008f * slideT * std::sin(owner.slideElapsed * 34.0f))
        : 0.0f;
    const float bobY = runBob * (1.0f - slideT) + slideSkim;

    const float strideAmp = owner.approaching ? 40.0f :
                            owner.recovering ? 18.0f :
                            (owner.capturing || owner.celebrating) ? 8.0f : 32.0f;
    const float limbAngle = owner.grounded ? (strideAmp * stride) : 26.0f;

    float baseLean = -6.0f;
    if (owner.defeatAnimActive) {
        baseLean = owner.defeatBendDegrees;
    } else if (owner.introWalkAnimActive) {
        baseLean = owner.introBendDegrees;
    } else if (owner.pickupAnimActive) {
        baseLean = owner.pickupBendDegrees;
    } else if (owner.celebrating) {
        baseLean = 6.0f;
    } else if (owner.capturing) {
        baseLean = -26.0f;
    } else if (owner.approaching) {
        baseLean = -15.0f;
    } else if (owner.recovering) {
        baseLean = 14.0f;
    }
    // Ao subir rampas, inclina levemente o tronco para frente (corrida em aclive)
    if (!owner.pickupAnimActive && !owner.defeatAnimActive && owner.grounded && std::fabs(owner.slopeDegrees) > 1.0f) {
        baseLean -= clamp(owner.slopeDegrees * 0.45f, -12.0f, 12.0f) * (1.0f - slideT);
    }

    // Deslizamento articulado (baseball/parkour slide): tronco reclinado +52 deg sem achatamento vertical,
    // mantendo topo da cabeca em ~0.87m (< 0.92m da AABB e abaixo da barreira de 1.15m)
    const float forwardLean = (owner.pickupAnimActive || owner.defeatAnimActive || owner.introWalkAnimActive)
        ? baseLean
        : lerp(baseLean, 52.0f, slideT);
    const float slideYaw = -16.0f * slideT;
    const float slideRoll = -6.0f * slideT;

    const float stumbleRoll = owner.recovering
        ? (12.0f * std::sin(owner.recoverTimer * 20.0f))
        : 0.0f;

    const bool recoverFlash = owner.recovering && (std::sin(owner.recoverTimer * 24.0f) > 0.0f);
    const float sweaterR = recoverFlash
        ? 0.98f
        : (owner.approaching ? clamp(owner.topColor.x + 0.12f, 0.0f, 1.0f) : owner.topColor.x);
    const float sweaterG = recoverFlash
        ? 0.72f
        : (owner.approaching ? clamp(owner.topColor.y * 0.85f, 0.0f, 1.0f) : owner.topColor.y);
    const float sweaterB = recoverFlash
        ? 0.26f
        : (owner.approaching ? clamp(owner.topColor.z * 0.85f, 0.0f, 1.0f) : owner.topColor.z);
    const float pantsR = owner.pantsColor.x;
    const float pantsG = owner.pantsColor.y;
    const float pantsB = owner.pantsColor.z;
    const float shoeR = owner.shoeColor.x;
    const float shoeG = owner.shoeColor.y;
    const float shoeB = owner.shoeColor.z;
    const float skinR = owner.skinColor.x;
    const float skinG = owner.skinColor.y;
    const float skinB = owner.skinColor.z;
    const float hairR = owner.hairColor.x;
    const float hairG = owner.hairColor.y;
    const float hairB = owner.hairColor.z;

    const float crouchDrop = (owner.pickupAnimActive || (owner.defeatAnimActive && !owner.defeatSeated))
        ? owner.pickupCrouchY
        : 0.0f;
    const float legHeightScale = clamp(1.0f - crouchDrop * 0.95f, 0.72f, 1.0f);
    float hipY = lerp(0.78f, 0.21f, slideT);
    if (owner.defeatAnimActive) {
        hipY = owner.defeatSeated ? lerp(0.78f, 0.20f, defeatSitT) : (0.78f - crouchDrop);
    } else if (owner.pickupAnimActive) {
        hipY = 0.78f - crouchDrop;
    }

    glPushMatrix();
        glTranslatef(pos.x, pos.y + bobY, pos.z);
        glRotatef(owner.leanDegrees + stumbleRoll + slideRoll, 0.0f, 0.0f, 1.0f);
        if (!owner.pickupAnimActive && !owner.defeatAnimActive && owner.grounded && slideT > 0.01f && std::fabs(owner.slopeDegrees) > 0.5f) {
            glRotatef(clamp(owner.slopeDegrees, -24.0f, 24.0f) * slideT, 1.0f, 0.0f, 0.0f);
        }
        glRotatef(slideYaw, 0.0f, 1.0f, 0.0f);

        if (assets_.hasOwnerModel(owner.avatar)) {
            drawArticulatedOwner(
                owner,
                slideT,
                defeatSitT,
                stride,
                limbAngle,
                forwardLean,
                crouchDrop,
                legHeightScale,
                recoverFlash
            );
        } else {
        // Quadril / cintura em jeans para manter emenda continua entre tronco reclinado e pernas
        glColor3f(pantsR, pantsG, pantsB);
        glPushMatrix();
            glTranslatef(0.0f, hipY + 0.02f, 0.0f);
            glScalef(1.0f, 0.72f, 0.78f);
            glutSolidSphere(0.22, 10, 8);
        glPopMatrix();

        // 1. Pernas articuladas em 2 segmentos (coxa + joelho + canela + tenis):
        //    no deslize, perna direita estende rente ao asfalto (-Z) e perna esquerda dobra dobrada em figura-4;
        //    no Game Over por colisao, ambas sentam estendidas a frente em V com joelhos leves
        for (int side = -1; side <= 1; side += 2) {
            const float xOff = 0.12f * static_cast<float>(side);
            const bool pickupIdleLegs = (owner.pickupAnimActive && !owner.approaching);
            const float runHipPitch = pickupIdleLegs ? 0.0f : (limbAngle * static_cast<float>(side));

            float runKneeBend = 0.0f;
            if (!pickupIdleLegs) {
                if (!owner.grounded) {
                    runKneeBend = 26.0f;
                } else if (runHipPitch < 0.0f) {
                    runKneeBend = clamp(-runHipPitch * 0.85f, 0.0f, 38.0f);
                } else {
                    runKneeBend = clamp(runHipPitch * 0.28f, 0.0f, 14.0f);
                }
            }

            float hipPitch = 0.0f;
            float hipRoll = 0.0f;
            float kneeBend = 0.0f;
            if (owner.defeatAnimActive) {
                if (owner.defeatSeated) {
                    hipPitch = lerp(0.0f, 87.0f, defeatSitT);
                    hipRoll = lerp(0.0f, 15.0f * static_cast<float>(side), defeatSitT);
                    kneeBend = lerp(0.0f, 8.0f, defeatSitT);
                } else {
                    hipPitch = 0.0f;
                    hipRoll = 4.0f * static_cast<float>(side);
                    kneeBend = (crouchDrop > 0.02f) ? 14.0f : 0.0f;
                }
            } else {
                const float slideHipPitch = (side > 0) ? 85.0f : 62.0f;
                const float slideHipRoll = (side > 0) ? 5.0f : -42.0f;
                const float slideKneeBend = (side > 0) ? 10.0f : 104.0f;

                hipPitch = lerp(runHipPitch, slideHipPitch, slideT);
                hipRoll = lerp(0.0f, slideHipRoll, slideT);
                kneeBend = lerp(runKneeBend, slideKneeBend, slideT);
            }

            glPushMatrix();
                glTranslatef(xOff, hipY, 0.0f);
                glRotatef(hipRoll, 0.0f, 0.0f, 1.0f);
                glRotatef(hipPitch, 1.0f, 0.0f, 0.0f);
                glScalef(1.0f, legHeightScale, 1.0f);

                // Coxa
                glColor3f(pantsR, pantsG, pantsB);
                glPushMatrix();
                    glTranslatef(0.0f, -0.18f, 0.0f);
                    drawBox(0.165f, 0.36f, 0.185f);
                glPopMatrix();

                // Articulacao do joelho + canela + tenis
                glPushMatrix();
                    glTranslatef(0.0f, -0.36f, 0.0f);
                    glutSolidSphere(0.082, 8, 6);
                    glRotatef(-kneeBend, 1.0f, 0.0f, 0.0f);

                    glColor3f(pantsR * 0.94f, pantsG * 0.94f, pantsB * 0.94f);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.17f, 0.0f);
                        drawBox(0.155f, 0.34f, 0.175f);
                    glPopMatrix();

                    // Tenis
                    glColor3f(shoeR, shoeG, shoeB);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.36f, -0.04f);
                        drawBox(0.17f, 0.12f, 0.26f);
                    glPopMatrix();
                glPopMatrix();
            glPopMatrix();
        }

        // Tronco, bracos e cabeca com postura articulada coerente
        glPushMatrix();
            glTranslatef(0.0f, hipY, 0.0f);
            glRotatef(owner.pickupAnimActive ? owner.pickupSwayDegrees : 0.0f, 0.0f, 0.0f, 1.0f);
            glRotatef(forwardLean, 1.0f, 0.0f, 0.0f);
            glTranslatef(0.0f, -0.78f, 0.0f);

            // 2. Tronco (sueter coral)
            glColor3f(sweaterR, sweaterG, sweaterB);
            glPushMatrix();
                glTranslatef(0.0f, 1.08f, 0.0f);
                drawBox(0.46f, 0.60f, 0.28f);
            glPopMatrix();

            // 3. Bracos articulados em 2 segmentos (ombro + cotovelo + mao)
            for (int side = -1; side <= 1; side += 2) {
                const float xOff = 0.31f * static_cast<float>(side);
                float runArmPitch = -limbAngle * static_cast<float>(side);
                float runArmSpread = 0.0f;
                float runElbowFlex = 14.0f;

                if (owner.defeatAnimActive) {
                    runArmPitch = owner.defeatArmPitch;
                    runArmSpread = owner.defeatArmSpread * static_cast<float>(side);
                    runElbowFlex = owner.defeatElbowFlex;
                } else if (owner.introWalkAnimActive) {
                    if (side > 0) {
                        runArmPitch = owner.introRightArmPitch;
                        runArmSpread = owner.introRightArmSpread;
                        runElbowFlex = owner.introRightElbowFlex;
                    } else {
                        runArmPitch = owner.introLeftArmPitch;
                        runArmSpread = owner.introLeftArmSpread;
                        runElbowFlex = owner.introLeftElbowFlex;
                    }
                } else if (owner.pickupAnimActive) {
                    runArmPitch = owner.pickupArmPitch;
                    if (owner.approaching) {
                        runArmPitch += -limbAngle * 0.55f * static_cast<float>(side);
                    }
                    runArmSpread = -owner.pickupArmHug * static_cast<float>(side);
                    runElbowFlex = 0.0f;
                } else if (owner.celebrating) {
                    runArmPitch = 148.0f;
                    runArmSpread = 22.0f * static_cast<float>(side);
                    runElbowFlex = 0.0f;
                } else if (owner.capturing) {
                    runArmPitch = 74.0f;
                    runElbowFlex = 12.0f;
                } else if (owner.recovering) {
                    runArmPitch = 28.0f;
                    runArmSpread = 38.0f * static_cast<float>(side);
                    runElbowFlex = 24.0f;
                } else if (owner.approaching) {
                    runArmPitch = 24.0f - limbAngle * 0.75f * static_cast<float>(side);
                    runElbowFlex = 22.0f;
                } else if (owner.boostedJump) {
                    // Postura atletica erguida durante salto impulsionado por trampolim
                    runArmPitch = 128.0f;
                    runArmSpread = 22.0f * static_cast<float>(side);
                    runElbowFlex = 18.0f;
                }

                // Bracos no deslize: direito a frente para equilibrio, esquerdo baixo apoiando perto do chao
                const float slideArmPitch = (side > 0) ? 66.0f : -18.0f;
                const float slideArmSpread = (side > 0) ? 26.0f : -32.0f;
                const float slideElbowFlex = (side > 0) ? 24.0f : 26.0f;

                const bool lockPoseArms =
                    (owner.pickupAnimActive || owner.defeatAnimActive || owner.introWalkAnimActive);
                const float armPitch = lockPoseArms ? runArmPitch : lerp(runArmPitch, slideArmPitch, slideT);
                const float armSpread = lockPoseArms ? runArmSpread : lerp(runArmSpread, slideArmSpread, slideT);
                const float elbowFlex = lockPoseArms ? runElbowFlex : lerp(runElbowFlex, slideElbowFlex, slideT);

                glPushMatrix();
                    glTranslatef(xOff, 1.32f, 0.0f);
                    glRotatef(armSpread, 0.0f, 0.0f, 1.0f);
                    glRotatef(armPitch, 1.0f, 0.0f, 0.0f);

                    glColor3f(sweaterR * 0.95f, sweaterG * 0.92f, sweaterB * 0.92f);
                    glPushMatrix();
                        glTranslatef(0.0f, -0.12f, 0.0f);
                        drawBox(0.13f, 0.24f, 0.14f);
                    glPopMatrix();

                    glPushMatrix();
                        glTranslatef(0.0f, -0.24f, 0.0f);
                        glRotatef(elbowFlex, 1.0f, 0.0f, 0.0f);

                        glPushMatrix();
                            glTranslatef(0.0f, -0.115f, 0.0f);
                            drawBox(0.122f, 0.23f, 0.132f);
                        glPopMatrix();

                        glColor3f(skinR, skinG, skinB);
                        glPushMatrix();
                            glTranslatef(0.0f, -0.26f, 0.0f);
                            glutSolidSphere(0.065, 8, 6);
                        glPopMatrix();
                    glPopMatrix();
                glPopMatrix();
            }

            // 4. Cabeca e penteado do avatar: contrapitch no deslize ou balanco tonto no Game Over
            glColor3f(skinR, skinG, skinB);
            glPushMatrix();
                glTranslatef(0.0f, 1.56f, 0.0f);
                if (owner.defeatAnimActive) {
                    glRotatef(owner.defeatHeadYaw, 0.0f, 1.0f, 0.0f);
                    glRotatef(owner.defeatHeadPitch, 1.0f, 0.0f, 0.0f);
                } else if (owner.introWalkAnimActive) {
                    glRotatef(owner.introHeadYaw, 0.0f, 1.0f, 0.0f);
                    glRotatef(owner.introHeadPitch, 1.0f, 0.0f, 0.0f);
                } else {
                    glRotatef(-38.0f * slideT, 1.0f, 0.0f, 0.0f);
                    glRotatef(14.0f * slideT, 0.0f, 1.0f, 0.0f);
                }
                glutSolidSphere(0.18, 12, 10);

                glColor3f(hairR, hairG, hairB);
                if (owner.hairStyle == OwnerHairStyle::CurlyAfro) {
                    glPushMatrix();
                        glTranslatef(0.0f, 0.08f, 0.03f);
                        glScalef(1.16f, 1.05f, 1.12f);
                        glutSolidSphere(0.20, 12, 10);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(-0.14f, 0.03f, 0.04f);
                        glutSolidSphere(0.11, 8, 6);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(0.14f, 0.03f, 0.04f);
                        glutSolidSphere(0.11, 8, 6);
                    glPopMatrix();
                } else if (owner.hairStyle == OwnerHairStyle::ShortBob) {
                    glPushMatrix();
                        glTranslatef(0.0f, 0.05f, 0.03f);
                        glScalef(1.06f, 1.00f, 1.05f);
                        glutSolidSphere(0.185, 10, 8);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(-0.14f, -0.04f, 0.04f);
                        glScalef(0.65f, 1.15f, 0.90f);
                        glutSolidSphere(0.085, 8, 6);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(0.14f, -0.04f, 0.04f);
                        glScalef(0.65f, 1.15f, 0.90f);
                        glutSolidSphere(0.085, 8, 6);
                    glPopMatrix();
                } else if (owner.hairStyle == OwnerHairStyle::Ponytail) {
                    glPushMatrix();
                        glTranslatef(0.0f, 0.05f, 0.03f);
                        glutSolidSphere(0.175, 10, 8);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(0.0f, 0.04f, 0.18f);
                        glRotatef(22.0f + 10.0f * std::sin(owner.animPhase), 1.0f, 0.0f, 0.0f);
                        glScalef(0.75f, 1.65f, 0.75f);
                        glutSolidSphere(0.085, 8, 6);
                    glPopMatrix();
                } else {
                    // OwnerHairStyle::HighBun
                    glPushMatrix();
                        glTranslatef(0.0f, 0.05f, 0.03f);
                        glutSolidSphere(0.175, 10, 8);
                    glPopMatrix();
                    glPushMatrix();
                        glTranslatef(0.0f, 0.08f + 0.014f * slideT * std::sin(owner.slideElapsed * 22.0f), 0.19f);
                        glutSolidSphere(0.095, 8, 6);
                    glPopMatrix();
                }
            glPopMatrix();
        glPopMatrix();
        }
    glPopMatrix();

    // Estrelinhas douradas girando acima da cabeca da tutora no tombo de Game Over
    if (owner.dizzyActive) {
        drawDizzyStars(pos.x, pos.y + hipY + 1.12f, pos.z - 0.06f, owner.dizzyPhase, 0.32f);
    }
}

void Renderer::drawArticulatedOwner(
    const OwnerRenderState& owner,
    float slideT,
    float defeatSitT,
    float stride,
    float limbAngle,
    float forwardLean,
    float crouchDrop,
    float legHeightScale,
    bool recoverFlash
) const {
    const OwnerAvatar avatar = owner.avatar;
    const bool isIdleShowcase =
        (owner.grounded && !owner.capturing && !owner.celebrating && !owner.approaching &&
         !owner.recovering && !owner.pickupAnimActive && !owner.defeatAnimActive &&
         !owner.introWalkAnimActive && !owner.boostedJump && slideT < 0.01f &&
         std::fabs(owner.animPhase) < 1e-4f);

    const float effectiveLean = isIdleShowcase ? 0.0f : forwardLean;
    const Vec3 topTint = recoverFlash
        ? Vec3(1.00f, 0.70f, 0.32f)
        : (owner.approaching ? Vec3(1.00f, 0.90f, 0.86f) : Vec3(1.00f, 1.00f, 1.00f));

    const Vec3 pelvisPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Pelvis);
    const float baseHipY = pelvisPivot.y;
    float hipY = lerp(baseHipY, 0.22f, slideT);
    if (owner.defeatAnimActive) {
        hipY = owner.defeatSeated ? lerp(baseHipY, 0.21f, defeatSitT) : (baseHipY - crouchDrop);
    } else if (owner.pickupAnimActive) {
        hipY = baseHipY - crouchDrop;
    }

    // 1. Pelve + bolsa de petiscos no quadril direito
    const float pelvisPitch = isIdleShowcase ? 0.0f : clamp(effectiveLean * 0.28f, -8.0f, 18.0f);
    glPushMatrix();
        glTranslatef(pelvisPivot.x, hipY, pelvisPivot.z);
        glRotatef(pelvisPitch, 1.0f, 0.0f, 0.0f);
        assets_.drawOwnerPart(avatar, OwnerPart::Pelvis, topTint);

        const Vec3 treatBagPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::TreatBag);
        glPushMatrix();
            glTranslatef(treatBagPivot.x, treatBagPivot.y, treatBagPivot.z);
            const float bagBounce = isIdleShowcase ? 0.0f : (-3.5f * std::fabs(stride) * (1.0f - slideT));
            glRotatef(bagBounce, 0.0f, 0.0f, 1.0f);
            assets_.drawOwnerPart(avatar, OwnerPart::TreatBag, topTint);
        glPopMatrix();
    glPopMatrix();

    // 2. Pernas articuladas em 3 partes (coxa -> canela -> tenis) mantendo sola em Y = 0.000 m
    const OwnerPart thighParts[2] = {OwnerPart::ThighL, OwnerPart::ThighR};
    const OwnerPart shinParts[2]  = {OwnerPart::ShinL,  OwnerPart::ShinR};
    const OwnerPart footParts[2]  = {OwnerPart::FootL,  OwnerPart::FootR};
    for (int idx = 0; idx < 2; ++idx) {
        const int side = (idx == 0) ? -1 : 1;
        const bool pickupIdleLegs = (owner.pickupAnimActive && !owner.approaching);
        const float runHipPitch = (pickupIdleLegs || isIdleShowcase) ? 0.0f : (limbAngle * static_cast<float>(side));

        float runKneeBend = 0.0f;
        if (!pickupIdleLegs && !isIdleShowcase) {
            if (!owner.grounded) {
                runKneeBend = 26.0f;
            } else if (runHipPitch < 0.0f) {
                runKneeBend = clamp(-runHipPitch * 0.85f, 0.0f, 38.0f);
            } else {
                runKneeBend = clamp(runHipPitch * 0.28f, 0.0f, 14.0f);
            }
        }

        float hipPitch = 0.0f;
        float hipRoll = 0.0f;
        float kneeBend = 0.0f;
        if (owner.defeatAnimActive) {
            if (owner.defeatSeated) {
                hipPitch = lerp(0.0f, 87.0f, defeatSitT);
                hipRoll = lerp(0.0f, 15.0f * static_cast<float>(side), defeatSitT);
                kneeBend = lerp(0.0f, 8.0f, defeatSitT);
            } else {
                hipPitch = 0.0f;
                hipRoll = 4.0f * static_cast<float>(side);
                kneeBend = (crouchDrop > 0.02f) ? 14.0f : 0.0f;
            }
        } else {
            const float slideHipPitch = (side > 0) ? 85.0f : 62.0f;
            const float slideHipRoll = (side > 0) ? 5.0f : -42.0f;
            const float slideKneeBend = (side > 0) ? 10.0f : 104.0f;

            hipPitch = lerp(runHipPitch, slideHipPitch, slideT);
            hipRoll = lerp(0.0f, slideHipRoll, slideT);
            kneeBend = lerp(runKneeBend, slideKneeBend, slideT);
        }

        const Vec3 thighPivot = assets_.ownerPartLocalPivot(avatar, thighParts[idx]);
        const Vec3 shinPivot = assets_.ownerPartLocalPivot(avatar, shinParts[idx]);
        const Vec3 footPivot = assets_.ownerPartLocalPivot(avatar, footParts[idx]);

        glPushMatrix();
            glTranslatef(pelvisPivot.x + thighPivot.x, hipY + thighPivot.y, pelvisPivot.z + thighPivot.z);
            glRotatef(hipRoll, 0.0f, 0.0f, 1.0f);
            glRotatef(hipPitch, 1.0f, 0.0f, 0.0f);
            glScalef(1.0f, legHeightScale, 1.0f);
            assets_.drawOwnerPart(avatar, thighParts[idx], topTint);

            glPushMatrix();
                glTranslatef(shinPivot.x, shinPivot.y, shinPivot.z);
                glRotatef(-kneeBend, 1.0f, 0.0f, 0.0f);
                assets_.drawOwnerPart(avatar, shinParts[idx], topTint);

                glPushMatrix();
                    glTranslatef(footPivot.x, footPivot.y, footPivot.z);
                    assets_.drawOwnerPart(avatar, footParts[idx], topTint);
                glPopMatrix();
            glPopMatrix();
        glPopMatrix();
    }

    // 3. Tronco + Bracos articulados + Pescoco + Cabeca + Olhos + Cabelo + Movimento secundario
    const Vec3 torsoPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Torso);
    glPushMatrix();
        glTranslatef(pelvisPivot.x, hipY, pelvisPivot.z);
        glRotatef(owner.pickupAnimActive ? owner.pickupSwayDegrees : 0.0f, 0.0f, 0.0f, 1.0f);
        glRotatef(effectiveLean, 1.0f, 0.0f, 0.0f);
        glTranslatef(torsoPivot.x, torsoPivot.y, torsoPivot.z);
        assets_.drawOwnerPart(avatar, OwnerPart::Torso, topTint);

        const OwnerPart upperArmParts[2] = {OwnerPart::UpperArmL, OwnerPart::UpperArmR};
        const OwnerPart forearmParts[2]  = {OwnerPart::ForearmL,  OwnerPart::ForearmR};
        const OwnerPart handParts[2]     = {OwnerPart::HandL,     OwnerPart::HandR};
        const float aPoseComp = isIdleShowcase ? 4.0f : 14.0f;

        for (int idx = 0; idx < 2; ++idx) {
            const int side = (idx == 0) ? -1 : 1;
            const float s = static_cast<float>(side);
            float runArmPitch = isIdleShowcase ? 0.0f : (-limbAngle * s);
            float runArmSpread = 0.0f;
            float runElbowFlex = isIdleShowcase ? 6.0f : 26.0f;

            if (owner.defeatAnimActive) {
                runArmPitch = owner.defeatArmPitch;
                runArmSpread = owner.defeatArmSpread * s;
                runElbowFlex = owner.defeatElbowFlex;
            } else if (owner.introWalkAnimActive) {
                if (side > 0) {
                    runArmPitch = owner.introRightArmPitch;
                    runArmSpread = owner.introRightArmSpread;
                    runElbowFlex = owner.introRightElbowFlex;
                } else {
                    runArmPitch = owner.introLeftArmPitch;
                    runArmSpread = owner.introLeftArmSpread;
                    runElbowFlex = owner.introLeftElbowFlex;
                }
            } else if (owner.pickupAnimActive) {
                runArmPitch = owner.pickupArmPitch;
                if (owner.approaching) {
                    runArmPitch += -limbAngle * 0.55f * s;
                }
                runArmSpread = -owner.pickupArmHug * s;
                runElbowFlex = 12.0f;
            } else if (owner.celebrating) {
                runArmPitch = 148.0f;
                runArmSpread = 18.0f * s;
                runElbowFlex = 6.0f;
            } else if (owner.capturing) {
                runArmPitch = 74.0f;
                runElbowFlex = 14.0f;
            } else if (owner.recovering) {
                runArmPitch = 28.0f;
                runArmSpread = 34.0f * s;
                runElbowFlex = 24.0f;
            } else if (owner.approaching) {
                runArmPitch = 24.0f - limbAngle * 0.75f * s;
                runElbowFlex = 28.0f;
            } else if (owner.boostedJump) {
                runArmPitch = 128.0f;
                runArmSpread = 18.0f * s;
                runElbowFlex = 18.0f;
            }

            const float slideArmPitch = (side > 0) ? 66.0f : -18.0f;
            const float slideArmSpread = (side > 0) ? 22.0f : -28.0f;
            const float slideElbowFlex = (side > 0) ? 24.0f : 26.0f;

            const bool lockPoseArms =
                (owner.pickupAnimActive || owner.defeatAnimActive || owner.introWalkAnimActive);
            const float armPitch = lockPoseArms ? runArmPitch : lerp(runArmPitch, slideArmPitch, slideT);
            const float armSpread = lockPoseArms ? runArmSpread : lerp(runArmSpread, slideArmSpread, slideT);
            const float elbowFlex = lockPoseArms ? runElbowFlex : lerp(runElbowFlex, slideElbowFlex, slideT);

            const Vec3 upperPivot = assets_.ownerPartLocalPivot(avatar, upperArmParts[idx]);
            const Vec3 forePivot = assets_.ownerPartLocalPivot(avatar, forearmParts[idx]);
            const Vec3 handPivot = assets_.ownerPartLocalPivot(avatar, handParts[idx]);

            glPushMatrix();
                glTranslatef(upperPivot.x, upperPivot.y, upperPivot.z);
                glRotatef(armSpread, 0.0f, 0.0f, 1.0f);
                glRotatef(armPitch, 1.0f, 0.0f, 0.0f);
                // Compensa a A-pose neutra (24 deg) da malha mantendo movimento limpo sem tocar no quadril
                glRotatef(-aPoseComp * s, 0.0f, 0.0f, 1.0f);
                assets_.drawOwnerPart(avatar, upperArmParts[idx], topTint);

                glPushMatrix();
                    glTranslatef(forePivot.x, forePivot.y, forePivot.z);
                    // Eixo anatomico ortogonal ao braco em A-pose 24 deg -> flexao sagital pura em -Z
                    glRotatef(elbowFlex, 0.913545f, s * 0.406737f, 0.0f);
                    assets_.drawOwnerPart(avatar, forearmParts[idx], topTint);

                    glPushMatrix();
                        glTranslatef(handPivot.x, handPivot.y, handPivot.z);
                        assets_.drawOwnerPart(avatar, handParts[idx], topTint);
                    glPopMatrix();
                glPopMatrix();
            glPopMatrix();
        }

        const Vec3 neckPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Neck);
        const Vec3 headPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Head);
        const Vec3 eyesPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Eyes);
        const Vec3 hairPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Hair);
        const Vec3 ponyPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Ponytail);

        glPushMatrix();
            glTranslatef(neckPivot.x, neckPivot.y, neckPivot.z);
            if (!owner.defeatAnimActive && !owner.introWalkAnimActive && !isIdleShowcase) {
                glRotatef(-effectiveLean * 0.16f, 1.0f, 0.0f, 0.0f);
            }
            assets_.drawOwnerPart(avatar, OwnerPart::Neck, topTint);

            glPushMatrix();
                glTranslatef(headPivot.x, headPivot.y, headPivot.z);
                if (owner.defeatAnimActive) {
                    glRotatef(owner.defeatHeadYaw, 0.0f, 1.0f, 0.0f);
                    glRotatef(owner.defeatHeadPitch, 1.0f, 0.0f, 0.0f);
                } else if (owner.introWalkAnimActive) {
                    glRotatef(owner.introHeadYaw, 0.0f, 1.0f, 0.0f);
                    glRotatef(owner.introHeadPitch, 1.0f, 0.0f, 0.0f);
                } else {
                    glRotatef(-38.0f * slideT, 1.0f, 0.0f, 0.0f);
                    glRotatef(14.0f * slideT, 0.0f, 1.0f, 0.0f);
                    if (!isIdleShowcase) {
                        glRotatef(owner.leanDegrees * 0.16f, 0.0f, 0.0f, 1.0f);
                    }
                }
                assets_.drawOwnerPart(avatar, OwnerPart::Head, topTint);

                glPushMatrix();
                    glTranslatef(eyesPivot.x, eyesPivot.y, eyesPivot.z);
                    assets_.drawOwnerPart(avatar, OwnerPart::Eyes, topTint);
                glPopMatrix();

                glPushMatrix();
                    glTranslatef(hairPivot.x, hairPivot.y, hairPivot.z);
                    assets_.drawOwnerPart(avatar, OwnerPart::Hair, topTint);
                glPopMatrix();

                glPushMatrix();
                    glTranslatef(ponyPivot.x, ponyPivot.y, ponyPivot.z);
                    if (!isIdleShowcase) {
                        const float runEnergy = std::fabs(stride) * (1.0f - slideT);
                        const float airLift = owner.grounded ? 0.0f : 1.0f;
                        if (owner.hairStyle == OwnerHairStyle::Ponytail) {
                            const float ponyPitch = -10.0f - 13.0f * runEnergy - 15.0f * airLift + 16.0f * slideT;
                            const float ponyYaw = -owner.leanDegrees * 0.65f + 6.5f * stride * (1.0f - slideT);
                            glRotatef(ponyYaw, 0.0f, 1.0f, 0.0f);
                            glRotatef(ponyPitch, 1.0f, 0.0f, 0.0f);
                        } else if (owner.hairStyle == OwnerHairStyle::ShortBob) {
                            const float bobPitch = -4.0f - 5.5f * runEnergy - 8.0f * airLift;
                            glRotatef(bobPitch, 1.0f, 0.0f, 0.0f);
                        } else if (owner.hairStyle == OwnerHairStyle::HighBun) {
                            const float bunPitch = -4.5f * runEnergy - 6.0f * airLift + 5.0f * slideT;
                            glRotatef(-owner.leanDegrees * 0.25f, 0.0f, 0.0f, 1.0f);
                            glRotatef(bunPitch, 1.0f, 0.0f, 0.0f);
                        } else {
                            const float afroPitch = -3.0f * runEnergy - 4.0f * airLift;
                            glRotatef(afroPitch, 1.0f, 0.0f, 0.0f);
                        }
                    }
                    assets_.drawOwnerPart(avatar, OwnerPart::Ponytail, topTint);
                glPopMatrix();
            glPopMatrix();
        glPopMatrix();
    glPopMatrix();

    ++frameStats_.renderedObjects;
}

void Renderer::drawGroundRing(float x, float z, float radius, float r, float g, float b, float a, float surfaceY) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    glLineWidth(2.4f);

    const float y = surfaceY + 0.030f;
    const int slices = 24;
    glBegin(GL_LINE_LOOP);
        for (int i = 0; i < slices; ++i) {
            const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
            glVertex3f(x + std::cos(angle) * radius, y, z + std::sin(angle) * radius);
        }
    glEnd();

    glPopAttrib();
}

// APRESENTACAO - Sombra de contato aproximada (blob), desenhada na superficie.
// Uma mancha com transparencia ajuda a perceber a altura do personagem/item.
// Nao e shadow mapping: nao calculamos uma projecao completa da silhueta da luz.
void Renderer::drawContactShadow(
    float x,
    float z,
    float radiusX,
    float radiusZ,
    float surfaceY,
    float opacity,
    float sunOffsetX,
    float sunOffsetZ
) const {
    if (opacity <= 0.01f || radiusX <= 0.01f || radiusZ <= 0.01f) {
        return;
    }

    const float cx = x + sunOffsetX;
    const float cz = z + sunOffsetZ;
    const float y = surfaceY + 0.018f;

    const GLboolean wasLighting = glIsEnabled(GL_LIGHTING);
    const GLboolean wasCull = glIsEnabled(GL_CULL_FACE);
    const GLboolean wasBlend = glIsEnabled(GL_BLEND);

    if (wasLighting) { glDisable(GL_LIGHTING); }
    if (wasCull) { glDisable(GL_CULL_FACE); }
    if (!wasBlend) { glEnable(GL_BLEND); }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    const GLuint blobTex = assets_.environmentTextureId(EnvironmentTexture::BlobShadow);
    if (blobTex != 0u) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, blobTex);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1.0f, 1.0f, 1.0f, clamp(opacity, 0.0f, 0.85f));
        glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 0.0f); glVertex3f(cx - radiusX, y, cz + radiusZ);
            glTexCoord2f(1.0f, 0.0f); glVertex3f(cx + radiusX, y, cz + radiusZ);
            glTexCoord2f(1.0f, 1.0f); glVertex3f(cx + radiusX, y, cz - radiusZ);
            glTexCoord2f(0.0f, 1.0f); glVertex3f(cx - radiusX, y, cz - radiusZ);
        glEnd();
        glBindTexture(GL_TEXTURE_2D, 0u);
        glDisable(GL_TEXTURE_2D);
    } else {
        const int slices = 16;
        glBegin(GL_TRIANGLE_FAN);
            glColor4f(palette_.shadowTint.x, palette_.shadowTint.y, palette_.shadowTint.z, clamp(opacity * 0.85f, 0.0f, 0.75f));
            glVertex3f(cx, y, cz);
            glColor4f(palette_.shadowTint.x, palette_.shadowTint.y, palette_.shadowTint.z, 0.0f);
            for (int i = 0; i <= slices; ++i) {
                const float angle = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(slices);
                glVertex3f(
                    cx + std::cos(angle) * radiusX,
                    y,
                    cz + std::sin(angle) * radiusZ
                );
            }
        glEnd();
    }

    glDepthMask(GL_TRUE);
    if (!wasBlend) { glDisable(GL_BLEND); }
    if (wasCull) { glEnable(GL_CULL_FACE); }
    if (wasLighting) { glEnable(GL_LIGHTING); }
}

void Renderer::updateAndDrawGameplayParticles(
    const Game& game,
    const DogRenderState& dog,
    const OwnerRenderState& owner
) const {
    const float now = game.biscuitAnimTime();
    float dt = now - lastParticleAnimTime_;
    if (dt < 0.0f || dt > 0.25f) {
        // Reinicio de partida ou salto temporal -> limpa pool sem alocacoes
        for (std::size_t i = 0; i < particles_.size(); ++i) {
            particles_[i].active = false;
        }
        pawDustAccum_ = 0.0f;
        lastObservedBiscuits_ = game.biscuitsCollected();
        dt = 0.0f;
    }
    lastParticleAnimTime_ = now;

    auto spawnParticle = [&](const Vec3& p, const Vec3& v, const Vec3& col, float maxLife, float size, bool sparkle) {
        GameplayParticle& slot = particles_[nextParticleSlot_];
        nextParticleSlot_ = (nextParticleSlot_ + 1u) % kMaxGameplayParticles;
        slot.pos = p;
        slot.vel = v;
        slot.color = col;
        slot.life = maxLife;
        slot.maxLife = maxLife;
        slot.size = size;
        slot.active = true;
        slot.isSparkle = sparkle;
    };

    const bool playing = (game.state() == GameState::Playing);
    if (playing && dt > 0.0f) {
        // 1. Poeira leve sob as patas durante corrida no solo
        const Vec3& runnerPos = (game.gameMode() == GameMode::Rescue) ? owner.position : dog.position;
        const bool runnerGrounded = (game.gameMode() == GameMode::Rescue) ? owner.grounded : dog.grounded;
        if (runnerGrounded) {
            pawDustAccum_ += dt;
            if (pawDustAccum_ >= 0.085f) {
                pawDustAccum_ -= 0.085f;
                const float side = ((nextParticleSlot_ % 2u) == 0u) ? -0.14f : 0.14f;
                spawnParticle(
                    Vec3(runnerPos.x + side, runnerPos.y + 0.05f, runnerPos.z + 0.22f),
                    Vec3(side * 0.9f, 0.45f, 1.35f),
                    Vec3(0.92f, 0.87f, 0.78f),
                    0.34f,
                    0.068f,
                    false
                );
            }
        }

        // 2. Brilho dourado breve na coleta de biscoito/petisco
        const int curBiscuits = game.biscuitsCollected();
        if (curBiscuits > lastObservedBiscuits_) {
            for (int k = 0; k < 6; ++k) {
                const float ang = static_cast<float>(k) * (2.0f * kPi / 6.0f);
                spawnParticle(
                    Vec3(runnerPos.x, runnerPos.y + 0.48f, runnerPos.z - 0.15f),
                    Vec3(std::cos(ang) * 1.45f, 1.65f + 0.25f * static_cast<float>(k % 2), std::sin(ang) * 1.45f),
                    Vec3(1.0f, 0.86f, 0.28f),
                    0.42f,
                    0.065f,
                    true
                );
            }
        }
        lastObservedBiscuits_ = curBiscuits;

        // 3. Atualiza particulas ativas
        for (std::size_t i = 0; i < particles_.size(); ++i) {
            GameplayParticle& pt = particles_[i];
            if (!pt.active) {
                continue;
            }
            pt.life -= dt;
            if (pt.life <= 0.0f) {
                pt.active = false;
                continue;
            }
            pt.pos = pt.pos + pt.vel * dt;
            pt.vel.y -= (pt.isSparkle ? 3.5f : 0.4f) * dt;
        }
    }

    // 4. Renderiza particulas ativas + linhas sutis de velocidade no Modo Travessura
    int activeCount = 0;
    for (std::size_t i = 0; i < particles_.size(); ++i) {
        if (particles_[i].active) {
            ++activeCount;
        }
    }
    frameStats_.activeParticles = activeCount;

    const bool showSpeedLines = playing && dog.mischiefActive;
    if (activeCount == 0 && !showSpeedLines) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    for (std::size_t i = 0; i < particles_.size(); ++i) {
        const GameplayParticle& pt = particles_[i];
        if (!pt.active || pt.maxLife <= kEpsilon) {
            continue;
        }
        const float u = clamp(pt.life / pt.maxLife, 0.0f, 1.0f);
        const float r = pt.size * (pt.isSparkle ? u : (1.35f - 0.5f * u));
        glColor4f(pt.color.x, pt.color.y, pt.color.z, (pt.isSparkle ? 0.90f : 0.42f) * u);
        glPushMatrix();
            glTranslatef(pt.pos.x, pt.pos.y, pt.pos.z);
            glScalef(r, r, r);
            if (pt.isSparkle) {
                glutSolidOctahedron();
            } else if (unitSphereLowList_ != 0u) {
                glCallList(unitSphereLowList_);
            } else {
                glutSolidSphere(1.0, 6, 4);
            }
        glPopMatrix();
    }

    if (showSpeedLines) {
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (int i = 0; i < 6; ++i) {
            const float side = ((i % 2) == 0) ? -1.0f : 1.0f;
            const float phase = std::fmod(now * 4.5f + static_cast<float>(i) * 0.37f, 1.0f);
            const float lx = dog.position.x + side * (1.25f + 0.35f * static_cast<float>(i / 2));
            const float ly = dog.position.y + 0.45f + 0.38f * static_cast<float>(i % 3);
            const float lz = dog.position.z - 2.5f + phase * 6.0f;
            glColor4f(0.32f, 0.96f, 0.98f, 0.36f * (1.0f - phase));
            glVertex3f(lx, ly, lz);
            glColor4f(1.0f, 0.92f, 0.45f, 0.0f);
            glVertex3f(lx, ly, lz + 1.65f);
        }
        glEnd();
        frameStats_.activeParticles += 6;
    }

    glPopAttrib();
}

void Renderer::drawSlideDustEffect(
    float x,
    float surfaceY,
    float z,
    float slideBlend,
    float slideElapsed,
    float scale
) const {
    const float intensity = clamp(slideBlend, 0.0f, 1.0f);
    if (intensity <= 0.05f) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    // 1. Duas marcas sutis de arrasto no asfalto/plataforma atras do personagem
    const float streakY = surfaceY + 0.025f;
    const float streakZFront = z + 0.04f;
    const float streakZBack = z + 1.15f * scale * intensity;
    const float halfSpread = 0.17f * scale;
    const float halfWidth = 0.042f * scale;

    glBegin(GL_QUADS);
    for (int side = -1; side <= 1; side += 2) {
        const float sx = x + static_cast<float>(side) * halfSpread;
        glColor4f(0.86f, 0.82f, 0.74f, 0.26f * intensity);
        glVertex3f(sx - halfWidth, streakY, streakZFront);
        glVertex3f(sx + halfWidth, streakY, streakZFront);
        glColor4f(0.86f, 0.82f, 0.74f, 0.0f);
        glVertex3f(sx + halfWidth * 1.45f, streakY, streakZBack);
        glVertex3f(sx - halfWidth * 1.45f, streakY, streakZBack);
    }
    glEnd();

    // 2. Nuvens fofas de poeira cartoon que surgem, crescem e dissipam atras do deslize
    const int kPuffCount = 6;
    for (int i = 0; i < kPuffCount; ++i) {
        const float rawPhase = slideElapsed * 2.75f + static_cast<float>(i) / static_cast<float>(kPuffCount);
        const float phase = rawPhase - std::floor(rawPhase);
        const float sideSign = ((i % 2) == 0) ? -1.0f : 1.0f;
        const float puffX = x + sideSign * (0.14f + 0.24f * phase) * scale;
        const float puffY = surfaceY + (0.055f + 0.30f * phase) * scale;
        const float puffZ = z + (0.16f + 1.38f * phase) * scale;
        const float puffRadius = (0.055f + 0.115f * std::sin(phase * kPi)) * scale * intensity;
        const float puffAlpha = 0.50f * (1.0f - phase) * intensity;

        if (puffRadius > 0.01f && puffAlpha > 0.01f) {
            glColor4f(0.95f, 0.91f, 0.83f, puffAlpha);
            glPushMatrix();
                glTranslatef(puffX, puffY, puffZ);
                glScalef(1.15f, 0.82f, 1.15f);
                glutSolidSphere(static_cast<double>(puffRadius), 8, 6);
            glPopMatrix();
        }
    }

    glPopAttrib();
}

void Renderer::drawBoostLaunchEffect(
    float x,
    float y,
    float z,
    float timeSinceLaunch,
    float scale
) const {
    const float u = clamp(timeSinceLaunch / 0.48f, 0.0f, 1.0f);
    const float alpha = (1.0f - u) * 0.85f;
    if (alpha <= 0.02f) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    // 1. Anel de impulso expandindo abaixo do personagem no momento do lancamento
    const float ringRadius = (0.35f + u * 0.85f) * scale;
    const float ringY = (y - 0.12f > 0.05f) ? (y - 0.12f) : 0.05f;
    glLineWidth(2.6f);
    glColor4f(0.24f, 0.96f, 0.98f, alpha);
    glBegin(GL_LINE_LOOP);
    const int segs = 18;
    for (int i = 0; i < segs; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segs);
        glVertex3f(x + std::cos(a) * ringRadius, ringY, z + std::sin(a) * ringRadius);
    }
    glEnd();

    // 2. Linhas de movimento verticais + 5 estrelinhas douradas acompanhando a subida
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * (0.5f * kPi) + 0.35f;
        const float rx = x + std::cos(a) * 0.42f * scale;
        const float rz = z + std::sin(a) * 0.42f * scale;
        glColor4f(1.0f, 0.90f, 0.30f, alpha);
        glVertex3f(rx, y + 0.18f, rz);
        glColor4f(0.24f, 0.96f, 0.98f, 0.0f);
        glVertex3f(rx, y - 0.65f * scale, rz + 0.18f);
    }
    glEnd();

    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) * (2.0f * kPi / 5.0f) + u * 4.5f;
        const float dist = (0.28f + 0.55f * u) * scale;
        const float sx = x + std::cos(a) * dist;
        const float sy = y - 0.10f + 0.25f * std::sin(u * kPi);
        const float sz = z + std::sin(a) * dist;
        const float starS = 0.065f * (1.0f - u * 0.55f) * scale;
        glColor4f(1.0f, 0.88f, 0.24f, alpha);
        glPushMatrix();
            glTranslatef(sx, sy, sz);
            glRotatef(u * 240.0f, 0.0f, 1.0f, 0.0f);
            glScalef(starS, starS, starS * 0.5f);
            glutSolidOctahedron();
        glPopMatrix();
    }

    glPopAttrib();
}

void Renderer::drawLandingDustRing(
    float x,
    float surfaceY,
    float z,
    float impactTimer,
    float scale
) const {
    const float u = 1.0f - clamp(impactTimer / config::kLandingImpactAnimDuration, 0.0f, 1.0f);
    const float alpha = (1.0f - u) * 0.58f;
    if (alpha <= 0.02f) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    const int puffs = 6;
    for (int i = 0; i < puffs; ++i) {
        const float a = static_cast<float>(i) * (2.0f * kPi / static_cast<float>(puffs));
        const float r = (0.22f + 0.52f * u) * scale;
        const float px = x + std::cos(a) * r;
        const float py = surfaceY + 0.05f + 0.12f * u;
        const float pz = z + std::sin(a) * r;
        const float puffR = (0.08f + 0.06f * std::sin(u * kPi)) * scale;
        glColor4f(0.95f, 0.91f, 0.82f, alpha);
        glPushMatrix();
            glTranslatef(px, py, pz);
            glScalef(1.15f, 0.72f, 1.15f);
            glutSolidSphere(static_cast<double>(puffR), 8, 6);
        glPopMatrix();
    }

    glPopAttrib();
}

void Renderer::drawDizzyStars(float cx, float cy, float cz, float phase, float radius) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_POLYGON_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);

    const int kStarCount = 4;
    const int kPoints = 5;
    const float kOuterR = 0.085f;
    const float kInnerR = 0.036f;
    const float kHalfZ = 0.018f;

    for (int i = 0; i < kStarCount; ++i) {
        const float angle = phase + static_cast<float>(i) * (2.0f * kPi / static_cast<float>(kStarCount));
        const float sx = cx + std::cos(angle) * radius;
        const float sy = cy + 0.045f * std::sin(angle * 2.0f + phase);
        const float sz = cz + std::sin(angle) * radius;
        const float spin = phase * 95.0f + static_cast<float>(i) * 90.0f;

        glPushMatrix();
            glTranslatef(sx, sy, sz);
            glRotatef(spin, 0.0f, 1.0f, 0.0f);
            glRotatef(18.0f, 1.0f, 0.0f, 0.0f);

            // Estrela 3D de 5 pontas (frente e verso com centro luminoso e pontas douradas)
            for (int side = -1; side <= 1; side += 2) {
                const float apexZ = static_cast<float>(side) * kHalfZ;
                glBegin(GL_TRIANGLE_FAN);
                    glColor3f(1.00f, 0.98f, 0.72f);
                    glVertex3f(0.0f, 0.0f, apexZ);
                    for (int k = 0; k <= kPoints * 2; ++k) {
                        const float a = kPi * 0.5f + static_cast<float>(k) * (kPi / static_cast<float>(kPoints));
                        const float r = ((k % 2) == 0) ? kOuterR : kInnerR;
                        if ((k % 2) == 0) {
                            glColor3f(1.00f, 0.82f, 0.14f);
                        } else {
                            glColor3f(0.98f, 0.68f, 0.10f);
                        }
                        glVertex3f(std::cos(a) * r, std::sin(a) * r, 0.0f);
                    }
                glEnd();
            }
        glPopMatrix();
    }

    glPopAttrib();
}

namespace {

Vec3 rotateAxisAngleDeg(const Vec3& v, const Vec3& axis, float deg) {
    const float rad = deg * (kPi / 180.0f);
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    const Vec3 k = axis.normalized();
    const float kd = dot(k, v);
    const Vec3 cxv = cross(k, v);
    return Vec3(
        v.x * c + cxv.x * s + k.x * kd * (1.0f - c),
        v.y * c + cxv.y * s + k.y * kd * (1.0f - c),
        v.z * c + cxv.z * s + k.z * kd * (1.0f - c)
    );
}

} // namespace

Vec3 Renderer::computeIntroOwnerHandWorld(const OwnerRenderState& owner) const {
    const OwnerAvatar avatar = owner.avatar;
    const Vec3 pelvisPivot = assets_.ownerPartLocalPivot(avatar, OwnerPart::Pelvis);
    const Vec3 torsoPivot  = assets_.ownerPartLocalPivot(avatar, OwnerPart::Torso);
    const Vec3 upperPivot  = assets_.ownerPartLocalPivot(avatar, OwnerPart::UpperArmR);
    const Vec3 forePivot   = assets_.ownerPartLocalPivot(avatar, OwnerPart::ForearmR);
    const Vec3 handPivot   = assets_.ownerPartLocalPivot(avatar, OwnerPart::HandR);

    const float stride = std::sin(owner.animPhase);
    const float bobY = owner.grounded ? (0.05f * std::fabs(stride)) : 0.0f;
    const float aPoseComp = 14.0f;

    // Centro da palma da mao direita em coordenadas locais de HandR
    Vec3 p = handPivot + Vec3(0.015f, -0.048f, -0.012f);
    p = rotateAxisAngleDeg(p, Vec3(0.913545f, 0.406737f, 0.0f), owner.introRightElbowFlex);
    p = p + forePivot;
    p = rotateAxisAngleDeg(p, Vec3(0.0f, 0.0f, 1.0f), -aPoseComp);
    p = rotateAxisAngleDeg(p, Vec3(1.0f, 0.0f, 0.0f), owner.introRightArmPitch);
    p = rotateAxisAngleDeg(p, Vec3(0.0f, 0.0f, 1.0f), owner.introRightArmSpread);
    p = p + upperPivot + torsoPivot;
    p = rotateAxisAngleDeg(p, Vec3(1.0f, 0.0f, 0.0f), owner.introBendDegrees);
    p = p + Vec3(pelvisPivot.x, pelvisPivot.y, pelvisPivot.z);
    p = rotateAxisAngleDeg(p, Vec3(0.0f, 0.0f, 1.0f), owner.leanDegrees);

    return Vec3(owner.position.x + p.x, owner.position.y + bobY + p.y, owner.position.z + p.z);
}

Vec3 Renderer::computeIntroDogCollarWorld(const DogRenderState& dog) const {
    const DogBreed breed = dog.breed;
    const Vec3 neckPivot   = assets_.dogPartLocalPivot(breed, DogPart::Neck);
    const Vec3 collarPivot = assets_.dogPartLocalPivot(breed, DogPart::Collar);

    const float gallop = std::sin(dog.animPhase);
    const float bobY = dog.grounded ? (0.04f * std::fabs(gallop)) : 0.0f;
    const float neckPitchDeg = -3.5f * gallop;

    // Argola superior/traseira da coleira no pescoco do modelo 3D articulado
    Vec3 p = collarPivot + Vec3(0.0f, 0.036f, 0.022f);
    p = rotateAxisAngleDeg(p, Vec3(1.0f, 0.0f, 0.0f), neckPitchDeg);
    p = p + neckPivot;
    p = rotateAxisAngleDeg(p, Vec3(1.0f, 0.0f, 0.0f), dog.introPitchDegrees);
    p = rotateAxisAngleDeg(p, Vec3(0.0f, 1.0f, 0.0f), dog.yawDegrees);
    p = rotateAxisAngleDeg(p, Vec3(0.0f, 0.0f, 1.0f), dog.leanDegrees);

    return Vec3(dog.position.x + p.x, dog.position.y + bobY + p.y, dog.position.z + p.z);
}

void Renderer::drawIntroLeash(
    const Vec3& handPos,
    const Vec3& collarPos,
    const Vec3& collarColor
) const {
    const float d = (collarPos - handPos).length();
    const float tension = clamp((d - 1.25f) / 0.65f, 0.0f, 1.0f);
    const float sag = lerp(0.18f, 0.01f, tension);

    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glLineWidth(3.5f);

    glColor3f(
        clamp(collarColor.x * 0.90f + 0.12f, 0.0f, 1.0f),
        clamp(collarColor.y * 0.90f + 0.12f, 0.0f, 1.0f),
        clamp(collarColor.z * 0.90f + 0.12f, 0.0f, 1.0f)
    );
    glBegin(GL_LINE_STRIP);
    const int kSegments = 8;
    for (int i = 0; i <= kSegments; ++i) {
        const float s = static_cast<float>(i) / static_cast<float>(kSegments);
        Vec3 pt = lerp(handPos, collarPos, s);
        pt.y -= 4.0f * sag * s * (1.0f - s);
        glVertex3f(pt.x, pt.y, pt.z);
    }
    glEnd();

    glPushMatrix();
        glTranslatef(handPos.x, handPos.y, handPos.z);
        glutSolidSphere(0.038, 8, 6);
    glPopMatrix();

    glColor3f(0.98f, 0.82f, 0.24f);
    glPushMatrix();
        glTranslatef(collarPos.x, collarPos.y, collarPos.z);
        glutSolidSphere(0.032, 8, 6);
    glPopMatrix();

    glPopAttrib();
}

void Renderer::drawIntroStimulus(const IntroStimulusRenderState& stimulus) const {
    const Vec3& pos = stimulus.position;
    drawContactShadow(pos.x, pos.z, 0.14f, 0.14f, 0.0f);

    const float flapDeg = 38.0f * std::sin(stimulus.wingPhase);

    glPushMatrix();
        glTranslatef(pos.x, pos.y, pos.z);
        glRotatef(stimulus.yawDegrees, 0.0f, 1.0f, 0.0f);

        glScalef(kIntroButterflyVisualScale, kIntroButterflyVisualScale, kIntroButterflyVisualScale);

        // Corpo esguio da borboleta + antenas visiveis
        glColor3f(0.16f, 0.12f, 0.22f);
        drawBox(0.040f, 0.040f, 0.22f);
        glPushMatrix();
            glTranslatef(0.0f, 0.01f, -0.12f);
            glutSolidSphere(0.032, 8, 6);
        glPopMatrix();
        for (int side = -1; side <= 1; side += 2) {
            const float s = static_cast<float>(side);
            glPushMatrix();
                glTranslatef(s * 0.025f, 0.055f, -0.155f);
                glRotatef(-s * 18.0f, 0.0f, 0.0f, 1.0f);
                glRotatef(26.0f, 1.0f, 0.0f, 0.0f);
                drawBox(0.010f, 0.090f, 0.010f);
            glPopMatrix();
        }

        // Quatro asas articuladas com batimento rapido e pontas turquesa
        for (int side = -1; side <= 1; side += 2) {
            const float s = static_cast<float>(side);
            glPushMatrix();
                glTranslatef(s * 0.02f, 0.01f, -0.02f);
                glRotatef(s * flapDeg, 0.0f, 0.0f, 1.0f);

                glColor3f(0.98f, 0.72f, 0.16f);
                glPushMatrix();
                    glTranslatef(s * 0.10f, 0.0f, -0.04f);
                    drawBox(0.18f, 0.014f, 0.13f);
                glPopMatrix();

                glColor3f(0.18f, 0.88f, 0.86f);
                glPushMatrix();
                    glTranslatef(s * 0.16f, 0.008f, -0.05f);
                    drawBox(0.06f, 0.016f, 0.07f);
                glPopMatrix();

                glColor3f(0.96f, 0.84f, 0.28f);
                glPushMatrix();
                    glTranslatef(s * 0.075f, -0.004f, 0.06f);
                    drawBox(0.13f, 0.012f, 0.10f);
                glPopMatrix();
            glPopMatrix();
        }
    glPopMatrix();
}

void Renderer::drawDebugOverlay3D(const Game& game) const {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glLineWidth(1.5f);

    // 1. AABBs reais do cachorro (ciano) e da tutora (amarelo) nos dois modos
    drawWireframeAABB(game.dogBounds(), 0.10f, 0.95f, 0.95f);
    drawWireframeAABB(game.ownerBounds(), 1.00f, 0.85f, 0.15f);

    // 2. AABBs de obstaculos (cor por tipo), superficies transitaveis e biscoitos nao coletados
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
                case ObstacleType::WalkableVehicle:
                    drawWireframeAABB(obs.bounds, 0.30f, 0.76f, 1.00f);
                    break;
                case ObstacleType::HighWall:
                    drawWireframeAABB(obs.bounds, 1.00f, 0.16f, 0.42f);
                    break;
                default:
                    drawWireframeAABB(obs.bounds, 1.0f, 1.0f, 1.0f);
                    break;
            }
        }

        // 2b. Superficies transitaveis (plataformas em verde-limao; rampas em ciano + vetor normal amarelo)
        for (std::size_t s = 0; s < seg.surfaces.size(); ++s) {
            const WalkableSurface& surf = seg.surfaces[s];
            if (!surf.active) {
                continue;
            }
            const float yB = surf.startHeight + 0.03f;
            const float yF = surf.endHeight + 0.03f;
            if (surf.type == SurfaceType::Ramp) {
                glColor3f(0.18f, 0.96f, 0.96f);
            } else {
                glColor3f(0.36f, 1.00f, 0.36f);
            }
            glBegin(GL_LINE_LOOP);
                glVertex3f(surf.minX, yB, surf.zBack);
                glVertex3f(surf.maxX, yB, surf.zBack);
                glVertex3f(surf.maxX, yF, surf.zFront);
                glVertex3f(surf.minX, yF, surf.zFront);
            glEnd();

            // Vetor normal e linha central para rampas inclinadas
            if (surf.type == SurfaceType::Ramp) {
                const float midX = 0.5f * (surf.minX + surf.maxX);
                const float midZ = 0.5f * (surf.zFront + surf.zBack);
                const float midY = 0.5f * (surf.startHeight + surf.endHeight) + 0.03f;
                glColor3f(1.0f, 0.92f, 0.20f);
                glBegin(GL_LINES);
                    glVertex3f(midX, midY, midZ);
                    glVertex3f(
                        midX + surf.normal.x * 0.85f,
                        midY + surf.normal.y * 0.85f,
                        midZ + surf.normal.z * 0.85f
                    );
                glEnd();
            }
        }

        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            if (!seg.biscuits[b].collected) {
                drawWireframeAABB(seg.biscuits[b].bounds, 1.0f, 0.92f, 0.30f);
            }
        }

        // 2b2. Regiao ativa de trampolins (verde-limao) + curva balistica prevista + marcador de aterrissagem
        const float previewSpeed = (game.player().longitudinalSpeed() > 1.0f)
            ? game.player().longitudinalSpeed()
            : config::kPlayerInitialSpeed;
        for (std::size_t tIdx = 0; tIdx < seg.trampolines.size(); ++tIdx) {
            const Trampoline& tramp = seg.trampolines[tIdx];
            if (!tramp.active) {
                continue;
            }
            drawWireframeAABB(tramp.activePadBounds, 0.76f, 1.0f, 0.14f);

            const float launchZ = tramp.position.z + tramp.length * 0.48f;
            const float launchY = tramp.padTopY();
            const float flightT = SurfaceSystem::computeDiscreteFlightTime(
                launchY, tramp.boostVelocity, config::kGravity, 0.0f
            );
            if (flightT > 0.1f) {
                glColor3f(1.0f, 0.86f, 0.18f);
                glBegin(GL_LINE_STRIP);
                const int samples = 20;
                for (int k = 0; k <= samples; ++k) {
                    const float st = flightT * static_cast<float>(k) / static_cast<float>(samples);
                    const float sy = SurfaceSystem::sampleBallisticHeight(launchY, tramp.boostVelocity, config::kGravity, st);
                    const float sz = launchZ - previewSpeed * st;
                    glVertex3f(tramp.position.x, (sy > 0.03f ? sy : 0.03f), sz);
                }
                glEnd();

                // Marcador da regiao estimada de aterrissagem
                const float landZ = launchZ - previewSpeed * flightT;
                glColor3f(0.24f, 1.0f, 0.76f);
                glBegin(GL_LINE_LOOP);
                    glVertex3f(tramp.position.x - 0.55f, 0.05f, landZ - 0.55f);
                    glVertex3f(tramp.position.x + 0.55f, 0.05f, landZ - 0.55f);
                    glVertex3f(tramp.position.x + 0.55f, 0.05f, landZ + 0.55f);
                    glVertex3f(tramp.position.x - 0.55f, 0.05f, landZ + 0.55f);
                glEnd();
            }
        }
    }

    // 2c. Marcador de ponto de contato nos pes do jogador e da IA
    const Vec3& pPos = game.player().position();
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_LINES);
        glVertex3f(pPos.x - 0.28f, pPos.y + 0.03f, pPos.z);
        glVertex3f(pPos.x + 0.28f, pPos.y + 0.03f, pPos.z);
        glVertex3f(pPos.x, pPos.y + 0.03f, pPos.z - 0.28f);
        glVertex3f(pPos.x, pPos.y + 0.03f, pPos.z + 0.28f);
    glEnd();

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

void Renderer::drawTexturedGroundQuad(
    float x0,
    float x1,
    float y,
    float zFront,
    float zBack,
    float u0,
    float u1,
    float vFront,
    float vBack
) const {
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glTexCoord2f(u0, vBack);  glVertex3f(x0, y, zBack);
        glTexCoord2f(u1, vBack);  glVertex3f(x1, y, zBack);
        glTexCoord2f(u1, vFront); glVertex3f(x1, y, zFront);
        glTexCoord2f(u0, vFront); glVertex3f(x0, y, zFront);
    glEnd();
}

// APRESENTACAO - O material controla a resposta da superficie a iluminacao.
// Variar brilho/especular diferencia objetos foscos e brilhantes, mesmo usando
// geometrias low-poly e o mesmo pipeline fixo de iluminacao.
void Renderer::applyMaterialStyle(MaterialKind kind) const {
    GLfloat spec[4] = {0.14f, 0.14f, 0.14f, 1.0f};
    GLfloat shininess = 14.0f;
    switch (kind) {
        case MaterialKind::MatteTerrain:
            spec[0] = 0.03f; spec[1] = 0.03f; spec[2] = 0.03f;
            shininess = 4.0f;
            break;
        case MaterialKind::Wood:
            spec[0] = 0.07f; spec[1] = 0.06f; spec[2] = 0.05f;
            shininess = 10.0f;
            break;
        case MaterialKind::Metal:
            spec[0] = 0.44f; spec[1] = 0.44f; spec[2] = 0.46f;
            shininess = 52.0f;
            break;
        case MaterialKind::Glossy:
            spec[0] = 0.62f; spec[1] = 0.56f; spec[2] = 0.40f;
            shininess = 68.0f;
            break;
        case MaterialKind::Default:
        default:
            spec[0] = 0.14f; spec[1] = 0.14f; spec[2] = 0.14f;
            shininess = 14.0f;
            break;
    }
    glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT, GL_SHININESS, shininess);
}

void Renderer::drawCardboardBoxObstacle(const Obstacle& obs) const {
    if (obs.destroyed) {
        return;
    }
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const Vec3 c = obs.bounds.center();

    drawContactShadow(c.x, c.z, w * 0.56f, d * 0.56f, obs.bounds.min.y);

    glPushMatrix();
        glTranslatef(c.x, obs.bounds.min.y, c.z);
        if (!assets_.drawExpansionProp(ExpansionPropMesh::CardboardBox, h)) {
            glColor3f(0.76f, 0.55f, 0.34f);
            glPushMatrix();
                glTranslatef(0.0f, h * 0.5f, 0.0f);
                drawBox(w, h, d);
            glPopMatrix();
            glColor3f(0.92f, 0.80f, 0.52f);
            glPushMatrix();
                glTranslatef(0.0f, h + 0.01f, 0.0f);
                drawBox(0.16f, 0.02f, d * 0.96f);
            glPopMatrix();
        }
    glPopMatrix();

    if (obs.hasHiddenBiscuit) {
        drawGroundRing(c.x, c.z, w * 0.56f, 0.98f, 0.80f, 0.24f, 0.42f, obs.bounds.min.y + 0.01f);
    }
}

void Renderer::drawInteractiveTrashBinObstacle(const Obstacle& obs) const {
    const float w = obs.bounds.max.x - obs.bounds.min.x;
    const float h = obs.bounds.max.y - obs.bounds.min.y;
    const float d = obs.bounds.max.z - obs.bounds.min.z;
    const Vec3 c = obs.bounds.center();

    drawContactShadow(c.x, c.z, w * 0.58f, d * 0.62f, obs.bounds.min.y);

    glPushMatrix();
        glTranslatef(c.x, obs.bounds.min.y, c.z);
        if (obs.destroyed) {
            // Lixeira derrubada para fora da faixa central pelo Modo Travessura
            glTranslatef(0.28f, 0.24f, -0.35f);
            glRotatef(78.0f, 0.0f, 0.0f, 1.0f);
            glRotatef(22.0f, 0.0f, 1.0f, 0.0f);
        }
        if (!assets_.drawExpansionProp(ExpansionPropMesh::InteractiveBin, h)) {
            glColor3f(0.24f, 0.62f, 0.68f);
            glPushMatrix();
                glTranslatef(0.0f, h * 0.44f, 0.0f);
                drawBox(w * 0.86f, h * 0.88f, d * 0.86f);
            glPopMatrix();
            glColor3f(0.28f, 0.34f, 0.40f);
            glPushMatrix();
                glTranslatef(0.0f, h * 0.93f, 0.0f);
                drawBox(w * 0.96f, h * 0.14f, d * 0.96f);
            glPopMatrix();
        }
    glPopMatrix();
}

void Renderer::drawPowerUpItem(const PowerUpItem& item, float animTime, float shadowY) const {
    const float phase = static_cast<float>(item.id % 13u) * 0.7f;
    const float bobY = 0.10f * std::sin(animTime * 4.2f + phase);
    const float rotY = std::fmod(animTime * 105.0f + phase * 35.0f, 360.0f);
    const float pulse = 0.5f + 0.5f * std::sin(animTime * 5.0f + phase);

    drawContactShadow(item.position.x, item.position.z, 0.38f, 0.38f, shadowY);

    float ringR = 0.20f;
    float ringG = 0.90f;
    float ringB = 0.96f;
    ExpansionPropMesh propMesh = ExpansionPropMesh::ProtectiveCollar;
    switch (item.type) {
        case PowerUpType::ProtectiveCollar:
            propMesh = ExpansionPropMesh::ProtectiveCollar;
            ringR = 0.18f; ringG = 0.90f; ringB = 0.98f;
            break;
        case PowerUpType::SuperJumpBoots:
            propMesh = ExpansionPropMesh::SuperJumpBoots;
            ringR = 0.20f; ringG = 0.90f; ringB = 0.52f;
            break;
        case PowerUpType::SuperScent:
            propMesh = ExpansionPropMesh::SuperScent;
            ringR = 1.00f; ringG = 0.80f; ringB = 0.20f;
            break;
        case PowerUpType::FavoriteToy:
            propMesh = ExpansionPropMesh::FavoriteToy;
            ringR = 1.00f; ringG = 0.36f; ringB = 0.58f;
            break;
    }

    // Pedestal luminoso no chao + segundo anel pulsante para leitura imediata a distancia
    drawGroundRing(item.position.x, item.position.z, 0.46f, ringR, ringG, ringB, 0.78f, shadowY + 0.01f);
    drawGroundRing(item.position.x, item.position.z, 0.46f + 0.14f * pulse, ringR, ringG, ringB, 0.42f * (1.0f - pulse), shadowY + 0.015f);

    // Feixe suave vertical destacando o power-up na pista
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    const int kBeamSlices = 12;
    const float beamR = 0.34f;
    const float beamBottom = shadowY + 0.02f;
    const float beamTop = item.position.y + 0.58f;
    glBegin(GL_QUAD_STRIP);
    for (int s = 0; s <= kBeamSlices; ++s) {
        const float a = 2.0f * kPi * static_cast<float>(s) / static_cast<float>(kBeamSlices);
        const float cx = item.position.x + std::cos(a) * beamR;
        const float cz = item.position.z + std::sin(a) * beamR;
        glColor4f(ringR, ringG, ringB, 0.22f);
        glVertex3f(cx, beamBottom, cz);
        glColor4f(ringR, ringG, ringB, 0.00f);
        glVertex3f(cx, beamTop, cz);
    }
    glEnd();
    glPopAttrib();

    applyMaterialStyle(MaterialKind::Glossy);
    glPushMatrix();
        glTranslatef(item.position.x, item.position.y + 0.08f + bobY, item.position.z);
        glRotatef(rotY, 0.0f, 1.0f, 0.0f);
        glColor3f(ringR, ringG, ringB);
        if (!assets_.drawExpansionProp(propMesh, 0.42f)) {
            const std::size_t listIdx = static_cast<std::size_t>(item.type);
            if (listIdx < powerUpLists_.size() && powerUpLists_[listIdx] != 0u) {
                glCallList(powerUpLists_[listIdx]);
            }
        }
    glPopMatrix();
    applyMaterialStyle(MaterialKind::Default);
    ++frameStats_.renderedObjects;
}

void Renderer::drawDynamicProp(const DynamicProp& prop, float animTime) const {
    if (prop.destroyed) {
        return;
    }
    const float w = prop.bounds.max.x - prop.bounds.min.x;
    const float h = prop.bounds.max.y - prop.bounds.min.y;
    const float d = prop.bounds.max.z - prop.bounds.min.z;

    switch (prop.type) {
        case DynamicPropType::LeafPile:
            glPushMatrix();
                glTranslatef(prop.position.x, prop.bounds.min.y, prop.position.z);
                glColor3f(0.86f, 0.54f, 0.18f);
                if (!assets_.drawExpansionProp(ExpansionPropMesh::LeafPile, h > 0.15f ? h : 0.40f)) {
                    glScalef(w * 0.55f, h * 0.9f, d * 0.55f);
                    glutSolidSphere(0.75, 10, 8);
                }
            glPopMatrix();
            break;

        case DynamicPropType::MudPuddle:
            drawGroundRing(
                prop.position.x, prop.position.z,
                w * 0.48f, 0.42f, 0.28f, 0.16f, 0.85f,
                prop.bounds.min.y + 0.015f
            );
            glPushMatrix();
                glTranslatef(prop.position.x, prop.bounds.min.y + 0.018f, prop.position.z);
                glColor3f(0.42f, 0.27f, 0.14f);
                if (!assets_.drawExpansionProp(ExpansionPropMesh::MudPuddle, 0.09f)) {
                    drawBox(w * 0.86f, 0.03f, d * 0.86f);
                }
            glPopMatrix();
            break;

        case DynamicPropType::WaterSprinkler: {
            drawContactShadow(prop.position.x, prop.position.z, 0.42f, 0.42f, prop.bounds.min.y);
            glPushMatrix();
                glTranslatef(prop.position.x, prop.bounds.min.y, prop.position.z);
                glColor3f(0.24f, 0.66f, 0.88f);
                if (!assets_.drawExpansionProp(ExpansionPropMesh::WaterSprinkler, 0.28f)) {
                    drawBox(0.38f, 0.14f, 0.38f);
                }
                if (prop.activeHazard) {
                    const float spin = std::fmod(animTime * 360.0f, 360.0f);
                    glRotatef(spin, 0.0f, 1.0f, 0.0f);
                    glColor3f(0.45f, 0.88f, 1.00f);
                    for (int arm = 0; arm < 4; ++arm) {
                        glPushMatrix();
                            glRotatef(static_cast<float>(arm) * 90.0f, 0.0f, 1.0f, 0.0f);
                            glTranslatef(0.48f, 0.55f, 0.0f);
                            drawBox(0.88f, 0.09f, 0.09f);
                        glPopMatrix();
                    }
                } else if (std::fabs(prop.openness - 0.5f) < 0.01f) {
                    const float pulse = 0.5f + 0.5f * std::sin(animTime * 8.0f);
                    glRotatef(std::fmod(animTime * 150.0f, 360.0f), 0.0f, 1.0f, 0.0f);
                    glColor3f(1.0f, 0.70f + 0.20f * pulse, 0.18f);
                    for (int arm = 0; arm < 4; ++arm) {
                        glPushMatrix();
                            glRotatef(static_cast<float>(arm) * 90.0f, 0.0f, 1.0f, 0.0f);
                            glTranslatef(0.26f, 0.28f, 0.0f);
                            drawBox(0.46f, 0.045f, 0.06f);
                        glPopMatrix();
                    }
                }
            glPopMatrix();
            if (prop.activeHazard) {
                drawGroundRing(prop.position.x, prop.position.z, 0.84f, 0.35f, 0.84f, 1.0f, 0.60f, prop.bounds.min.y + 0.02f);
            } else if (std::fabs(prop.openness - 0.5f) < 0.01f) {
                const float warningPulse = 0.5f + 0.5f * std::sin(animTime * 8.0f);
                drawGroundRing(prop.position.x, prop.position.z, 0.66f + 0.12f * warningPulse,
                               1.0f, 0.68f, 0.16f, 0.48f + 0.28f * warningPulse,
                               prop.bounds.min.y + 0.025f);
            }
            break;
        }

        case DynamicPropType::RollingBall:
            break;

        case DynamicPropType::TimedGate: {
            drawContactShadow(prop.position.x, prop.position.z, w * 0.52f, 0.25f, prop.bounds.min.y);
            glPushMatrix();
                const float opening = clamp(prop.openness, 0.0f, 1.0f);
                glTranslatef(prop.position.x, prop.bounds.min.y + opening * 1.44f, prop.position.z);
                glColor3f(prop.activeHazard ? 0.94f : 0.34f,
                          prop.activeHazard ? 0.30f : 0.78f, 0.30f);
                assets_.drawExpansionProp(ExpansionPropMesh::TimedGate, 1.44f);
            glPopMatrix();
            break;
        }
    }
}

void Renderer::drawParticles(const ParticleSystem& particles) const {
    const auto& pool = particles.particles();
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDepthMask(GL_FALSE);
    for (std::size_t i = 0; i < pool.size(); ++i) {
        const Particle& p = pool[i];
        if (!p.active || p.maxLife <= kEpsilon) {
            continue;
        }
        const float fade = clamp(p.life / p.maxLife, 0.0f, 1.0f);
        const float s = p.size * (0.45f + 0.55f * fade);
        glColor3f(p.color.x, p.color.y, p.color.z);
        glPushMatrix();
            glTranslatef(p.position.x, p.position.y, p.position.z);
            drawBox(s, s, s);
        glPopMatrix();
    }
    glPopAttrib();
}

} // namespace paw
