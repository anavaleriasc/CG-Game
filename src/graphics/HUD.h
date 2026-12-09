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
    MainCharacters,
    MainInstructions,
    MainSkills,
    MainRecords,
    MainAchievements,
    MainExit,
    ExitConfirm,
    ExitCancel,
    MainQuickEscape,
    MainQuickRescue,
    InstrTab0,
    InstrTab1,
    InstrTab2,
    InstrReplayTutorial,
    IntroSkip,
    ModeEscape,
    ModeRescue,
    DogPrev,
    DogNext,
    OwnerPrev,
    OwnerNext,
    DogConfirm,
    MenuBack,
    PlayPause,
    PlayEscapeMischief,
    PlayRescueTreat,
    PlayRescueToy,
    PlayRescueCall,
    PlayRescueCapture,
    PlaySkipOnboarding,
    PauseResume,
    PauseRestart,
    PauseMenu,
    EndPlayAgain,
    EndMenu
};

class HUD {
public:
    HUD();
    void shutdown() const;

    // Renderiza Menu (principal, selecao de modos/personagens, instrucoes por abas,
    // recordes e conquistas), IntroCutscene, HUD minimalista de partida, Pausa,
    // Fim de Jogo, Vitoria e painel tecnico (F3) em 2D.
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
    static void drawMenuScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawExitConfirmation(int width, int height, HudHitAction hoveredAction);
    static void drawIntroCutsceneOverlay(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawEscapeGameplayOverlay(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawRescueGameplayOverlay(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawOnboardingOverlay(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawVulnerabilityAndPursuitWidget(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawDebugPanel(const DebugHudSnapshot& snapshot, int width, int height);
    static void drawPauseBanner(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawGameOverScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );
    static void drawVictoryScreen(
        const DebugHudSnapshot& snapshot,
        int width,
        int height,
        HudHitAction hoveredAction
    );

    static void drawPawIcon(float cx, float cy, float size, bool active);
    static void drawFilledRect(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawRectOutline(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    static void drawTrueTypeString(float x, float y, void* font, const char* text);
    static void drawCenteredTrueTypeString(const HudRect& rect, void* font, float baselineOffsetY, const char* text);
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
