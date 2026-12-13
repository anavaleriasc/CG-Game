#include <cmath>
#include <vector>

#include "TestFramework.h"

#include "assets/ObjLoader.h"
#include "assets/TrueTypeFont.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "graphics/DogVisualTuning.h"
#include "graphics/HUD.h"
#include "graphics/RenderTuning.h"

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

PAW_TEST(HUD_MenuBrandTitleIsAbsentFromAllMenuPages) {
    const paw::MenuScreen screens[] = {
        paw::MenuScreen::Main,
        paw::MenuScreen::ModeSelect,
        paw::MenuScreen::DogSelect,
        paw::MenuScreen::CharacterSelect,
        paw::MenuScreen::Instructions,
        paw::MenuScreen::Skills,
        paw::MenuScreen::Records,
        paw::MenuScreen::Achievements
    };
    for (std::size_t i = 0; i < sizeof(screens) / sizeof(screens[0]); ++i) {
        PAW_EXPECT_FALSE(paw::HUD::hasMenuBrandTitle(screens[i]));
    }
}

PAW_TEST(HUD_MenuPagesUseTheirRequestedBackdropImage) {
    const paw::MenuScreen screens[] = {
        paw::MenuScreen::Main,
        paw::MenuScreen::ModeSelect,
        paw::MenuScreen::DogSelect,
        paw::MenuScreen::CharacterSelect,
        paw::MenuScreen::Instructions,
        paw::MenuScreen::Skills,
        paw::MenuScreen::Records,
        paw::MenuScreen::Achievements
    };
    for (std::size_t i = 0; i < sizeof(screens) / sizeof(screens[0]); ++i) {
        PAW_EXPECT_TRUE(paw::HUD::usesMenuBackdropImage(screens[i]));
        PAW_EXPECT_EQ(paw::HUD::usesInitialMenuBackdropImage(screens[i]),
                      screens[i] == paw::MenuScreen::Main);
    }
}

PAW_TEST(HUD_MainMenuKeepsPlayButtonCenteredWithoutStats) {
    const paw::HudRect card(20.0f, 30.0f, 980.0f, 730.0f);
    const paw::HudRect playButton = paw::HUD::mainMenuButtonRect(card, 0);
    const float centerX = (card.x0 + card.x1) * 0.5f;

    PAW_EXPECT_NEAR((playButton.x0 + playButton.x1) * 0.5f, centerX, 1e-4f);
    const float cardHeight = card.y1 - card.y0;
    PAW_EXPECT_NEAR(playButton.y0,
                    card.y0 + cardHeight * 0.70f, 1e-4f);
    PAW_EXPECT_NEAR(playButton.y1 - playButton.y0, 52.0f, 1e-4f);
    PAW_EXPECT_TRUE(playButton.y0 > card.y0 + cardHeight * 0.68f);
}

PAW_TEST(RendererTuning_IntroButterflyPreservesLelaScale) {
    PAW_EXPECT_NEAR(paw::kIntroButterflyVisualScale, 1.0f, 1e-4f);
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
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(4),
                  paw::HudAchievementIconKind::FamiliarHeart);
    PAW_EXPECT_EQ(paw::HUD::achievementIconKind(5),
                  paw::HudAchievementIconKind::SpeechBubbleHeart);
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

PAW_TEST(Game_NormalRunsVarySeedAndMenuSkipsTutorial) {
    paw::Game game;
    game.init(12345u);
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.startSelectedMode();
    PAW_EXPECT_FALSE(game.hudSnapshot().onboardingActive);
    const std::uint32_t firstSeed = game.world().seed();
    game.reset();
    PAW_EXPECT_TRUE(game.world().seed() != firstSeed);
    PAW_EXPECT_FALSE(game.hudSnapshot().onboardingActive);
    game.startGameWithSeed(12345u);
    PAW_EXPECT_EQ(game.world().seed(), 12345u);
    game.resetWithSeed(12345u);
    PAW_EXPECT_EQ(game.world().seed(), 12345u);
}

