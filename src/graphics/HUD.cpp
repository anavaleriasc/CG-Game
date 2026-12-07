#include "graphics/HUD.h"

#include <cstdio>

#include <GL/freeglut.h>

#include "core/GameConfig.h"
#include "math/MathTypes.h"

namespace paw {

namespace {

HudRect computeMenuCardRect(MenuScreen screen, int width, int height) {
    float cardW = 460.0f;
    float cardH = 360.0f;
    if (screen == MenuScreen::Instructions) {
        cardW = 736.0f;
        cardH = 568.0f;
    } else if (screen == MenuScreen::ModeSelect) {
        cardW = 620.0f;
        cardH = 376.0f;
    } else if (screen == MenuScreen::DogSelect) {
        cardW = 640.0f;
        cardH = 440.0f;
    } else if (screen == MenuScreen::Records) {
        cardW = 540.0f;
        cardH = 320.0f;
    }
    const float cx = static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    return HudRect(cx - cardW * 0.5f, cy - cardH * 0.5f, cx + cardW * 0.5f, cy + cardH * 0.5f);
}

HudRect mainMenuButtonRect(const HudRect& card, int index) {
    const float cx = (card.x0 + card.x1) * 0.5f;
    const float optY = card.y1 - 138.0f - static_cast<float>(index) * 44.0f;
    return HudRect(cx - 130.0f, optY - 12.0f, cx + 130.0f, optY + 22.0f);
}

HudRect modeSelectCardRect(const HudRect& card, int index) {
    const float boxTop = card.y1 - 120.0f - static_cast<float>(index) * 94.0f;
    return HudRect(card.x0 + 28.0f, boxTop - 78.0f, card.x1 - 28.0f, boxTop);
}

HudRect modeSelectBackRect(const HudRect& card) {
    return HudRect(card.x0 + 28.0f, card.y0 + 22.0f, card.x0 + 136.0f, card.y0 + 52.0f);
}

HudRect dogSelectPrevRect(int width, int height) {
    int pvX = 0;
    int pvY = 0;
    int pvW = 0;
    int pvH = 0;
    HUD::dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
    const float px0 = static_cast<float>(pvX);
    const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
    return HudRect(px0 - 52.0f, midY - 22.0f, px0 - 14.0f, midY + 22.0f);
}

HudRect dogSelectNextRect(int width, int height) {
    int pvX = 0;
    int pvY = 0;
    int pvW = 0;
    int pvH = 0;
    HUD::dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
    const float px1 = static_cast<float>(pvX + pvW);
    const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
    return HudRect(px1 + 14.0f, midY - 22.0f, px1 + 52.0f, midY + 22.0f);
}

HudRect dogSelectBackRect(const HudRect& card) {
    return HudRect(card.x0 + 28.0f, card.y0 + 42.0f, card.x0 + 138.0f, card.y0 + 74.0f);
}

HudRect dogSelectConfirmRect(const HudRect& card) {
    const float cx = (card.x0 + card.x1) * 0.5f;
    return HudRect(cx - 144.0f, card.y0 + 42.0f, cx + 156.0f, card.y0 + 74.0f);
}

HudRect subMenuBackButtonRect(const HudRect& card) {
    const float cx = (card.x0 + card.x1) * 0.5f;
    return HudRect(cx - 134.0f, card.y0 + 16.0f, cx + 134.0f, card.y0 + 46.0f);
}

HudRect pauseCardRect(int width, int height) {
    const float boxW = 440.0f;
    const float boxH = 120.0f;
    const float cx = static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    return HudRect(cx - boxW * 0.5f, cy - boxH * 0.5f, cx + boxW * 0.5f, cy + boxH * 0.5f);
}

HudRect pauseButtonRect(int width, int height, int index) {
    const float cx = static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    const float btnW = 126.0f;
    const float gap = 12.0f;
    const float totalW = btnW * 3.0f + gap * 2.0f;
    const float startX = cx - totalW * 0.5f;
    const float bx0 = startX + static_cast<float>(index) * (btnW + gap);
    return HudRect(bx0, cy - 42.0f, bx0 + btnW, cy - 10.0f);
}

bool isEndScreenCutsceneStrip(const DebugHudSnapshot& snapshot) {
    return snapshot.gameOverCaptureCutsceneActive && snapshot.gameOverAnimTime < 1.75f;
}

HudRect endScreenCardRect(const DebugHudSnapshot& snapshot, int width, int height) {
    const float boxW = (snapshot.gameState == GameState::Victory) ? 500.0f : 490.0f;
    const float boxH = (snapshot.gameState == GameState::Victory) ? 330.0f : 304.0f;
    const bool sideLayout = snapshot.gameOverCaptureCutsceneActive && (width >= 960);
    const float cx = sideLayout ? (42.0f + boxW * 0.5f) : (static_cast<float>(width) * 0.5f);
    const float cy = static_cast<float>(height) * 0.5f;
    return HudRect(cx - boxW * 0.5f, cy - boxH * 0.5f, cx + boxW * 0.5f, cy + boxH * 0.5f);
}

void endScreenActionRects(
    const DebugHudSnapshot& snapshot,
    int width,
    int height,
    HudRect& outPlayAgain,
    HudRect& outMenu
) {
    if (isEndScreenCutsceneStrip(snapshot)) {
        const float cxScreen = static_cast<float>(width) * 0.5f;
        outPlayAgain = HudRect(cxScreen - 218.0f, 22.0f, cxScreen - 8.0f, 54.0f);
        outMenu = HudRect(cxScreen + 8.0f, 22.0f, cxScreen + 218.0f, 54.0f);
        return;
    }

    const HudRect card = endScreenCardRect(snapshot, width, height);
    const float midX = (card.x0 + card.x1) * 0.5f;
    outPlayAgain = HudRect(card.x0 + 24.0f, card.y0 + 20.0f, midX - 7.0f, card.y0 + 54.0f);
    outMenu = HudRect(midX + 7.0f, card.y0 + 20.0f, card.x1 - 24.0f, card.y0 + 54.0f);
}

} // namespace

HUD::HUD() {}

HudHitAction HUD::hitTest(
    const DebugHudSnapshot& snapshot,
    int viewportWidth,
    int viewportHeight,
    float hudX,
    float hudY
) {
    if (viewportWidth <= 0 || viewportHeight <= 0) {
        return HudHitAction::None;
    }

    if (snapshot.gameState == GameState::Menu) {
        const HudRect card = computeMenuCardRect(snapshot.menuScreen, viewportWidth, viewportHeight);
        if (snapshot.menuScreen == MenuScreen::Main) {
            const HudHitAction actions[4] = {
                HudHitAction::MainPlay,
                HudHitAction::MainInstructions,
                HudHitAction::MainRecords,
                HudHitAction::MainExit
            };
            for (int i = 0; i < 4; ++i) {
                if (mainMenuButtonRect(card, i).contains(hudX, hudY)) {
                    return actions[i];
                }
            }
            return HudHitAction::None;
        }
        if (snapshot.menuScreen == MenuScreen::ModeSelect) {
            if (modeSelectCardRect(card, 0).contains(hudX, hudY)) {
                return HudHitAction::ModeEscape;
            }
            if (modeSelectCardRect(card, 1).contains(hudX, hudY)) {
                return HudHitAction::ModeRescue;
            }
            if (modeSelectBackRect(card).contains(hudX, hudY)) {
                return HudHitAction::MenuBack;
            }
            return HudHitAction::None;
        }
        if (snapshot.menuScreen == MenuScreen::DogSelect) {
            if (dogSelectPrevRect(viewportWidth, viewportHeight).contains(hudX, hudY)) {
                return HudHitAction::DogPrev;
            }
            if (dogSelectNextRect(viewportWidth, viewportHeight).contains(hudX, hudY)) {
                return HudHitAction::DogNext;
            }
            if (dogSelectConfirmRect(card).contains(hudX, hudY)) {
                return HudHitAction::DogConfirm;
            }
            if (dogSelectBackRect(card).contains(hudX, hudY)) {
                return HudHitAction::MenuBack;
            }
            return HudHitAction::None;
        }
        if (snapshot.menuScreen == MenuScreen::Instructions || snapshot.menuScreen == MenuScreen::Records) {
            if (subMenuBackButtonRect(card).contains(hudX, hudY)) {
                return HudHitAction::MenuBack;
            }
            return HudHitAction::None;
        }
        return HudHitAction::None;
    }

    if (snapshot.gameState == GameState::Paused) {
        if (pauseButtonRect(viewportWidth, viewportHeight, 0).contains(hudX, hudY)) {
            return HudHitAction::PauseResume;
        }
        if (pauseButtonRect(viewportWidth, viewportHeight, 1).contains(hudX, hudY)) {
            return HudHitAction::PauseRestart;
        }
        if (pauseButtonRect(viewportWidth, viewportHeight, 2).contains(hudX, hudY)) {
            return HudHitAction::PauseMenu;
        }
        return HudHitAction::None;
    }

    if (snapshot.gameState == GameState::GameOver || snapshot.gameState == GameState::Victory) {
        HudRect playAgainRect;
        HudRect menuRect;
        endScreenActionRects(snapshot, viewportWidth, viewportHeight, playAgainRect, menuRect);
        if (playAgainRect.contains(hudX, hudY)) {
            return HudHitAction::EndPlayAgain;
        }
        if (menuRect.contains(hudX, hudY)) {
            return HudHitAction::EndMenu;
        }
        return HudHitAction::None;
    }

    return HudHitAction::None;
}

void HUD::dogSelectPreviewRect(
    int viewportWidth,
    int viewportHeight,
    int& outX,
    int& outY,
    int& outW,
    int& outH
) {
    const float w = static_cast<float>(viewportWidth);
    const float h = static_cast<float>(viewportHeight);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float cardH = 440.0f;
    const float y1 = cy + cardH * 0.5f;

    const float previewW = 280.0f;
    const float previewH = 162.0f;
    const float px0 = cx - previewW * 0.5f;
    const float py1 = y1 - 124.0f;
    const float py0 = py1 - previewH;

    outX = static_cast<int>(px0);
    outY = static_cast<int>(py0);
    outW = static_cast<int>(previewW);
    outH = static_cast<int>(previewH);
}

void HUD::render(
    const DebugHudSnapshot& snapshot,
    int viewportWidth,
    int viewportHeight,
    HudHitAction hoveredAction
) const {
    if (viewportWidth <= 0 || viewportHeight <= 0) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(viewportWidth), 0.0, static_cast<double>(viewportHeight), -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    if (snapshot.gameState == GameState::Menu) {
        drawMenuScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
    } else {
        const bool cleanCaptureCutscene =
            snapshot.gameOverCaptureCutsceneActive &&
            (snapshot.gameState == GameState::GameOver || snapshot.gameState == GameState::Victory);
        if (!cleanCaptureCutscene) {
            if (snapshot.gameMode == GameMode::Rescue) {
                drawRescueGameplayOverlay(snapshot, viewportWidth, viewportHeight);
            } else {
                drawEscapeGameplayOverlay(snapshot, viewportWidth, viewportHeight);
            }
        }

        if (snapshot.gameState == GameState::Paused) {
            drawPauseBanner(viewportWidth, viewportHeight, hoveredAction);
        } else if (snapshot.gameState == GameState::GameOver) {
            drawGameOverScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
        } else if (snapshot.gameState == GameState::Victory) {
            drawVictoryScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
        }
    }

    if (snapshot.renderOptions.debugOverlay) {
        drawDebugPanel(snapshot, viewportWidth, viewportHeight);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glPopAttrib();
}

void HUD::drawMenuScreen(
    const DebugHudSnapshot& snapshot,
    int width,
    int height,
    HudHitAction hoveredAction
) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    // Fundo escurecido leve mantendo a vizinhanca 3D visivel ao fundo
    drawFilledRect(0.0f, 0.0f, w, h, 0.05f, 0.07f, 0.11f, 0.58f);

    const HudRect card = computeMenuCardRect(snapshot.menuScreen, width, height);
    const float x0 = card.x0;
    const float y0 = card.y0;
    const float x1 = card.x1;
    const float y1 = card.y1;
    const float cx = (x0 + x1) * 0.5f;

    drawFilledRect(x0, y0, x1, y1, 0.08f, 0.11f, 0.16f, 0.92f);
    drawRectOutline(x0, y0, x1, y1, 0.98f, 0.80f, 0.42f, 0.95f);

    glColor3f(1.0f, 0.88f, 0.46f);
    drawBitmapString(cx - 48.0f, y1 - 38.0f, GLUT_BITMAP_HELVETICA_18, "FUR AWAY");

    glColor3f(0.84f, 0.92f, 0.98f);
    drawBitmapString(cx - 166.0f, y1 - 60.0f, GLUT_BITMAP_HELVETICA_12, "Modo Fuga & Modo Resgate | Computacao Grafica - UFPI");

    char line[192];

    if (snapshot.menuScreen == MenuScreen::ModeSelect) {
        glColor3f(0.45f, 0.94f, 0.98f);
        drawBitmapString(cx - 88.0f, y1 - 96.0f, GLUT_BITMAP_HELVETICA_18, "SELECIONE O MODO");

        const char* titles[2] = {"MODO FUGA (Cachorro)", "MODO RESGATE (Tutora)"};
        const char* desc1[2] = {
            "Controle o cachorro selecionado e fuja da tutora pelo maior tempo possivel.",
            "Controle a tutora, atraia o cachorro com petiscos e capture-o antes que escape."
        };
        const char* desc2[2] = {
            "Objetivo: sobreviver, somar pontos, Modo Travessura [E/Esq] e bater o recorde.",
            "Objetivo: coletar petiscos, oferecer [E/Esq] (<=20m) e capturar [F/Dir]."
        };

        for (int i = 0; i < 2; ++i) {
            const HudRect box = modeSelectCardRect(card, i);
            const bool hovered = (i == 0 && hoveredAction == HudHitAction::ModeEscape) ||
                                 (i == 1 && hoveredAction == HudHitAction::ModeRescue);
            const bool sel = (snapshot.modeSelectedOption == i);

            if (sel) {
                drawFilledRect(box.x0, box.y0, box.x1, box.y1, hovered ? 0.98f : 0.94f, hovered ? 0.72f : 0.66f, 0.24f, 0.96f);
                drawRectOutline(box.x0, box.y0, box.x1, box.y1, 1.0f, 0.96f, 0.78f, 1.0f);
                glColor3f(0.08f, 0.10f, 0.14f);
            } else if (hovered) {
                drawFilledRect(box.x0, box.y0, box.x1, box.y1, 0.22f, 0.28f, 0.38f, 0.92f);
                drawRectOutline(box.x0, box.y0, box.x1, box.y1, 1.0f, 0.88f, 0.46f, 0.95f);
                glColor3f(0.98f, 0.96f, 0.90f);
            } else {
                drawFilledRect(box.x0, box.y0, box.x1, box.y1, 0.14f, 0.18f, 0.26f, 0.86f);
                drawRectOutline(box.x0, box.y0, box.x1, box.y1, 0.62f, 0.70f, 0.82f, 0.65f);
                glColor3f(0.94f, 0.96f, 0.98f);
            }

            std::snprintf(line, sizeof(line), "%s%s", sel ? "> " : "  ", titles[i]);
            drawBitmapString(box.x0 + 16.0f, box.y1 - 24.0f, GLUT_BITMAP_HELVETICA_18, line);
            drawBitmapString(box.x0 + 16.0f, box.y1 - 46.0f, GLUT_BITMAP_HELVETICA_12, desc1[i]);
            drawBitmapString(box.x0 + 16.0f, box.y1 - 64.0f, GLUT_BITMAP_HELVETICA_12, desc2[i]);
        }

        const HudRect backRect = modeSelectBackRect(card);
        drawUiButton(backRect, GLUT_BITMAP_HELVETICA_12, "< Voltar", false, hoveredAction == HudHitAction::MenuBack);

        glColor3f(0.84f, 0.90f, 0.96f);
        drawBitmapString(
            backRect.x1 + 16.0f,
            backRect.y0 + 10.0f,
            GLUT_BITMAP_HELVETICA_12,
            "[Clique / Enter] Escolher Cachorro   [Botao Dir / ESC] Voltar"
        );
        return;
    }

    if (snapshot.menuScreen == MenuScreen::DogSelect) {
        if (snapshot.gameMode == GameMode::Rescue) {
            glColor3f(0.40f, 0.96f, 0.66f);
            drawBitmapString(cx - 178.0f, y1 - 88.0f, GLUT_BITMAP_HELVETICA_18, "ESCOLHA O CACHORRO PARA RESGATAR");
            glColor3f(0.86f, 0.94f, 0.96f);
            drawBitmapString(cx - 188.0f, y1 - 108.0f, GLUT_BITMAP_HELVETICA_12, "Modo Resgate: voce controla a tutora e a DogAI controla este cachorro.");
        } else {
            glColor3f(0.45f, 0.94f, 0.98f);
            drawBitmapString(cx - 160.0f, y1 - 88.0f, GLUT_BITMAP_HELVETICA_18, "ESCOLHA SEU CACHORRO (MODO FUGA)");
            glColor3f(0.86f, 0.94f, 0.96f);
            drawBitmapString(cx - 166.0f, y1 - 108.0f, GLUT_BITMAP_HELVETICA_12, "Modo Fuga: voce controlara este cachorro na corrida pela vizinhanca.");
        }

        int pvX = 0;
        int pvY = 0;
        int pvW = 0;
        int pvH = 0;
        dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
        const float px0 = static_cast<float>(pvX);
        const float py0 = static_cast<float>(pvY);
        const float px1 = px0 + static_cast<float>(pvW);
        const float py1 = py0 + static_cast<float>(pvH);

        // Moldura da vitrine 3D (o proxy geometrico 3D e desenhado dentro pelo Renderer)
        drawFilledRect(px0, py0, px1, py1, 0.11f, 0.16f, 0.24f, 0.95f);
        drawRectOutline(px0, py0, px1, py1, 0.98f, 0.82f, 0.42f, 0.95f);

        const bool hasMultiple = (snapshot.selectableDogCount > 1);
        const HudRect prevRect = dogSelectPrevRect(width, height);
        const HudRect nextRect = dogSelectNextRect(width, height);
        const bool prevHover = (hoveredAction == HudHitAction::DogPrev);
        const bool nextHover = (hoveredAction == HudHitAction::DogNext);
        if (hasMultiple) {
            drawUiButton(prevRect, GLUT_BITMAP_HELVETICA_18, "<", false, prevHover);
            drawUiButton(nextRect, GLUT_BITMAP_HELVETICA_18, ">", false, nextHover);
        } else {
            drawFilledRect(prevRect.x0, prevRect.y0, prevRect.x1, prevRect.y1, 0.11f, 0.14f, 0.20f, prevHover ? 0.86f : 0.65f);
            drawRectOutline(prevRect.x0, prevRect.y0, prevRect.x1, prevRect.y1, 0.48f, 0.56f, 0.66f, prevHover ? 0.80f : 0.45f);
            glColor3f(0.56f, 0.64f, 0.74f);
            drawCenteredBitmapString(prevRect, GLUT_BITMAP_HELVETICA_18, -6.0f, "<");

            drawFilledRect(nextRect.x0, nextRect.y0, nextRect.x1, nextRect.y1, 0.11f, 0.14f, 0.20f, nextHover ? 0.86f : 0.65f);
            drawRectOutline(nextRect.x0, nextRect.y0, nextRect.x1, nextRect.y1, 0.48f, 0.56f, 0.66f, nextHover ? 0.80f : 0.45f);
            glColor3f(0.56f, 0.64f, 0.74f);
            drawCenteredBitmapString(nextRect, GLUT_BITMAP_HELVETICA_18, -6.0f, ">");
        }

        const char* dogName = (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Poodle";
        const int displayCount = (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount : 1;
        const int displayIndex = (snapshot.selectedDogIndex >= 0 && snapshot.selectedDogIndex < displayCount)
            ? (snapshot.selectedDogIndex + 1)
            : 1;

        std::snprintf(line, sizeof(line), "%s  (%d / %d)", dogName, displayIndex, displayCount);
        glColor3f(1.0f, 0.90f, 0.50f);
        drawBitmapString(cx - 64.0f, py0 - 26.0f, GLUT_BITMAP_HELVETICA_18, line);

        glColor3f(0.94f, 0.96f, 0.98f);
        drawBitmapString(x0 + 48.0f, py0 - 48.0f, GLUT_BITMAP_HELVETICA_12, snapshot.selectedDogDescription);

        if (displayCount <= 1) {
            glColor3f(0.74f, 0.86f, 0.96f);
            drawBitmapString(
                x0 + 48.0f,
                py0 - 68.0f,
                GLUT_BITMAP_HELVETICA_12,
                "Raca disponivel atualmente: Poodle | Selecao cosmetica (catalogo extensivel)."
            );
        } else {
            glColor3f(0.74f, 0.86f, 0.96f);
            drawBitmapString(
                x0 + 48.0f,
                py0 - 68.0f,
                GLUT_BITMAP_HELVETICA_12,
                "Selecao cosmetica: todas as racas preservam fisica e regras de gameplay."
            );
        }

        // Botoes clicaveis: Voltar + Iniciar Partida
        drawUiButton(
            dogSelectBackRect(card),
            GLUT_BITMAP_HELVETICA_12,
            "< Voltar",
            false,
            hoveredAction == HudHitAction::MenuBack
        );
        drawUiButton(
            dogSelectConfirmRect(card),
            GLUT_BITMAP_HELVETICA_18,
            "> INICIAR PARTIDA [Enter]",
            true,
            hoveredAction == HudHitAction::DogConfirm
        );

        glColor3f(0.84f, 0.90f, 0.96f);
        drawCenteredBitmapString(
            HudRect(x0, y0 + 8.0f, x1, y0 + 30.0f),
            GLUT_BITMAP_HELVETICA_12,
            -4.0f,
            "[Mouse / A-D] Alternar   [Clique / Enter] Iniciar   [Botao Dir / ESC] Voltar"
        );
        return;
    }

    if (snapshot.menuScreen == MenuScreen::Instructions) {
        float iy = y1 - 96.0f;
        const float ix = x0 + 26.0f;
        const float step = 18.0f;

        glColor3f(0.42f, 0.92f, 0.98f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "CONTROLES COMUNS (AMBOS OS MODOS):");
        iy -= step;
        glColor3f(0.94f, 0.96f, 0.98f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- [A/D] ou [Esq/Dir]: 3 faixas | [W/Cima/Espaco]: saltar | [S/Baixo]: agachar/deslizar (ou queda rapida no ar)");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- [Mouse]: navegar/clicar nos menus | Em partida: Clique Esq = [E] (Travessura/Petisco) e Clique Dir = [F] (Capturar)");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- [C]: alternar camera (3a Pessoa / Lateral / Longe-Alta) | [P/ESC]: pausa | [R]: reiniciar | [F3]: debug | [F4/F5]: pistas debug");
        iy -= step + 6.0f;

        glColor3f(0.98f, 0.88f, 0.42f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "GAMEPLAY VERTICAL (RAMPAS, PLATAFORMAS, TRAMPOLINS E MUROS):");
        iy -= step;
        glColor3f(0.94f, 0.96f, 0.98f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Rampas com setas sobem automaticamente ate tetos de caminhoes, vans e plataformas; trampolins azuis lancam voce sobre muros altos!");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Durante saltos impulsionados, voce pode trocar de faixa, coletar biscoitos no ar, pousar em caminhoes ou usar [S] (fast-fall).");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Atencao: colidir de frente em obstaculos altos/veiculos e Game Over; bater na lateral empurra de volta (tropeco leve)!");
        iy -= step + 6.0f;

        glColor3f(1.0f, 0.84f, 0.36f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "MODO FUGA (Voce = Cachorro | IA = Tutora):");
        iy -= step;
        glColor3f(0.94f, 0.96f, 0.98f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Colete biscoitos (chao, rampas e tetos) para pontos e energia; com 100%, use [E] ou [Clique Esq] (Travessura: +30% / 4s).");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Portoes turquesa (NARROW_PASSAGE): o cachorro passa pelo vao, a tutora precisa desviar!");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Derrota: obstaculo alto/parede solida, 2o tropeco leve em 5s ou captura pela tutora (mesma altura e faixa).");
        iy -= step + 6.0f;

        glColor3f(0.38f, 0.96f, 0.62f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "MODO RESGATE (Voce = Tutora | IA = Cachorro):");
        iy -= step;
        glColor3f(0.94f, 0.96f, 0.98f);
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Colete petiscos (ate 5). Use [E] ou [Clique Esq] a <= 20m para atrair (-35% vel / 2s, inclusive em plataformas).");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Quando aparecer 'F OU CLIQUE DIR PARA CAPTURAR!', use [F] ou [Clique Dir] alinhada e sem obstaculo no caminho!");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Portoes turquesa sao exclusivos do cachorro (colisao grave para a tutora, mesmo deslizando!).");
        iy -= step;
        drawBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12, "- Derrota: obstaculo grave, 2o tropeco leve em 5s ou cachorro escapar alem de 40m.");

        drawUiButton(
            subMenuBackButtonRect(card),
            GLUT_BITMAP_HELVETICA_12,
            "Voltar ao Menu [Enter / ESC]",
            false,
            hoveredAction == HudHitAction::MenuBack
        );
        return;
    }

    if (snapshot.menuScreen == MenuScreen::Records) {
        glColor3f(0.45f, 0.94f, 0.98f);
        drawBitmapString(cx - 96.0f, y1 - 102.0f, GLUT_BITMAP_HELVETICA_18, "RECORDES LOCAIS");

        // Card Modo Fuga
        drawFilledRect(x0 + 36.0f, y1 - 182.0f, x1 - 36.0f, y1 - 122.0f, 0.14f, 0.18f, 0.26f, 0.90f);
        drawRectOutline(x0 + 36.0f, y1 - 182.0f, x1 - 36.0f, y1 - 122.0f, 0.98f, 0.80f, 0.36f, 0.85f);
        glColor3f(1.0f, 0.86f, 0.44f);
        drawBitmapString(x0 + 52.0f, y1 - 144.0f, GLUT_BITMAP_HELVETICA_12, "MODO FUGA (Maior Pontuacao - highscore.dat)");
        std::snprintf(line, sizeof(line), "%d pontos", snapshot.highScore);
        glColor3f(0.96f, 0.98f, 1.0f);
        drawBitmapString(x0 + 52.0f, y1 - 168.0f, GLUT_BITMAP_HELVETICA_18, line);

        // Card Modo Resgate
        drawFilledRect(x0 + 36.0f, y1 - 256.0f, x1 - 36.0f, y1 - 196.0f, 0.14f, 0.18f, 0.26f, 0.90f);
        drawRectOutline(x0 + 36.0f, y1 - 256.0f, x1 - 36.0f, y1 - 196.0f, 0.36f, 0.94f, 0.62f, 0.85f);
        glColor3f(0.40f, 0.96f, 0.64f);
        drawBitmapString(x0 + 52.0f, y1 - 218.0f, GLUT_BITMAP_HELVETICA_12, "MODO RESGATE (Menor Tempo de Captura - rescue_record.dat)");
        if (snapshot.hasRescueRecord) {
            std::snprintf(line, sizeof(line), "%.2f segundos", static_cast<double>(snapshot.rescueBestTime));
        } else {
            std::snprintf(line, sizeof(line), "Sem recorde registrado ainda");
        }
        glColor3f(0.96f, 0.98f, 1.0f);
        drawBitmapString(x0 + 52.0f, y1 - 242.0f, GLUT_BITMAP_HELVETICA_18, line);

        drawUiButton(
            subMenuBackButtonRect(card),
            GLUT_BITMAP_HELVETICA_12,
            "Voltar ao Menu [Enter / ESC]",
            false,
            hoveredAction == HudHitAction::MenuBack
        );
        return;
    }

    // MenuScreen::Main (4 opcoes: Jogar, Instrucoes, Recordes, Sair)
    if (snapshot.hasRescueRecord) {
        std::snprintf(
            line, sizeof(line),
            "Fuga: %d pts  |  Resgate: %.2fs",
            snapshot.highScore,
            static_cast<double>(snapshot.rescueBestTime)
        );
    } else {
        std::snprintf(line, sizeof(line), "Recorde Fuga: %d pts  |  Resgate: --", snapshot.highScore);
    }
    glColor3f(0.98f, 0.84f, 0.46f);
    drawBitmapString(cx - 118.0f, y1 - 92.0f, GLUT_BITMAP_HELVETICA_12, line);

    const char* options[4] = {"Jogar", "Instrucoes", "Recordes", "Sair"};
    const HudHitAction mainActions[4] = {
        HudHitAction::MainPlay,
        HudHitAction::MainInstructions,
        HudHitAction::MainRecords,
        HudHitAction::MainExit
    };
    for (int i = 0; i < 4; ++i) {
        const HudRect btn = mainMenuButtonRect(card, i);
        const bool hovered = (hoveredAction == mainActions[i]);
        const bool selected = (snapshot.menuSelectedOption == i);

        if (selected) {
            drawFilledRect(btn.x0, btn.y0, btn.x1, btn.y1, hovered ? 1.0f : 0.95f, hovered ? 0.74f : 0.68f, 0.24f, 0.96f);
            drawRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, 1.0f, 0.96f, 0.78f, 1.0f);
            glColor3f(0.08f, 0.10f, 0.14f);
        } else if (hovered) {
            drawFilledRect(btn.x0, btn.y0, btn.x1, btn.y1, 0.22f, 0.28f, 0.38f, 0.92f);
            drawRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, 1.0f, 0.88f, 0.46f, 0.95f);
            glColor3f(0.98f, 0.96f, 0.90f);
        } else {
            drawFilledRect(btn.x0, btn.y0, btn.x1, btn.y1, 0.14f, 0.18f, 0.26f, 0.85f);
            drawRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, 0.62f, 0.70f, 0.82f, 0.65f);
            glColor3f(0.92f, 0.95f, 0.98f);
        }

        char label[48];
        std::snprintf(label, sizeof(label), "%s%s", selected ? "> " : "  ", options[i]);
        drawBitmapString(btn.x0 + 72.0f, btn.y0 + 12.0f, GLUT_BITMAP_HELVETICA_18, label);
    }

    glColor3f(0.76f, 0.82f, 0.90f);
    drawCenteredBitmapString(
        HudRect(x0, y0 + 10.0f, x1, y0 + 32.0f),
        GLUT_BITMAP_HELVETICA_12,
        -4.0f,
        "[Mouse / W-S] Navegar   [Clique / Enter] Confirmar   [ESC] Sair"
    );
}

