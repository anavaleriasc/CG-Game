#pragma once

#include "core/GameState.h"

namespace paw {

class HUD {
public:
    HUD();

    // Renderiza Menu (com selecao de modos, selecao de cachorro e recordes), HUD especifico
    // do Modo Fuga ou Modo Resgate, Pausa, Game Over, Victory e painel tecnico (F3) em 2D.
    void render(const DebugHudSnapshot& snapshot, int viewportWidth, int viewportHeight) const;

    // Retangulo exato (em pixels de janela) da vitrine 3D na tela MenuScreen::DogSelect
    static void dogSelectPreviewRect(
        int viewportWidth,
        int viewportHeight,
        int& outX,
        int& outY,
        int& outW,
        int& outH
    );

private:
    void drawMenuScreen(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawEscapeGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawRescueGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawDebugPanel(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawPauseBanner(int width, int height) const;
    void drawGameOverScreen(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawVictoryScreen(const DebugHudSnapshot& snapshot, int width, int height) const;

    static void drawPawIcon(float cx, float cy, float size, bool active);
    static void drawFilledRect(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawRectOutline(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawBitmapString(float x, float y, void* font, const char* text);
};

} // namespace paw
