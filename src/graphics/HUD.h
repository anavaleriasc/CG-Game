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
    EndMenu,
    AudioMuteToggle,
    AudioVolumeDown,
    AudioVolumeUp
};

enum class HudAchievementIconKind {
    Generic,
    PawTracks,
    DogBone,
    JesterHat,
    Combo3x,
    FamiliarHeart,
    SpeechBubbleHeart,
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
        (void)screen;
        return false;
    }

    static bool usesMenuBackdropImage(MenuScreen screen) {
        (void)screen;
        return true;
    }

    static bool usesInitialMenuBackdropImage(MenuScreen screen) {
        return screen == MenuScreen::Main;
    }

    static void characterSelectPreviewSize(int& outWidth, int& outHeight) {
        outWidth = 300;
        outHeight = 260;
    }

    static HudRect mainMenuButtonRect(const HudRect& card, int index) {
        const float cx = (card.x0 + card.x1) * 0.5f;
        if (index == 0) {
            const float cardHeight = card.y1 - card.y0;
            const float buttonBottom = card.y0 + cardHeight * 0.70f;
            return HudRect(cx - 142.0f, buttonBottom, cx + 142.0f,
                           buttonBottom + 52.0f);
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

    static float skillBodyFontPixelHeight() { return 20.0f; }
    static float recordsSummaryFontPixelHeight() { return 24.0f; }

    static HudAchievementIconKind achievementIconKind(int index) {
        switch (index) {
            case 0: return HudAchievementIconKind::PawTracks;
            case 1: return HudAchievementIconKind::DogBone;
            case 2: return HudAchievementIconKind::JesterHat;
            case 3: return HudAchievementIconKind::Combo3x;
            case 4: return HudAchievementIconKind::FamiliarHeart;
            case 5: return HudAchievementIconKind::SpeechBubbleHeart;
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

    static HudRect audioControlBarRect(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight
    ) {
        const float w = static_cast<float>((viewportWidth > 0) ? viewportWidth : 1);
        const float h = static_cast<float>((viewportHeight > 0) ? viewportHeight : 1);
        const float barW = 148.0f;
        const float barH = 32.0f;

        if (snapshot.gameState == GameState::Menu) {
            const float margin = clamp(((w < h) ? w : h) * 0.035f, 16.0f, 32.0f);
            const float cardX1 = w - margin;
            const float cardY1 = h - margin;
            return HudRect(cardX1 - 18.0f - barW, cardY1 - 14.0f - barH,
                           cardX1 - 18.0f, cardY1 - 14.0f);
        }

        const bool endCutsceneStrip =
            snapshot.gameOverCaptureCutsceneActive && (snapshot.gameOverAnimTime < 1.75f);
        if (snapshot.gameState == GameState::IntroCutscene || endCutsceneStrip) {
            return HudRect(w - 14.0f - barW, h - 14.0f - barH, w - 14.0f, h - 14.0f);
        }

        return HudRect(w - 128.0f - barW, h - 14.0f - barH, w - 128.0f, h - 14.0f);
    }

    static HudRect audioMuteButtonRect(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight
    ) {
        const HudRect bar = audioControlBarRect(snapshot, viewportWidth, viewportHeight);
        return HudRect(bar.x0, bar.y0, bar.x0 + 84.0f, bar.y1);
    }

    static HudRect audioVolumeDownRect(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight
    ) {
        const HudRect bar = audioControlBarRect(snapshot, viewportWidth, viewportHeight);
        return HudRect(bar.x0 + 88.0f, bar.y0, bar.x0 + 116.0f, bar.y1);
    }

    static HudRect audioVolumeUpRect(
        const DebugHudSnapshot& snapshot,
        int viewportWidth,
        int viewportHeight
    ) {
        const HudRect bar = audioControlBarRect(snapshot, viewportWidth, viewportHeight);
        return HudRect(bar.x0 + 120.0f, bar.y0, bar.x1, bar.y1);
    }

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
    static void drawAudioControlWidget(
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