void HUD::drawEscapeGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    // 1. Painel compacto de pontuacao/distancia/biscoitos (topo esquerdo)
    const float leftX = 14.0f;
    const float leftW = 236.0f;
    const float leftH = 98.0f;
    const float leftTop = h - 14.0f;
    const float leftBottom = leftTop - leftH;

    drawFilledRect(leftX, leftBottom, leftX + leftW, leftTop, 0.08f, 0.10f, 0.14f, 0.72f);
    drawRectOutline(leftX, leftBottom, leftX + leftW, leftTop, 0.95f, 0.78f, 0.45f, 0.80f);

    char line[160];
    float ty = leftTop - 22.0f;

    std::snprintf(line, sizeof(line), "PONTOS: %d", snapshot.score);
    glColor3f(1.0f, 0.90f, 0.54f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_18, line);
    ty -= 21.0f;

    std::snprintf(line, sizeof(line), "Recorde: %d", snapshot.highScore);
    glColor3f(0.84f, 0.92f, 1.0f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= 18.0f;

    std::snprintf(line, sizeof(line), "Distancia: %.0f m", static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.94f, 0.96f, 0.98f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= 18.0f;

    std::snprintf(line, sizeof(line), "Biscoitos: %d", snapshot.biscuitsCollected);
    glColor3f(0.98f, 0.84f, 0.46f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);

    if (snapshot.verticalDebugCourseEnabled || snapshot.trampolineDebugCourseEnabled) {
        const float badgeTop = leftBottom - 8.0f;
        const float badgeBottom = badgeTop - 22.0f;
        if (snapshot.trampolineDebugCourseEnabled) {
            drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.14f, 0.24f, 0.10f, 0.90f);
            drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.78f, 0.98f, 0.24f, 0.96f);
            glColor3f(0.88f, 1.0f, 0.42f);
            drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "[F5] PISTA TRAMPOLIM DEBUG ATIVA");
        } else {
            drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f, 0.30f, 0.88f);
            drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f, 0.98f, 0.95f);
            glColor3f(0.42f, 0.98f, 1.0f);
            drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "[F4] PISTA VERTICAL DEBUG ATIVA");
        }
    }

    // 2. Barra de energia do Modo Travessura (topo central)
    const float barPanelW = 290.0f;
    const float barPanelH = 60.0f;
    const float barPanelX = (w - barPanelW) * 0.5f;
    const float barPanelTop = h - 14.0f;
    const float barPanelBottom = barPanelTop - barPanelH;

    drawFilledRect(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop, 0.08f, 0.10f, 0.14f, 0.72f);
    if (snapshot.mischiefActive) {
        drawRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop, 0.20f, 0.95f, 0.95f, 0.95f);
    } else if (snapshot.mischiefReady) {
        drawRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop, 1.0f, 0.85f, 0.25f, 0.95f);
    } else {
        drawRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop, 0.75f, 0.80f, 0.88f, 0.65f);
    }

    if (snapshot.mischiefActive) {
        std::snprintf(
            line, sizeof(line),
            "MODO TRAVESSURA ATIVO! (%.1fs)",
            static_cast<double>(snapshot.mischiefTimeRemaining)
        );
        glColor3f(0.30f, 0.98f, 0.96f);
    } else if (snapshot.mischiefReady) {
        std::snprintf(line, sizeof(line), "TRAVESSURA 100%% - [E / Clique Esq]!");
        glColor3f(1.0f, 0.88f, 0.30f);
    } else {
        std::snprintf(
            line, sizeof(line),
            "Modo Travessura: %.0f / %.0f",
            static_cast<double>(snapshot.energy),
            static_cast<double>(snapshot.maxEnergy)
        );
        glColor3f(0.92f, 0.95f, 0.98f);
    }
    drawBitmapString(barPanelX + 12.0f, barPanelTop - 20.0f, GLUT_BITMAP_HELVETICA_12, line);

    const float barX0 = barPanelX + 12.0f;
    const float barX1 = barPanelX + barPanelW - 12.0f;
    const float barY0 = barPanelBottom + 11.0f;
    const float barY1 = barY0 + 16.0f;

    drawFilledRect(barX0, barY0, barX1, barY1, 0.16f, 0.18f, 0.24f, 0.92f);

    float fillRatio = 0.0f;
    if (snapshot.mischiefActive) {
        fillRatio = clamp(snapshot.mischiefTimeRemaining / config::kMischiefDuration, 0.0f, 1.0f);
    } else if (snapshot.maxEnergy > kEpsilon) {
        fillRatio = clamp(snapshot.energy / snapshot.maxEnergy, 0.0f, 1.0f);
    }

    const float fillX1 = barX0 + (barX1 - barX0) * fillRatio;
    if (fillRatio > 0.001f) {
        if (snapshot.mischiefActive) {
            drawFilledRect(barX0, barY0, fillX1, barY1, 0.18f, 0.86f, 0.92f, 0.95f);
        } else if (snapshot.mischiefReady) {
            drawFilledRect(barX0, barY0, fillX1, barY1, 0.98f, 0.78f, 0.18f, 0.95f);
        } else {
            drawFilledRect(barX0, barY0, fillX1, barY1, 0.92f, 0.62f, 0.22f, 0.92f);
        }
    }
    drawRectOutline(barX0, barY0, barX1, barY1, 0.90f, 0.92f, 0.96f, 0.80f);

    // 3. Feedback de tropeco ou recuperacao
    if (snapshot.playerRecovering) {
        const float alertW = 248.0f;
        const float alertX = (w - alertW) * 0.5f;
        const float alertTop = barPanelBottom - 6.0f;
        const float alertBottom = alertTop - 22.0f;
        drawFilledRect(alertX, alertBottom, alertX + alertW, alertTop, 0.68f, 0.18f, 0.14f, 0.86f);
        std::snprintf(
            line, sizeof(line),
            "TROPECO! -40%% vel (%.1fs)",
            static_cast<double>(snapshot.penaltyTimeRemaining)
        );
        glColor3f(1.0f, 0.94f, 0.88f);
        drawBitmapString(alertX + 42.0f, alertBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, line);
    } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
        const float toastW = 240.0f;
        const float toastX = (w - toastW) * 0.5f;
        const float toastTop = barPanelBottom - 6.0f;
        const float toastBottom = toastTop - 22.0f;
        drawFilledRect(toastX, toastBottom, toastX + toastW, toastTop, 0.14f, 0.52f, 0.30f, 0.84f);
        glColor3f(0.92f, 1.0f, 0.94f);
        drawBitmapString(toastX + 34.0f, toastBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "RECUPERADO! Tolerancia restaurada");
    }

    // 4. Indicador de vulnerabilidade e proximidade da tutora
    drawVulnerabilityAndPursuitWidget(snapshot, width, height);

    // 5. Rodape discreto
    const float hintH = 22.0f;
    drawFilledRect(0.0f, 0.0f, w, hintH, 0.06f, 0.08f, 0.12f, 0.58f);
    glColor3f(0.84f, 0.88f, 0.94f);
    std::snprintf(
        line, sizeof(line),
        "[A/D] Faixas  [W/Esp] Saltar  [S] Agachar/Queda  [E/Esq] Travessura  [C] Cam: %s  [F3] Debug  [F4/F5] Pistas  [P] Pausa",
        cameraModeName(snapshot.cameraMode)
    );
    drawBitmapString(12.0f, 6.0f, GLUT_BITMAP_HELVETICA_12, line);
}

