#include "TestFramework.h"

#include "assets/TrueTypeFont.h"
#include "core/Game.h"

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
