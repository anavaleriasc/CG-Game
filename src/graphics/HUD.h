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

enum class HudAchievementIconKind {
    Generic,
    PawTracks,
    DogBone,
    JesterHat,
    Combo3x,
    FamiliarHeart,
    ShiningToyChest,
    ThreeStars
};

enum class HudSkillIconKind {
    ProtectiveCollar,
    SuperJumpScent,
    Mischief,
    Combo,
    TreatAndToy,
    CallAndCapture
};

enum class HudStreetIllustrationKind {
    RampAndTruck,
    TrampolineAndWall,
    StreetHazards
};

class HUD {
public:
    HUD();
    void shutdown() const;

    static bool hasMenuBrandTitle(MenuScreen screen) {
        return screen != MenuScreen::Main &&
               screen != MenuScreen::Instructions;
    }

    static bool usesMenuBackdropImage(MenuScreen screen) {
        return screen == MenuScreen::Main;
    }

    static void characterSelectPreviewSize(int& outWidth, int& outHeight) {
        outWidth = 300;
        outHeight = 260;
    }

    static HudRect mainMenuButtonRect(const HudRect& card, int index) {
        const float cx = (card.x0 + card.x1) * 0.5f;
        if (index == 0) {
            return HudRect(cx - 142.0f, card.y1 - 260.0f, cx + 142.0f,
                           card.y1 - 200.0f);
        }
        if (index == 6) {
            return HudRect(cx - 78.0f, card.y0 + 24.0f, cx + 78.0f,
                           card.y0 + 66.0f);
        }
        const float btnW = 144.0f;
        const float gap = 12.0f;
        const float totalW = btnW * 5.0f + gap * 4.0f;
        const float startX = cx - totalW * 0.5f;
        const float bx0 = startX + static_cast<float>(index - 1) * (btnW + gap);
        return HudRect(bx0, card.y0 + 82.0f, bx0 + btnW, card.y0 + 130.0f);
    }

    static HudRect mainMenuStatsRect(const HudRect& card, bool achievementLine) {
        const HudRect playButton = mainMenuButtonRect(card, 0);
        const float y0 = playButton.y1 + (achievementLine ? 8.0f : 42.0f);
        return HudRect(card.x0 + 60.0f, y0, card.x1 - 60.0f, y0 + 28.0f);
    }

    static HudRect achievementCounterRect(const HudRect& card) {
        return HudRect(card.x0 + 40.0f, card.y1 - 86.0f,
                       card.x1 - 40.0f, card.y1 - 56.0f);
    }

    static float skillBodyFontPixelHeight() { return 20.0f; }
    static float recordsSummaryFontPixelHeight() { return 24.0f; }

    static HudAchievementIconKind achievementIconKind(int index) {
        switch (index) {
            case 0: return HudAchievementIconKind::PawTracks;
            case 1: return HudAchievementIconKind::DogBone;
            case 2: return HudAchievementIconKind::JesterHat;
            case 3: return HudAchievementIconKind::Combo3x;
            case 5: return HudAchievementIconKind::FamiliarHeart;
            case 6: return HudAchievementIconKind::ShiningToyChest;
            case 7: return HudAchievementIconKind::ThreeStars;
            default: return HudAchievementIconKind::Generic;
        }
    }

    static HudSkillIconKind skillIconKind(int index) {
        switch (index) {
            case 0: return HudSkillIconKind::ProtectiveCollar;
            case 1: return HudSkillIconKind::SuperJumpScent;
            case 2: return HudSkillIconKind::Mischief;
            case 3: return HudSkillIconKind::Combo;
            case 4: return HudSkillIconKind::TreatAndToy;
            default: return HudSkillIconKind::CallAndCapture;
        }
    }

    static HudStreetIllustrationKind streetIllustrationKind(int index) {
        switch (index) {
            case 0: return HudStreetIllustrationKind::RampAndTruck;
            case 1: return HudStreetIllustrationKind::TrampolineAndWall;
            default: return HudStreetIllustrationKind::StreetHazards;
        }
    }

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