void HUD::drawRescueGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    char line[160];

    // 1. Painel de tempo, distancia e recorde (topo esquerdo)
    const float leftX = 14.0f;
    const float leftW = 246.0f;
    const float leftH = 98.0f;
    const float leftTop = h - 14.0f;
    const float leftBottom = leftTop - leftH;

    drawFilledRect(leftX, leftBottom, leftX + leftW, leftTop, 0.08f, 0.10f, 0.14f, 0.74f);
    drawRectOutline(leftX, leftBottom, leftX + leftW, leftTop, 0.38f, 0.92f, 0.64f, 0.84f);

    float ty = leftTop - 22.0f;
    std::snprintf(line, sizeof(line), "TEMPO: %.1fs", static_cast<double>(snapshot.matchElapsedTime));
    glColor3f(0.48f, 0.98f, 0.72f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_18, line);
    ty -= 21.0f;

    if (snapshot.hasRescueRecord) {
        std::snprintf(line, sizeof(line), "Melhor Tempo: %.2fs", static_cast<double>(snapshot.rescueBestTime));
    } else {
        std::snprintf(line, sizeof(line), "Melhor Tempo: --");
    }
    glColor3f(0.84f, 0.92f, 1.0f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= 18.0f;

    std::snprintf(line, sizeof(line), "Distancia: %.0f m", static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.94f, 0.96f, 0.98f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= 18.0f;

    std::snprintf(
        line, sizeof(line),
        "Petiscos coletados: %d (usados: %d)",
        snapshot.treatsCollectedTotal,
        snapshot.treatsUsedTotal
    );
    glColor3f(0.98f, 0.84f, 0.46f);
    drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);

    if (snapshot.verticalDebugCourseEnabled || snapshot.trampolineDebugCourseEnabled) {
        const float badgeTop = leftBottom - 8.0f;
        const float badgeBottom = badgeTop - 22.0f;
        if (snapshot.trampolineDebugCourseEnabled) {
            drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.14f, 0.24f, 0.10f, 0.90f);
            drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.78f, 0.98f, 0.24f, 0.96f);
            glColor3f(0.88f, 1.0f, 0.42f);
            drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "[F5] PISTA TRAMPOLIM DEBUG ATIVA");
        } else {
            drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f, 0.30f, 0.88f);
            drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f, 0.98f, 0.95f);
            glColor3f(0.42f, 0.98f, 1.0f);
            drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "[F4] PISTA VERTICAL DEBUG ATIVA");
        }
    }

    // 2. Painel central de inventario de petiscos, cooldown e atracao
    const float midW = 316.0f;
    const float midH = 74.0f;
    const float midX = (w - midW) * 0.5f;
    const float midTop = h - 14.0f;
    const float midBottom = midTop - midH;

    drawFilledRect(midX, midBottom, midX + midW, midTop, 0.08f, 0.10f, 0.14f, 0.76f);
    if (snapshot.dogAttracted) {
        drawRectOutline(midX, midBottom, midX + midW, midTop, 1.0f, 0.86f, 0.24f, 0.96f);
    } else if (snapshot.treatInventory > 0 && snapshot.treatCooldownRemaining <= 0.0f && snapshot.dogWithinTreatRange) {
        drawRectOutline(midX, midBottom, midX + midW, midTop, 0.34f, 0.95f, 0.62f, 0.95f);
    } else {
        drawRectOutline(midX, midBottom, midX + midW, midTop, 0.74f, 0.80f, 0.88f, 0.68f);
    }

    if (snapshot.dogAttracted) {
        std::snprintf(
            line, sizeof(line),
            "CACHORRO ATRAIDO! -35%% vel (%.1fs)",
            static_cast<double>(snapshot.dogAiAttractedTimer)
        );
        glColor3f(1.0f, 0.88f, 0.30f);
    } else if (snapshot.treatCooldownRemaining > 0.0f) {
        std::snprintf(
            line, sizeof(line),
            "Petiscos: %d/%d | Recarga: %.1fs",
            snapshot.treatInventory,
            snapshot.treatMaxInventory,
            static_cast<double>(snapshot.treatCooldownRemaining)
        );
        glColor3f(0.96f, 0.74f, 0.44f);
    } else if (snapshot.treatInventory > 0 && snapshot.dogWithinTreatRange) {
        std::snprintf(
            line, sizeof(line),
            "Petiscos: %d/%d - [E/Esq] ATRAIR!",
            snapshot.treatInventory,
            snapshot.treatMaxInventory
        );
        glColor3f(0.42f, 0.98f, 0.68f);
    } else if (snapshot.treatInventory > 0) {
        std::snprintf(
            line, sizeof(line),
            "Petiscos: %d/%d (Fora do alcance > 20m)",
            snapshot.treatInventory,
            snapshot.treatMaxInventory
        );
        glColor3f(0.92f, 0.82f, 0.62f);
    } else {
        std::snprintf(
            line, sizeof(line),
            "Petiscos: 0/%d (Colete ossinhos na pista)",
            snapshot.treatMaxInventory
        );
        glColor3f(0.88f, 0.92f, 0.96f);
    }
    drawBitmapString(midX + 12.0f, midTop - 20.0f, GLUT_BITMAP_HELVETICA_12, line);

    // 5 slots visuais de petiscos
    const float slotStartX = midX + 12.0f;
    const float slotW = 48.0f;
    const float slotGap = 10.0f;
    const float slotY0 = midBottom + 24.0f;
    const float slotY1 = slotY0 + 14.0f;
    for (int i = 0; i < snapshot.treatMaxInventory; ++i) {
        const float sx0 = slotStartX + static_cast<float>(i) * (slotW + slotGap);
        const float sx1 = sx0 + slotW;
        if (i < snapshot.treatInventory) {
            drawFilledRect(sx0, slotY0, sx1, slotY1, 0.96f, 0.78f, 0.28f, 0.95f);
        } else {
            drawFilledRect(sx0, slotY0, sx1, slotY1, 0.16f, 0.19f, 0.25f, 0.90f);
        }
        drawRectOutline(sx0, slotY0, sx1, slotY1, 0.88f, 0.90f, 0.94f, 0.70f);
    }

    // Indicador de alcance dos petiscos (<= 20m)
    if (snapshot.dogWithinTreatRange) {
        glColor3f(0.48f, 0.96f, 0.68f);
        drawBitmapString(midX + 12.0f, midBottom + 8.0f, GLUT_BITMAP_HELVETICA_12, "Cachorro no alcance de petisco (<= 20m)");
    } else {
        glColor3f(0.98f, 0.62f, 0.42f);
        drawBitmapString(midX + 12.0f, midBottom + 8.0f, GLUT_BITMAP_HELVETICA_12, "Aproxime-se para <= 20m para oferecer petisco");
    }

    // 3. Banner de CAPTURA DISPONIVEL em destaque (ou feedback/tropeco/recuperacao)
    float bannerTop = midBottom - 8.0f;
    if (snapshot.canCaptureDog && snapshot.gameState == GameState::Playing) {
        const float capW = 396.0f;
        const float capX = (w - capW) * 0.5f;
        const float capBottom = bannerTop - 32.0f;
        drawFilledRect(capX, capBottom, capX + capW, bannerTop, 0.12f, 0.68f, 0.34f, 0.94f);
        drawRectOutline(capX, capBottom, capX + capW, bannerTop, 0.88f, 1.0f, 0.78f, 1.0f);
        glColor3f(1.0f, 0.98f, 0.84f);
        drawCenteredBitmapString(
            HudRect(capX, capBottom, capX + capW, bannerTop),
            GLUT_BITMAP_HELVETICA_18,
            -6.0f,
            "F OU CLIQUE DIR PARA CAPTURAR!"
        );
        bannerTop = capBottom - 6.0f;
    }

    if (snapshot.playerRecovering) {
        const float alertW = 260.0f;
        const float alertX = (w - alertW) * 0.5f;
        const float alertBottom = bannerTop - 22.0f;
        drawFilledRect(alertX, alertBottom, alertX + alertW, bannerTop, 0.68f, 0.18f, 0.14f, 0.88f);
        std::snprintf(
            line, sizeof(line),
            "TROPECO! -40%% vel (%.1fs)",
            static_cast<double>(snapshot.penaltyTimeRemaining)
        );
        glColor3f(1.0f, 0.94f, 0.88f);
        drawBitmapString(alertX + 48.0f, alertBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, line);
        bannerTop = alertBottom - 6.0f;
    } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
        const float toastW = 248.0f;
        const float toastX = (w - toastW) * 0.5f;
        const float toastBottom = bannerTop - 22.0f;
        drawFilledRect(toastX, toastBottom, toastX + toastW, bannerTop, 0.14f, 0.52f, 0.30f, 0.86f);
        glColor3f(0.92f, 1.0f, 0.94f);
        drawBitmapString(toastX + 34.0f, toastBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, "RECUPERADO! Tolerancia restaurada");
        bannerTop = toastBottom - 6.0f;
    }

    if (snapshot.rescueFeedbackTimer > 0.0f && snapshot.rescueFeedbackMessage[0] != '\0') {
        const float msgW = 360.0f;
        const float msgX = (w - msgW) * 0.5f;
        const float msgBottom = bannerTop - 22.0f;
        drawFilledRect(msgX, msgBottom, msgX + msgW, bannerTop, 0.10f, 0.14f, 0.22f, 0.86f);
        drawRectOutline(msgX, msgBottom, msgX + msgW, bannerTop, 0.96f, 0.82f, 0.36f, 0.85f);
        glColor3f(1.0f, 0.94f, 0.72f);
        drawBitmapString(msgX + 14.0f, msgBottom + 6.0f, GLUT_BITMAP_HELVETICA_12, snapshot.rescueFeedbackMessage);
    }

    // 4. Indicador de vulnerabilidade e distancia/alerta de fuga do cachorro (topo direito)
    drawVulnerabilityAndPursuitWidget(snapshot, width, height);

    // 5. Rodape discreto do Modo Resgate
    const float hintH = 22.0f;
    drawFilledRect(0.0f, 0.0f, w, hintH, 0.06f, 0.08f, 0.12f, 0.58f);
    glColor3f(0.84f, 0.88f, 0.94f);
    std::snprintf(
        line, sizeof(line),
        "[A/D] Faixas  [W/Esp] Saltar  [S] Deslizar  [E/Esq] Petisco  [F/Dir] Capturar  [C] Cam: %s  [F3] Debug  [F4/F5] Pistas",
        cameraModeName(snapshot.cameraMode)
    );
    drawBitmapString(12.0f, 6.0f, GLUT_BITMAP_HELVETICA_12, line);
}

