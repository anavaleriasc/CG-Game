#pragma once

#include "core/GameState.h"

namespace paw {

struct HudRect {
    float x0;
    float y0;
    float x1;
    float y1;

    HudRect() : x0(0.0f), y0(0.0f), x1(0.0f), y1(0.0f) {}
    HudRect(float lx0, float ly0, float lx1, float ly1)
        : x0(lx0), y0(ly0), x1(lx1), y1(ly1) {}

    bool contains(float x, float y) const {
        return x >= x0 && x <= x1 && y >= y0 && y <= y1;
    }
};

enum class HudHitAction {
    None,
    MainPlay,
    MainInstructions,
    MainRecords,
    MainExit,
    ModeEscape,
    ModeRescue,
    DogPrev,
    DogNext,
    OwnerPrev,
    OwnerNext,
    DogConfirm,
    MenuBack,
    PauseResume,
    PauseRestart,
    PauseMenu,
    EndPlayAgain,
    EndMenu
};

class HUD {
public:
    HUD();

    // Renderiza Menu (com selecao de modos, selecao de cachorro e recordes), HUD especifico
    // do Modo Fuga ou Modo Resgate, Pausa, Game Over, Victory e painel tecnico (F3) em 2D.
    void render(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight,
        HudHitAction hoveredAction = HudHitAction::None
    ) const;

    // Hit-test exato (em coordenadas HUD com Y=0 na base) compartilhado com o layout desenhado.
    static HudHitAction hitTest(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight,
        float hudX,
        float hudY
    );

    // Retangulo exato (em pixels de janela) das vitrines 3D na tela MenuScreen::DogSelect
    static void dogSelectPreviewRect(
        int viewportWidth,
        int viewportHeight,
        int& outX,
        int& outY,
        int& outW,
        int& outH
    );

    static void ownerSelectPreviewRect(
        int viewportWidth,
        int viewportHeight,
        int& outX,
        int& outY,
        int& outW,
        int& outH
    );

private:
    void drawMenuScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    ) const;
    void drawIntroCutsceneOverlay(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawEscapeGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawRescueGameplayOverlay(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawDebugPanel(const DebugHudSnapshot& snapshot, int width, int height) const;
    void drawPauseBanner(int width, int height, HudHitAction hoveredAction) const;
    void drawGameOverScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    ) const;
    void drawVictoryScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    ) const;

    static void drawPawIcon(float cx, float cy, float size, bool active);
    static void drawFilledRect(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawRectOutline(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawBitmapString(float x, float y, void* font, const char* text);
    static void drawCenteredBitmapString(const HudRect& rect, void* font, float baselineOffsetY, const char* text);
    static void drawUiButton(
        const HudRect& rect,
        void* font,
        const char* label,
        bool primary,
        bool hovered,
        bool emeraldTheme = false
    );
};

} // namespace paw
