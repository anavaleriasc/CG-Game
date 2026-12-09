#include "TestFramework.h"

#include "assets/TrueTypeFont.h"
#include "core/Game.h"
#include "graphics/DogVisualTuning.h"
#include "graphics/HUD.h"

PAW_TEST(TrueTypeFont_LoadsBundledFontAndMeasuresUtf8Headlessly) {
    paw::TrueTypeFont font;
    PAW_EXPECT_TRUE(font.loadDefault());
    PAW_EXPECT_TRUE(font.isLoaded());
    PAW_EXPECT_TRUE(font.ascent() > 0.0f);
    PAW_EXPECT_TRUE(font.descent() < 0.0f);
    PAW_EXPECT_TRUE(font.lineHeight() > font.ascent());

    const float fullSize = font.measure("Pega Tot\xC3\xB3!", 48.0f);
    const float halfSize = font.measure("Pega Tot\xC3\xB3!", 24.0f);
    PAW_EXPECT_TRUE(fullSize > 0.0f);
    PAW_EXPECT_NEAR(halfSize, fullSize * 0.5f, 0.01f);
    PAW_EXPECT_TRUE(font.glyph(static_cast<std::uint32_t>('T')).advance > 0.0f);
}

PAW_TEST(TrueTypeFont_MissingFileKeepsSafeHeadlessFallbackMetrics) {
    paw::TrueTypeFont font;
    PAW_EXPECT_FALSE(font.loadFile("assets/fonts/does-not-exist.ttf"));
    PAW_EXPECT_FALSE(font.isLoaded());
    PAW_EXPECT_TRUE(font.lineHeight() > 0.0f);
    PAW_EXPECT_TRUE(font.measure("Fallback", 20.0f) > 0.0f);
    PAW_EXPECT_NEAR(font.measure("Fallback", 10.0f),
                    font.measure("Fallback", 20.0f) * 0.5f, 0.01f);
}

PAW_TEST(Game_MenuExitConfirmationAndSkillsPageFlow) {
    paw::Game game("", "", "");

    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);

    game.requestExitConfirmation();
    PAW_EXPECT_TRUE(game.exitConfirmationOpen());
    PAW_EXPECT_TRUE(game.hudSnapshot().exitConfirmationOpen);
    game.menuGoBack();
    PAW_EXPECT_FALSE(game.exitConfirmationOpen());

    game.requestExitConfirmation();
    PAW_EXPECT_TRUE(game.confirmExitConfirmation());
    PAW_EXPECT_FALSE(game.exitConfirmationOpen());
    PAW_EXPECT_FALSE(game.confirmExitConfirmation());

    game.openMenuScreen(paw::MenuScreen::Skills);
    PAW_EXPECT_EQ(game.hudSnapshot().menuScreen, paw::MenuScreen::Skills);
    game.menuGoBack();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
}

PAW_TEST(HUD_MenuBrandTitleIsAbsentOnlyFromImageBackedMainScreen) {
    PAW_EXPECT_FALSE(paw::HUD::hasMenuBrandTitle(paw::MenuScreen::Main));
    PAW_EXPECT_TRUE(
        paw::HUD::hasMenuBrandTitle(paw::MenuScreen::ModeSelect));
    PAW_EXPECT_TRUE(
        paw::HUD::hasMenuBrandTitle(paw::MenuScreen::CharacterSelect));
    PAW_EXPECT_FALSE(
        paw::HUD::hasMenuBrandTitle(paw::MenuScreen::Instructions));
    PAW_EXPECT_TRUE(paw::HUD::hasMenuBrandTitle(paw::MenuScreen::Skills));
    PAW_EXPECT_TRUE(paw::HUD::hasMenuBrandTitle(paw::MenuScreen::Records));
    PAW_EXPECT_TRUE(
        paw::HUD::hasMenuBrandTitle(paw::MenuScreen::Achievements));
}

PAW_TEST(HUD_MenuBackdropImageIsExclusiveToMainPage) {
    PAW_EXPECT_TRUE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::Main));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::ModeSelect));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::DogSelect));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::CharacterSelect));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::Instructions));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::Skills));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::Records));
    PAW_EXPECT_FALSE(
        paw::HUD::usesMenuBackdropImage(paw::MenuScreen::Achievements));
}

PAW_TEST(HUD_MainMenuStatsSitAboveRaisedPlayButtonAndStayCentered) {
    const paw::HudRect card(20.0f, 30.0f, 980.0f, 730.0f);
    const paw::HudRect playButton = paw::HUD::mainMenuButtonRect(card, 0);
    const paw::HudRect scoreStats = paw::HUD::mainMenuStatsRect(card, false);
    const paw::HudRect achievementStats =
        paw::HUD::mainMenuStatsRect(card, true);
    const float centerX = (card.x0 + card.x1) * 0.5f;

    PAW_EXPECT_NEAR((playButton.x0 + playButton.x1) * 0.5f, centerX, 1e-4f);
    PAW_EXPECT_NEAR((scoreStats.x0 + scoreStats.x1) * 0.5f, centerX, 1e-4f);
    PAW_EXPECT_NEAR((achievementStats.x0 + achievementStats.x1) * 0.5f,
                    centerX, 1e-4f);
    PAW_EXPECT_NEAR(playButton.y0, card.y1 - 260.0f, 1e-4f);
    PAW_EXPECT_TRUE(playButton.y0 > card.y1 - 304.0f);
    PAW_EXPECT_TRUE(achievementStats.y0 > playButton.y1);
    PAW_EXPECT_TRUE(scoreStats.y0 > achievementStats.y1);
}