void HUD::drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot& snapshot, int width, int height) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    const float panelW = 266.0f;
    const float panelH = 104.0f;
    const float x0 = w - panelW - 14.0f;
    const float top = h - 14.0f;
    const float y0 = top - panelH;

    const bool danger = (snapshot.gameMode == GameMode::Rescue)
        ? snapshot.dogEscapeDanger
        : snapshot.ownerDangerClose;

    drawFilledRect(x0, y0, x0 + panelW, top, 0.08f, 0.10f, 0.14f, 0.74f);
    if (danger || snapshot.playerVulnerable) {
        drawRectOutline(x0, y0, x0 + panelW, top, 0.98f, 0.36f, 0.24f, 0.95f);
    } else {
        drawRectOutline(x0, y0, x0 + panelW, top, 0.60f, 0.86f, 0.70f, 0.78f);
    }

    // Dois icones de pata (ambos acesos no normal; 1 desativado quando vulneravel)
    drawPawIcon(x0 + 26.0f, top - 24.0f, 9.0f, true);
    drawPawIcon(x0 + 56.0f, top - 24.0f, 9.0f, !snapshot.playerVulnerable);

    char line[128];
    if (snapshot.playerVulnerable) {
        std::snprintf(
            line, sizeof(line),
            "VULNERAVEL: %.1fs",
            static_cast<double>(snapshot.vulnerabilityTimeRemaining)
        );
        glColor3f(1.0f, 0.54f, 0.28f);
    } else {
        std::snprintf(line, sizeof(line), "Estavel (2/2 tolerancia)");
        glColor3f(0.56f, 0.95f, 0.68f);
    }
    drawBitmapString(x0 + 78.0f, top - 28.0f, GLUT_BITMAP_HELVETICA_12, line);

    // Barra regressiva dedicada a janela de vulnerabilidade (5s -> 0s)
    const float vBarX0 = x0 + 12.0f;
    const float vBarX1 = x0 + panelW - 12.0f;
    const float vBarY0 = top - 52.0f;
    const float vBarY1 = top - 42.0f;
    drawFilledRect(vBarX0, vBarY0, vBarX1, vBarY1, 0.16f, 0.18f, 0.24f, 0.90f);
    if (snapshot.playerVulnerable) {
        const float ratio = clamp(
            snapshot.vulnerabilityTimeRemaining / config::kVulnerabilityDuration,
            0.0f, 1.0f
        );
        drawFilledRect(vBarX0, vBarY0, vBarX0 + (vBarX1 - vBarX0) * ratio, vBarY1, 0.96f, 0.34f, 0.20f, 0.95f);
    } else {
        drawFilledRect(vBarX0, vBarY0, vBarX1, vBarY1, 0.28f, 0.76f, 0.46f, 0.72f);
    }
    drawRectOutline(vBarX0, vBarY0, vBarX1, vBarY1, 0.85f, 0.88f, 0.92f, 0.60f);

    // Indicador de perseguicao adaptado ao modo
    const float clampedDist = (snapshot.chaseDistance > 0.0f) ? snapshot.chaseDistance : 0.0f;
    const float pBarY0 = y0 + 10.0f;
    const float pBarY1 = y0 + 19.0f;
    drawFilledRect(vBarX0, pBarY0, vBarX1, pBarY1, 0.16f, 0.18f, 0.24f, 0.90f);

    if (snapshot.gameMode == GameMode::Rescue) {
        if (snapshot.dogEscapeDanger) {
            std::snprintf(
                line, sizeof(line),
                "FUGA IMINENTE! %.1f / %.0fm",
                static_cast<double>(clampedDist),
                static_cast<double>(snapshot.maxEscapeDistance)
            );
            glColor3f(1.0f, 0.32f, 0.26f);
        } else {
            std::snprintf(
                line, sizeof(line),
                "Cachorro: %.1f m (max %.0fm)",
                static_cast<double>(clampedDist),
                static_cast<double>(snapshot.maxEscapeDistance)
            );
            glColor3f(0.94f, 0.90f, 0.74f);
        }
        drawBitmapString(x0 + 12.0f, y0 + 26.0f, GLUT_BITMAP_HELVETICA_12, line);

        // Barra cresce conforme distancia se aproxima do limite de 40m
        const float escapeRatio = clamp(clampedDist / snapshot.maxEscapeDistance, 0.03f, 1.0f);
        if (snapshot.dogEscapeDanger) {
            drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * escapeRatio, pBarY1, 0.96f, 0.22f, 0.18f, 0.95f);
        } else if (clampedDist <= 5.0f) {
            drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * escapeRatio, pBarY1, 0.28f, 0.90f, 0.52f, 0.92f);
        } else {
            drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * escapeRatio, pBarY1, 0.92f, 0.70f, 0.30f, 0.85f);
        }
    } else {
        if (snapshot.ownerDangerClose) {
            std::snprintf(line, sizeof(line), "PERIGO! Tutora a %.1fm!", static_cast<double>(clampedDist));
            glColor3f(1.0f, 0.34f, 0.28f);
        } else {
            std::snprintf(line, sizeof(line), "Tutora: %.1f m atras", static_cast<double>(clampedDist));
            glColor3f(0.94f, 0.86f, 0.70f);
        }
        drawBitmapString(x0 + 12.0f, y0 + 26.0f, GLUT_BITMAP_HELVETICA_12, line);

        const float proximity = clamp(1.0f - (clampedDist / 16.0f), 0.05f, 1.0f);
        if (snapshot.ownerDangerClose) {
            drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * proximity, pBarY1, 0.96f, 0.22f, 0.18f, 0.95f);
        } else {
            drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * proximity, pBarY1, 0.92f, 0.70f, 0.30f, 0.85f);
        }
    }
    drawRectOutline(vBarX0, pBarY0, vBarX1, pBarY1, 0.85f, 0.88f, 0.92f, 0.55f);
}