PAW_TEST(Renderer_SuperJumpBootsTuningFitsAllFourDogBreedsAndClearsOnExpiry) {
    const paw::DogBreed breeds[4] = {
        paw::DogBreed::Poodle,
        paw::DogBreed::Corgi,
        paw::DogBreed::Husky,
        paw::DogBreed::Beagle
    };
    const char* breedDirs[4] = {"poodle", "corgi", "husky", "beagle"};
    const char* legNames[4] = {
        "front_leg_left",
        "front_leg_right",
        "rear_leg_left",
        "rear_leg_right"
    };

    for (int b = 0; b < 4; ++b) {
        const paw::DogBootVisualTuning boot = paw::dogBootVisualTuning(breeds[b]);
        PAW_EXPECT_TRUE(boot.scale.x > 0.5f && boot.scale.x < 1.5f);
        PAW_EXPECT_TRUE(boot.scale.y > 0.5f && boot.scale.y < 1.5f);
        PAW_EXPECT_TRUE(boot.scale.z > 0.5f && boot.scale.z < 1.5f);

        for (int l = 0; l < 4; ++l) {
            const std::string path =
                std::string("assets/models/characters/") + breedDirs[b] + "/parts/" + legNames[l] + ".obj";
            paw::ObjMesh mesh;
            std::vector<paw::ObjMaterialGroup> groups;
            std::vector<paw::MtlMaterial> mats;
            std::string err;
            PAW_EXPECT_TRUE(paw::loadObjMeshWithMaterials(path, mesh, groups, mats, &err));
            PAW_EXPECT_TRUE(!mesh.empty());

            const float minY = mesh.boundsMin.y;
            const float oz = (l >= 2) ? boot.rearOffsetZ : boot.frontOffsetZ;
            const std::size_t vCount = mesh.vertexCount();
            for (std::size_t v = 0; v < vCount; ++v) {
                const float vx = mesh.positions[v * 3u + 0u];
                const float vy = mesh.positions[v * 3u + 1u];
                const float vz = mesh.positions[v * 3u + 2u];
                const float ly = (vy - minY - boot.offsetY) / boot.scale.y;
                const float lx = vx / boot.scale.x;
                const float lz = (vz - oz) / boot.scale.z;
                if (ly >= 0.0f && ly <= 0.048f) {
                    const float soleR2 = (lx / 0.052f) * (lx / 0.052f) +
                                         ((lz + 0.002f) / 0.068f) * ((lz + 0.002f) / 0.068f);
                    PAW_EXPECT_TRUE(soleR2 <= 1.0f);
                } else if (ly > 0.048f && ly <= 0.082f) {
                    const float shaftR2 = (lx / 0.050f) * (lx / 0.050f) +
                                          ((lz - 0.015f) / 0.052f) * ((lz - 0.015f) / 0.052f);
                    PAW_EXPECT_TRUE(shaftR2 <= 1.0f);
                }
            }
        }
    }

    // Ciclo de vida do Superpulo: desativado -> ativado -> expira apos 8s / limpa no reset
    paw::Game game("", "", "");
    game.init(20261215u);
    game.startGameWithSeed(paw::GameMode::Escape, 20261215u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_FALSE(game.dogRenderState().superJumpActive);

    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperJumpBoots);
    PAW_EXPECT_TRUE(game.dogRenderState().superJumpActive);

    const int stepsForExpiry = static_cast<int>(paw::config::kSuperJumpBootsDuration / paw::config::kFixedTimeStep) + 5;
    for (int i = 0; i < stepsForExpiry; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_FALSE(game.dogRenderState().superJumpActive);

    game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperJumpBoots);
    PAW_EXPECT_TRUE(game.dogRenderState().superJumpActive);
    game.reset();
    PAW_EXPECT_FALSE(game.dogRenderState().superJumpActive);
}

PAW_TEST(HUD_AudioControlWidgetLayoutAndNonOverlapAcrossStates) {
    auto rectsOverlap = [](const paw::HudRect& a, const paw::HudRect& b) -> bool {
        return !(a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 || b.y1 <= a.y0);
    };

    const int w = 1280;
    const int h = 720;

    paw::DebugHudSnapshot snap;
    snap.gameState = paw::GameState::Menu;
    snap.menuScreen = paw::MenuScreen::Main;
    const paw::HudRect menuBar = paw::HUD::audioControlBarRect(snap, w, h);
    const paw::HudRect menuMute = paw::HUD::audioMuteButtonRect(snap, w, h);
    const paw::HudRect menuDown = paw::HUD::audioVolumeDownRect(snap, w, h);
    const paw::HudRect menuUp = paw::HUD::audioVolumeUpRect(snap, w, h);
    PAW_EXPECT_TRUE(menuBar.x1 <= static_cast<float>(w) && menuBar.y1 <= static_cast<float>(h));
    PAW_EXPECT_FALSE(rectsOverlap(menuMute, menuDown));
    PAW_EXPECT_FALSE(rectsOverlap(menuDown, menuUp));
    PAW_EXPECT_FALSE(rectsOverlap(menuMute, menuUp));

    // Em Playing, nao sobrepoe o botao [P] Pausa (w-122 .. w-14) nem o painel abaixo (h-52)
    snap.gameState = paw::GameState::Playing;
    const paw::HudRect playBar = paw::HUD::audioControlBarRect(snap, w, h);
    const paw::HudRect pauseBtn(static_cast<float>(w) - 122.0f, static_cast<float>(h) - 46.0f,
                                static_cast<float>(w) - 14.0f, static_cast<float>(h) - 14.0f);
    const paw::HudRect pursuitWidget(static_cast<float>(w) - 274.0f, static_cast<float>(h) - 140.0f,
                                     static_cast<float>(w) - 14.0f, static_cast<float>(h) - 52.0f);
    PAW_EXPECT_FALSE(rectsOverlap(playBar, pauseBtn));
    PAW_EXPECT_FALSE(rectsOverlap(playBar, pursuitWidget));

    // Em IntroCutscene, fica no topo direito e nao sobrepoe [Pular >>] na base direita
    snap.gameState = paw::GameState::IntroCutscene;
    const paw::HudRect introBar = paw::HUD::audioControlBarRect(snap, w, h);
    const paw::HudRect introSkip(static_cast<float>(w) - 196.0f, 12.0f,
                                 static_cast<float>(w) - 18.0f, 44.0f);
    PAW_EXPECT_FALSE(rectsOverlap(introBar, introSkip));
}