PAW_TEST(HUD_AchievementCounterIsCenteredUnderBrandTitle) {
    const paw::HudRect card(20.0f, 30.0f, 980.0f, 730.0f);
    const paw::HudRect counter = paw::HUD::achievementCounterRect(card);
    PAW_EXPECT_NEAR((counter.x0 + counter.x1) * 0.5f,
                    (card.x0 + card.x1) * 0.5f, 1e-4f);
    PAW_EXPECT_TRUE(counter.y1 < card.y1 - 50.0f);
}

PAW_TEST(HUD_CharacterSelectPreviewCardsShareLargestSize) {
    int previewWidth = 0;
    int previewHeight = 0;
    paw::HUD::characterSelectPreviewSize(previewWidth, previewHeight);
    PAW_EXPECT_EQ(previewWidth, 300);
    PAW_EXPECT_EQ(previewHeight, 260);
}

PAW_TEST(Renderer_DogVisualTuningKeepsPoodleAndRefinesOtherBreeds) {
    const paw::DogVisualTuning poodle =
        paw::dogVisualTuning(paw::DogBreed::Poodle);
    PAW_EXPECT_NEAR(poodle.overallScale, 1.0f, 0.001f);
    PAW_EXPECT_NEAR(poodle.headWidthScale, 1.0f, 0.001f);
    PAW_EXPECT_NEAR(poodle.muzzleDepthScale, 1.0f, 0.001f);

    const paw::DogVisualTuning corgi =
        paw::dogVisualTuning(paw::DogBreed::Corgi);
    const paw::DogVisualTuning husky =
        paw::dogVisualTuning(paw::DogBreed::Husky);
    const paw::DogVisualTuning beagle =
        paw::dogVisualTuning(paw::DogBreed::Beagle);
    PAW_EXPECT_TRUE(corgi.headWidthScale < 1.0f);
    PAW_EXPECT_TRUE(corgi.muzzleDepthScale < 1.0f);
    PAW_EXPECT_TRUE(husky.headWidthScale < 1.0f);
    PAW_EXPECT_TRUE(husky.muzzleDepthScale < 1.0f);
    PAW_EXPECT_TRUE(beagle.overallScale < 1.0f);
    PAW_EXPECT_TRUE(beagle.headWidthScale < 1.0f);
    PAW_EXPECT_TRUE(beagle.muzzleDepthScale < 1.0f);
}

PAW_TEST(HUD_PageIconsAndFontSizesMatchRequestedSemantics) {
    PAW_EXPECT_EQ(
        paw::HUD::streetIllustrationKind(0),
        paw::HudStreetIllustrationKind::RampAndTruck);
    PAW_EXPECT_EQ(
        paw::HUD::streetIllustrationKind(1),
        paw::HudStreetIllustrationKind::TrampolineAndWall);
    PAW_EXPECT_EQ(
        paw::HUD::streetIllustrationKind(2),
        paw::HudStreetIllustrationKind::StreetHazards);

    PAW_EXPECT_EQ(paw::HUD::skillIconKind(0),
                  paw::HudSkillIconKind::ProtectiveCollar);
    PAW_EXPECT_EQ(paw::HUD::skillIconKind(1),
                  paw::HudSkillIconKind::SuperJumpScent);
    PAW_EXPECT_EQ(paw::HUD::skillIconKind(2),
                  paw::HudSkillIconKind::Mischief);
    PAW_EXPECT_EQ(paw::HUD::skillIconKind(3),
                  paw::HudSkillIconKind::Combo);
    PAW_EXPECT_EQ(paw::HUD::skillIconKind(4),
                  paw::HudSkillIconKind::TreatAndToy);
    PAW_EXPECT_EQ(paw::HUD::skillIconKind(5),
                  paw::HudSkillIconKind::CallAndCapture);

    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(0),
                  paw::HudAchievementIconKind::PawTracks);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(1),
                  paw::HudAchievementIconKind::DogBone);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(2),
                  paw::HudAchievementIconKind::JesterHat);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(3),
                  paw::HudAchievementIconKind::Combo3x);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(5),
                  paw::HudAchievementIconKind::FamiliarHeart);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(6),
                  paw::HudAchievementIconKind::ShiningToyChest);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(7),
                  paw::HudAchievementIconKind::ThreeStars);

    paw::TrueTypeFont font;
    PAW_EXPECT_TRUE(font.loadDefault());
    PAW_EXPECT_TRUE(
        font.measure("Descricao de habilidade", paw::HUD::skillBodyFontPixelHeight()) >
        font.measure("Descricao de habilidade", 17.0f));
    PAW_EXPECT_TRUE(
        paw::HUD::recordsSummaryFontPixelHeight() > 17.0f);
    PAW_EXPECT_TRUE(
        font.measure("Stats centralizados", paw::HUD::recordsSummaryFontPixelHeight()) >
        font.measure("Stats centralizados", 17.0f));
}

PAW_TEST(Game_ModeAndCharacterSelectionFlowPreservesSelectedDog) {
    paw::Game game("", "", "");
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_TRUE(game.setModeSelectedOption(1));
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);

    PAW_EXPECT_TRUE(game.selectDogBreed(paw::DogBreed::Beagle));
    game.confirmDogSelection(false);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Beagle);

    game.returnToMenu();
    game.openMenuScreen(paw::MenuScreen::CharacterSelect);
    PAW_EXPECT_TRUE(game.hudSnapshot().characterSelectFromMain);
    game.confirmDogSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
}