void HUD::drawDebugPanel(const DebugHudSnapshot& snapshot, int width, int height) const {
    const float panelW = 508.0f;
    const float panelH = 446.0f;
    const float panelX = static_cast<float>(width) - panelW - 14.0f;
    const float panelTop = static_cast<float>(height) - 122.0f;
    const float panelBottom = panelTop - panelH;

    drawFilledRect(panelX, panelBottom, panelX + panelW, panelTop, 0.05f, 0.07f, 0.11f, 0.88f);
    drawRectOutline(panelX, panelBottom, panelX + panelW, panelTop, 0.40f, 0.86f, 0.94f, 0.88f);

    const float tx = panelX + 12.0f;
    float ty = panelTop - 18.0f;
    const float step = 16.0f;
    char line[224];

    glColor3f(0.45f, 0.92f, 1.0f);
    std::snprintf(
        line, sizeof(line),
        "Fur Away | %s | Controle: %s [F3]",
        gameModeName(snapshot.gameMode),
        characterTypeName(snapshot.controlledCharacter)
    );
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    const char* breedLabel = (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Poodle";
    std::snprintf(
        line, sizeof(line),
        "Cachorro: %s (%d/%d) | Asset: %s",
        breedLabel,
        snapshot.selectedDogIndex + 1,
        (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount : 1,
        snapshot.selectedDogModelPath
    );
    glColor3f(0.86f, 0.94f, 0.98f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Estado: %s | Cam: %s | FPS: %.1f | Dif: %.0f%%",
        gameStateName(snapshot.gameState),
        cameraModeName(snapshot.cameraMode),
        static_cast<double>(snapshot.fps),
        static_cast<double>(snapshot.difficultyFactor * 100.0f)
    );
    glColor3f(0.95f, 0.97f, 1.0f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    if (snapshot.gameMode == GameMode::Rescue) {
        std::snprintf(
            line, sizeof(line),
            "DogAI FSM: %s | Fx: %d->%d | Vel Dog: %.2f | Vel Tut: %.2f",
            dogStateName(snapshot.dogAiState),
            snapshot.dogAiLane,
            snapshot.dogAiTargetLane,
            static_cast<double>(snapshot.dogAiSpeed),
            static_cast<double>(snapshot.playerSpeed)
        );
        glColor3f(1.0f, 0.86f, 0.50f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Dist Long: %.2fm | Dist Lat: %.2fm | CapDisp:%s Bloq:%s",
            static_cast<double>(snapshot.chaseDistance),
            static_cast<double>(snapshot.lateralDistance),
            snapshot.canCaptureDog ? "SIM" : "NAO",
            snapshot.captureBlockedByObstacle ? "SIM" : "NAO"
        );
        glColor3f(0.86f, 0.98f, 0.82f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        if (snapshot.dogAiHasDetectedObstacle) {
            std::snprintf(
                line, sizeof(line),
                "Obstaculo DogAI: %s (%.2f m)",
                obstacleTypeName(snapshot.dogAiDetectedObstacleType),
                static_cast<double>(snapshot.dogAiDetectedObstacleDistance)
            );
        } else {
            std::snprintf(line, sizeof(line), "Obstaculo DogAI: Nenhum no horizonte");
        }
        glColor3f(0.98f, 0.72f, 0.56f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Esc:%.2fs Cd:%.2fs | Atra:%.2fs | RecDog:%.2fs",
            static_cast<double>(snapshot.dogAiEscapeTimer),
            static_cast<double>(snapshot.dogAiEscapeCooldown),
            static_cast<double>(snapshot.dogAiAttractedTimer),
            static_cast<double>(snapshot.dogAiRecoverTimer)
        );
        glColor3f(0.96f, 0.82f, 0.80f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Petiscos: %d/%d Cd:%.1fs | Vuln:%.2fs Pen:%.2fs",
            snapshot.treatInventory,
            snapshot.treatMaxInventory,
            static_cast<double>(snapshot.treatCooldownRemaining),
            static_cast<double>(snapshot.vulnerabilityTimeRemaining),
            static_cast<double>(snapshot.penaltyTimeRemaining)
        );
        glColor3f(0.96f, 0.90f, 0.70f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Tutora(P): X=%.2f Y=%.2f Z=%.2f | Fx:%d->%d Slide:%d",
            static_cast<double>(snapshot.playerPosition.x),
            static_cast<double>(snapshot.playerPosition.y),
            static_cast<double>(snapshot.playerPosition.z),
            snapshot.playerLane,
            snapshot.playerTargetLane,
            snapshot.playerDucking ? 1 : 0
        );
        glColor3f(0.90f, 0.96f, 1.0f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "DogAI Pos: X=%.2f Z=%.2f | Tempo: %.2fs",
            static_cast<double>(snapshot.dogAiPosition.x),
            static_cast<double>(snapshot.dogAiPosition.z),
            static_cast<double>(snapshot.matchElapsedTime)
        );
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;
    } else {
        std::snprintf(
            line, sizeof(line),
            "OwnerAI FSM: %s | Faixa: %d -> %d | Vel: %.2f m/s",
            ownerStateName(snapshot.ownerState),
            snapshot.ownerLane,
            snapshot.ownerTargetLane,
            static_cast<double>(snapshot.ownerSpeed)
        );
        glColor3f(1.0f, 0.86f, 0.50f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Dist Long: %.2f m | Dist Lat: %.2f m",
            static_cast<double>(snapshot.chaseDistance),
            static_cast<double>(snapshot.lateralDistance)
        );
        glColor3f(0.95f, 0.92f, 0.80f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        if (snapshot.ownerHasDetectedObstacle) {
            std::snprintf(
                line, sizeof(line),
                "Obstaculo IA: %s (%.2f m)",
                obstacleTypeName(snapshot.ownerDetectedObstacleType),
                static_cast<double>(snapshot.ownerDetectedObstacleDistance)
            );
        } else {
            std::snprintf(line, sizeof(line), "Obstaculo IA: Nenhum no horizonte");
        }
        glColor3f(0.98f, 0.72f, 0.56f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Recover IA: %.2fs | Vulnerab. Dog: %.2fs | Penal: %.2fs",
            static_cast<double>(snapshot.ownerRecoverTimer),
            static_cast<double>(snapshot.vulnerabilityTimeRemaining),
            static_cast<double>(snapshot.penaltyTimeRemaining)
        );
        glColor3f(0.96f, 0.80f, 0.80f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Cachorro: X=%.2f Y=%.2f Z=%.2f | Vel: %.2f | Fx:%d->%d",
            static_cast<double>(snapshot.playerPosition.x),
            static_cast<double>(snapshot.playerPosition.y),
            static_cast<double>(snapshot.playerPosition.z),
            static_cast<double>(snapshot.playerSpeed),
            snapshot.playerLane,
            snapshot.playerTargetLane
        );
        glColor3f(0.90f, 0.96f, 1.0f);
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;

        std::snprintf(
            line, sizeof(line),
            "Tutora Pos: X=%.2f Z=%.2f | Chao:%d Agach:%d",
            static_cast<double>(snapshot.ownerPosition.x),
            static_cast<double>(snapshot.ownerPosition.z),
            snapshot.playerGrounded ? 1 : 0,
            snapshot.playerDucking ? 1 : 0
        );
        drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
        ty -= step;
    }

    // Telemetria vertical e de trampolins/muros (Fases 3.3 e 3.4)
    std::snprintf(
        line, sizeof(line),
        "Vert(P): Y=%.2fm Vy=%.2f | %s (%s) | SupY=%.2fm",
        static_cast<double>(snapshot.playerPosition.y),
        static_cast<double>(snapshot.playerVerticalVelocity),
        verticalStateName(snapshot.playerGrounded, snapshot.playerVerticalVelocity, snapshot.playerJumpOrigin),
        jumpOriginName(snapshot.playerJumpOrigin),
        static_cast<double>(snapshot.playerSupportHeight)
    );
    glColor3f(0.48f, 0.96f, 0.98f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Salto: Y0=%.2fm Apex=%.2fm Imp=%.2f tVoo=%.2fs | Tramp:#%lu",
        static_cast<double>(snapshot.playerLaunchHeight),
        static_cast<double>(snapshot.playerPredictedApexY),
        static_cast<double>(snapshot.playerAppliedBoostImpulse),
        static_cast<double>(snapshot.playerTimeSinceLaunch),
        static_cast<unsigned long>(snapshot.playerLastTrampolineId)
    );
    glColor3f(0.86f, 1.0f, 0.44f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    if (snapshot.hasNearestWall) {
        std::snprintf(
            line, sizeof(line),
            "Sup(P): #%lu %s Incl=%.1f | Contato: %s | Muro: %.2fm",
            static_cast<unsigned long>(snapshot.playerSurfaceId),
            surfaceTypeName(snapshot.playerSurfaceType),
            static_cast<double>(snapshot.playerRampSlopeDegrees),
            contactTypeName(snapshot.playerLastContact),
            static_cast<double>(snapshot.nearestWallDistance)
        );
    } else {
        std::snprintf(
            line, sizeof(line),
            "Sup(P): #%lu %s Incl=%.1f | Contato: %s | Muro: --",
            static_cast<unsigned long>(snapshot.playerSurfaceId),
            surfaceTypeName(snapshot.playerSurfaceType),
            static_cast<double>(snapshot.playerRampSlopeDegrees),
            contactTypeName(snapshot.playerLastContact)
        );
    }
    glColor3f(0.68f, 0.96f, 0.80f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Vert(IA): Y=%.2fm Vy=%.2f | %s %s | |dY|=%.2fm",
        static_cast<double>(snapshot.aiHeight),
        static_cast<double>(snapshot.aiVerticalVelocity),
        snapshot.aiGrounded ? "GND" : "AIR",
        surfaceTypeName(snapshot.aiSurfaceType),
        static_cast<double>(snapshot.verticalSeparation)
    );
    glColor3f(0.98f, 0.88f, 0.62f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Estrut: Plat=%d Ramp=%d Tramp=%d Muro=%d | %s",
        snapshot.activePlatforms,
        snapshot.activeRamps,
        snapshot.activeTrampolines,
        snapshot.activeHighWalls,
        verticalPatternName(snapshot.activeVerticalPattern)
    );
    glColor3f(0.84f, 0.92f, 1.0f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Segs: %d (recicl: %d) | Obst: %d | Bisc: %d | Col: %d",
        snapshot.activeSegments,
        snapshot.recycledSegments,
        snapshot.activeObstacles,
        snapshot.activeBiscuits,
        snapshot.totalCollisions
    );
    glColor3f(0.84f, 0.96f, 0.84f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "Resultado: %s",
        (snapshot.gameState == GameState::Victory)
            ? "Vitoria (Cachorro Resgatado)"
            : gameOverReasonName(snapshot.gameOverReason)
    );
    glColor3f(1.0f, 0.68f, 0.62f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line),
        "[F1]Luz:%s [F2]Shd:%s [F4]Vert:%s [F5]Tramp:%s | ForaPool:%s",
        snapshot.renderOptions.lightingEnabled ? "ON" : "OFF",
        snapshot.renderOptions.smoothShading ? "SMOOTH" : "FLAT",
        snapshot.verticalDebugCourseEnabled ? "ON" : "OFF",
        snapshot.trampolineDebugCourseEnabled ? "ON" : "OFF",
        snapshot.ownerOutsideActiveWorld ? "SIM" : "NAO"
    );
    glColor3f(0.76f, 0.82f, 0.90f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, "3D: Lim=Tramp Rosa=Muro Ouro=Arco Cian=Dog/Rmp Azl=Veic Vrd=Plt");
}

void HUD::drawPauseBanner(int width, int height, HudHitAction hoveredAction) const {
    const HudRect card = pauseCardRect(width, height);
    const float cx = (card.x0 + card.x1) * 0.5f;
    const float cy = (card.y0 + card.y1) * 0.5f;

    drawFilledRect(card.x0, card.y0, card.x1, card.y1, 0.06f, 0.08f, 0.12f, 0.90f);
    drawRectOutline(card.x0, card.y0, card.x1, card.y1, 1.0f, 0.88f, 0.45f, 0.92f);

    glColor3f(1.0f, 0.90f, 0.50f);
    drawBitmapString(cx - 46.0f, cy + 24.0f, GLUT_BITMAP_HELVETICA_18, "PAUSADO");

    drawUiButton(
        pauseButtonRect(width, height, 0),
        GLUT_BITMAP_HELVETICA_12,
        "[P] Retomar",
        true,
        hoveredAction == HudHitAction::PauseResume
    );
    drawUiButton(
        pauseButtonRect(width, height, 1),
        GLUT_BITMAP_HELVETICA_12,
        "[R] Reiniciar",
        false,
        hoveredAction == HudHitAction::PauseRestart
    );
    drawUiButton(
        pauseButtonRect(width, height, 2),
        GLUT_BITMAP_HELVETICA_12,
        "[M] Menu",
        false,
        hoveredAction == HudHitAction::PauseMenu
    );
}

void HUD::drawGameOverScreen(
    const DebugHudSnapshot& snapshot,
    int width,
    int height,
    HudHitAction hoveredAction
) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    // Durante a cutscene de Game Over (captura no Modo Fuga ou tombo/fuga no Modo Resgate),
    // mantem a cena 3D livre por ~1.75s com faixa discreta e depois exibe o card na esquerda
    // para que o jogador continue vendo a animacao final na direita!
    if (isEndScreenCutsceneStrip(snapshot)) {
        const char* bannerText = "A TUTORA PEGOU O CACHORRO!";
        if (snapshot.gameMode == GameMode::Rescue) {
            bannerText = (snapshot.gameOverReason == GameOverReason::DogEscaped)
                ? "O CACHORRO FUGIU PARA LONGE!"
                : "TROPECO! O CACHORRO ESCAPOU!";
        }
        const float bannerW = 390.0f;
        const float bannerH = 44.0f;
        const float bx0 = (w - bannerW) * 0.5f;
        const float by1 = h - 20.0f;
        const float by0 = by1 - bannerH;
        const HudRect bannerRect(bx0, by0, bx0 + bannerW, by1);
        drawFilledRect(bannerRect.x0, bannerRect.y0, bannerRect.x1, bannerRect.y1, 0.08f, 0.10f, 0.15f, 0.86f);
        drawRectOutline(bannerRect.x0, bannerRect.y0, bannerRect.x1, bannerRect.y1, 0.98f, 0.54f, 0.34f, 0.96f);
        glColor3f(1.0f, 0.84f, 0.52f);
        drawCenteredBitmapString(bannerRect, GLUT_BITMAP_HELVETICA_18, -6.0f, bannerText);

        HudRect playAgainRect;
        HudRect menuRect;
        endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
        drawUiButton(
            playAgainRect,
            GLUT_BITMAP_HELVETICA_12,
            "[Enter/R] Jogar Novamente",
            true,
            hoveredAction == HudHitAction::EndPlayAgain
        );
        drawUiButton(
            menuRect,
            GLUT_BITMAP_HELVETICA_12,
            "[M/ESC] Voltar ao Menu",
            false,
            hoveredAction == HudHitAction::EndMenu
        );
        return;
    }

    const float fade = snapshot.gameOverCaptureCutsceneActive
        ? clamp((snapshot.gameOverAnimTime - 1.75f) / 0.35f, 0.0f, 1.0f)
        : 1.0f;
    const float backdropAlpha = snapshot.gameOverCaptureCutsceneActive
        ? (0.20f * fade)
        : 0.62f;

    drawFilledRect(0.0f, 0.0f, w, h, 0.04f, 0.05f, 0.08f, backdropAlpha);

    const HudRect card = endScreenCardRect(snapshot, width, height);
    const float x0 = card.x0;
    const float y0 = card.y0;
    const float x1 = card.x1;
    const float y1 = card.y1;
    const float cx = (x0 + x1) * 0.5f;

    drawFilledRect(x0, y0, x1, y1, 0.08f, 0.10f, 0.15f, 0.90f * fade);
    drawRectOutline(x0, y0, x1, y1, 0.96f, 0.36f, 0.28f, 0.95f * fade);

    glColor3f(1.0f, 0.44f, 0.34f);
    drawBitmapString(cx - 60.0f, y1 - 36.0f, GLUT_BITMAP_HELVETICA_18, "FIM DE JOGO");

    char line[160];
    const char* dogLabel = (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Poodle";
    std::snprintf(line, sizeof(line), "Fur Away | Modo: %s | Cachorro: %s", gameModeName(snapshot.gameMode), dogLabel);
    glColor3f(0.76f, 0.88f, 0.96f);
    drawBitmapString(x0 + 28.0f, y1 - 60.0f, GLUT_BITMAP_HELVETICA_12, line);

    std::snprintf(line, sizeof(line), "Motivo: %s", gameOverReasonName(snapshot.gameOverReason));
    glColor3f(1.0f, 0.84f, 0.68f);
    drawBitmapString(x0 + 28.0f, y1 - 80.0f, GLUT_BITMAP_HELVETICA_12, line);

    float sy = y1 - 114.0f;
    const float step = 24.0f;

    if (snapshot.gameMode == GameMode::Rescue) {
        std::snprintf(line, sizeof(line), "Tempo de corrida: %.2f s", static_cast<double>(snapshot.matchElapsedTime));
        glColor3f(1.0f, 0.92f, 0.56f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_18, line);
        sy -= step + 4.0f;

        std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m", static_cast<double>(snapshot.distanceTraveled));
        glColor3f(0.92f, 0.96f, 0.98f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
        sy -= step;

        std::snprintf(
            line, sizeof(line),
            "Petiscos coletados: %d  |  Utilizados: %d",
            snapshot.treatsCollectedTotal,
            snapshot.treatsUsedTotal
        );
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
        sy -= step;

        if (snapshot.hasRescueRecord) {
            std::snprintf(line, sizeof(line), "Melhor tempo de resgate: %.2f s", static_cast<double>(snapshot.rescueBestTime));
        } else {
            std::snprintf(line, sizeof(line), "Melhor tempo de resgate: sem recorde ainda");
        }
        glColor3f(0.82f, 0.92f, 1.0f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    } else {
        std::snprintf(line, sizeof(line), "Pontuacao final: %d", snapshot.score);
        glColor3f(1.0f, 0.92f, 0.56f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_18, line);
        sy -= step + 4.0f;

        std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m", static_cast<double>(snapshot.distanceTraveled));
        glColor3f(0.92f, 0.96f, 0.98f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
        sy -= step;

        std::snprintf(line, sizeof(line), "Biscoitos coletados: %d", snapshot.biscuitsCollected);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
        sy -= step;

        std::snprintf(line, sizeof(line), "Recorde: %d", snapshot.highScore);
        glColor3f(0.82f, 0.92f, 1.0f);
        drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);

        if (snapshot.isNewRecord) {
            glColor3f(0.32f, 0.98f, 0.58f);
            drawBitmapString(x0 + 188.0f, sy, GLUT_BITMAP_HELVETICA_18, "NOVO RECORDE!");
        }
    }

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawUiButton(
        playAgainRect,
        GLUT_BITMAP_HELVETICA_12,
        "[Enter/R] Jogar Novamente",
        true,
        hoveredAction == HudHitAction::EndPlayAgain
    );
    drawUiButton(
        menuRect,
        GLUT_BITMAP_HELVETICA_12,
        "[M/ESC] Voltar ao Menu",
        false,
        hoveredAction == HudHitAction::EndMenu
    );
}

void HUD::drawVictoryScreen(
    const DebugHudSnapshot& snapshot,
    int width,
    int height,
    HudHitAction hoveredAction
) const {
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    // Mesma apresentacao da cutscene 3D de captura no Modo Resgate: mostra a tutora pegando
    // o cachorro no colo em tela livre por ~1.75s e depois posiciona o card de vitoria a esquerda
    if (isEndScreenCutsceneStrip(snapshot)) {
        const float bannerW = 340.0f;
        const float bannerH = 44.0f;
        const float bx0 = (w - bannerW) * 0.5f;
        const float by1 = h - 20.0f;
        const float by0 = by1 - bannerH;
        drawFilledRect(bx0, by0, bx0 + bannerW, by1, 0.06f, 0.13f, 0.11f, 0.88f);
        drawRectOutline(bx0, by0, bx0 + bannerW, by1, 0.34f, 0.96f, 0.60f, 0.98f);
        glColor3f(0.44f, 1.0f, 0.68f);
        drawBitmapString(bx0 + 60.0f, by0 + 16.0f, GLUT_BITMAP_HELVETICA_18, "CACHORRO RESGATADO!");

        HudRect playAgainRect;
        HudRect menuRect;
        endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
        drawUiButton(
            playAgainRect,
            GLUT_BITMAP_HELVETICA_12,
            "[Enter/R] Jogar Novamente",
            true,
            hoveredAction == HudHitAction::EndPlayAgain,
            true
        );
        drawUiButton(
            menuRect,
            GLUT_BITMAP_HELVETICA_12,
            "[M/ESC] Voltar ao Menu",
            false,
            hoveredAction == HudHitAction::EndMenu,
            true
        );
        return;
    }

    const float fade = snapshot.gameOverCaptureCutsceneActive
        ? clamp((snapshot.gameOverAnimTime - 1.75f) / 0.35f, 0.0f, 1.0f)
        : 1.0f;
    const float backdropAlpha = snapshot.gameOverCaptureCutsceneActive
        ? (0.20f * fade)
        : 0.60f;

    drawFilledRect(0.0f, 0.0f, w, h, 0.04f, 0.08f, 0.07f, backdropAlpha);

    const HudRect card = endScreenCardRect(snapshot, width, height);
    const float x0 = card.x0;
    const float y0 = card.y0;
    const float x1 = card.x1;
    const float y1 = card.y1;
    const float cx = (x0 + x1) * 0.5f;

    drawFilledRect(x0, y0, x1, y1, 0.07f, 0.13f, 0.12f, 0.92f * fade);
    drawRectOutline(x0, y0, x1, y1, 0.34f, 0.96f, 0.60f, 0.98f * fade);

    glColor3f(0.40f, 0.98f, 0.64f);
    drawBitmapString(cx - 110.0f, y1 - 38.0f, GLUT_BITMAP_HELVETICA_18, "CACHORRO RESGATADO!");

    char line[160];
    const char* dogLabel = (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Poodle";
    std::snprintf(line, sizeof(line), "Fur Away | Modo Resgate concluido! Cachorro: %s", dogLabel);
    glColor3f(0.94f, 0.96f, 0.86f);
    drawBitmapString(cx - 178.0f, y1 - 62.0f, GLUT_BITMAP_HELVETICA_12, line);

    float sy = y1 - 98.0f;
    const float step = 24.0f;

    std::snprintf(line, sizeof(line), "Tempo total: %.2f segundos", static_cast<double>(snapshot.matchElapsedTime));
    glColor3f(1.0f, 0.92f, 0.52f);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_18, line);
    sy -= step + 4.0f;

    std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m", static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.92f, 0.96f, 0.98f);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Petiscos coletados: %d", snapshot.treatsCollectedTotal);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Petiscos utilizados: %d", snapshot.treatsUsedTotal);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Quantidade de colisoes: %d", snapshot.totalCollisions);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    if (snapshot.hasRescueRecord) {
        std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s", static_cast<double>(snapshot.rescueBestTime));
    } else {
        std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s", static_cast<double>(snapshot.matchElapsedTime));
    }
    glColor3f(0.82f, 0.94f, 1.0f);
    drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);

    if (snapshot.isNewRecord) {
        glColor3f(1.0f, 0.88f, 0.28f);
        drawBitmapString(x0 + 225.0f, sy, GLUT_BITMAP_HELVETICA_18, "NOVO RECORDE!");
    }

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawUiButton(
        playAgainRect,
        GLUT_BITMAP_HELVETICA_12,
        "[Enter/R] Jogar Novamente",
        true,
        hoveredAction == HudHitAction::EndPlayAgain,
        true
    );
    drawUiButton(
        menuRect,
        GLUT_BITMAP_HELVETICA_12,
        "[M/ESC] Voltar ao Menu",
        false,
        hoveredAction == HudHitAction::EndMenu,
        true
    );
}

void HUD::drawPawIcon(float cx, float cy, float size, bool active) {
    const float r = active ? 0.96f : 0.34f;
    const float g = active ? 0.56f : 0.36f;
    const float b = active ? 0.42f : 0.40f;
    const float a = active ? 0.95f : 0.55f;

    drawFilledRect(cx - size * 0.65f, cy - size * 0.55f, cx + size * 0.65f, cy + size * 0.25f, r, g, b, a);
    drawFilledRect(cx - size * 0.78f, cy + size * 0.35f, cx - size * 0.32f, cy + size * 0.82f, r, g, b, a);
    drawFilledRect(cx - size * 0.22f, cy + size * 0.50f, cx + size * 0.22f, cy + size * 0.98f, r, g, b, a);
    drawFilledRect(cx + size * 0.32f, cy + size * 0.35f, cx + size * 0.78f, cy + size * 0.82f, r, g, b, a);
}

void HUD::drawFilledRect(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
        glVertex2f(x0, y0);
        glVertex2f(x1, y0);
        glVertex2f(x1, y1);
        glVertex2f(x0, y1);
    glEnd();
    glDisable(GL_BLEND);
}

void HUD::drawRectOutline(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
        glVertex2f(x0, y0);
        glVertex2f(x1, y0);
        glVertex2f(x1, y1);
        glVertex2f(x0, y1);
    glEnd();
    glDisable(GL_BLEND);
}

void HUD::drawBitmapString(float x, float y, void* font, const char* text) {
    if (text == nullptr) {
        return;
    }
    glRasterPos2f(x, y);
    for (const char* p = text; *p != '\0'; ++p) {
        glutBitmapCharacter(font, static_cast<unsigned char>(*p));
    }
}

void HUD::drawCenteredBitmapString(const HudRect& rect, void* font, float baselineOffsetY, const char* text) {
    if (text == nullptr) {
        return;
    }
    const int pixelWidth = glutBitmapLength(font, reinterpret_cast<const unsigned char*>(text));
    const float cx = (rect.x0 + rect.x1) * 0.5f;
    const float cy = (rect.y0 + rect.y1) * 0.5f;
    drawBitmapString(cx - static_cast<float>(pixelWidth) * 0.5f, cy + baselineOffsetY, font, text);
}

void HUD::drawUiButton(
    const HudRect& rect,
    void* font,
    const char* label,
    bool primary,
    bool hovered,
    bool emeraldTheme
) {
    const float baselineOffsetY = (font == GLUT_BITMAP_HELVETICA_18) ? -6.0f : -4.0f;

    if (primary) {
        if (emeraldTheme) {
            if (hovered) {
                drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.26f, 0.86f, 0.52f, 0.98f);
                drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 0.92f, 1.0f, 0.90f, 1.0f);
            } else {
                drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.16f, 0.68f, 0.40f, 0.94f);
                drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 0.56f, 0.98f, 0.72f, 0.96f);
            }
            glColor3f(0.06f, 0.12f, 0.09f);
        } else {
            if (hovered) {
                drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 1.0f, 0.76f, 0.28f, 0.98f);
                drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 1.0f, 0.98f, 0.86f, 1.0f);
            } else {
                drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.94f, 0.66f, 0.22f, 0.94f);
                drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 1.0f, 0.96f, 0.78f, 1.0f);
            }
            glColor3f(0.08f, 0.10f, 0.14f);
        }
    } else if (hovered) {
        if (emeraldTheme) {
            drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.18f, 0.34f, 0.28f, 0.96f);
            drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 0.52f, 0.98f, 0.70f, 1.0f);
            glColor3f(0.96f, 1.0f, 0.92f);
        } else {
            drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.25f, 0.33f, 0.46f, 0.96f);
            drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 1.0f, 0.88f, 0.46f, 1.0f);
            glColor3f(1.0f, 0.96f, 0.84f);
        }
    } else {
        if (emeraldTheme) {
            drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.11f, 0.20f, 0.18f, 0.90f);
            drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 0.40f, 0.82f, 0.58f, 0.80f);
            glColor3f(0.92f, 0.98f, 0.90f);
        } else {
            drawFilledRect(rect.x0, rect.y0, rect.x1, rect.y1, 0.14f, 0.18f, 0.26f, 0.88f);
            drawRectOutline(rect.x0, rect.y0, rect.x1, rect.y1, 0.64f, 0.72f, 0.84f, 0.74f);
            glColor3f(0.94f, 0.96f, 0.98f);
        }
    }

    drawCenteredBitmapString(rect, font, baselineOffsetY, label);
}

} // namespace paw
