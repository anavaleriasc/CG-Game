#include "TestFramework.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/DogCatalog.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/HighScore.h"

namespace {

// Fixtures artificiais exclusivos dos testes unitarios (NUNCA registrados no catalogo padrao do jogo)
const paw::DogBreed kFixtureBreedA = static_cast<paw::DogBreed>(101);
const paw::DogBreed kFixtureBreedUnavailable = static_cast<paw::DogBreed>(102);
const paw::DogBreed kFixtureBreedC = static_cast<paw::DogBreed>(103);
const paw::DogBreed kInvalidBreedId = static_cast<paw::DogBreed>(999);

paw::DogAppearance makeFixtureAppearance(
    paw::DogBreed breed,
    const std::string& id,
    const std::string& name,
    bool available,
    const paw::Vec3& primaryColor,
    const paw::Vec3& visualScale
) {
    paw::DogAppearance app;
    app.breed = breed;
    app.id = id;
    app.displayName = name;
    app.description = "Fixture de teste para validacao do catalogo extensivel.";
    app.available = available;
    app.modelPath = "assets/models/" + id + ".obj";
    app.materialPath = "assets/models/" + id + ".mtl";
    app.modelScale = visualScale;
    app.modelRotationDeg = paw::Vec3(0.0f, 15.0f, 0.0f);
    app.primaryColor = primaryColor;
    app.secondaryColor = paw::Vec3(0.30f, 0.25f, 0.20f);
    app.accentColor = paw::Vec3(0.95f, 0.92f, 0.85f);
    app.collarColor = paw::Vec3(0.90f, 0.26f, 0.32f);
    return app;
}

} // namespace

// ============================================================================
// 1. Catalogo: registro do Poodle, personagem padrao e metadados (sem OpenGL)
// ============================================================================
PAW_TEST(Phase32_CatalogDefaultRegistersOnlyPoodleAndMetadata) {
    const paw::DogCatalog catalog = paw::DogCatalog::createDefault();

    PAW_EXPECT_EQ(catalog.totalCount(), static_cast<std::size_t>(4));
    PAW_EXPECT_EQ(catalog.selectableCount(), static_cast<std::size_t>(4));
    PAW_EXPECT_EQ(catalog.defaultBreed(), paw::DogBreed::Poodle);
    PAW_EXPECT_TRUE(catalog.isRegistered(paw::DogBreed::Poodle));
    PAW_EXPECT_TRUE(catalog.isRegistered(paw::DogBreed::Corgi));
    PAW_EXPECT_TRUE(catalog.isRegistered(paw::DogBreed::Husky));
    PAW_EXPECT_TRUE(catalog.isRegistered(paw::DogBreed::Beagle));
    PAW_EXPECT_TRUE(catalog.isSelectable(paw::DogBreed::Poodle));
    PAW_EXPECT_EQ(catalog.selectableIndexOf(paw::DogBreed::Poodle), 0);

    const paw::DogAppearance* byBreed = catalog.findByBreed(paw::DogBreed::Poodle);
    const paw::DogAppearance* byId = catalog.findById("poodle");
    PAW_EXPECT_TRUE(byBreed != nullptr);
    PAW_EXPECT_TRUE(byId != nullptr);
    PAW_EXPECT_TRUE(byBreed == byId);
    PAW_EXPECT_EQ(byBreed->displayName, std::string("Bela"));
    PAW_EXPECT_EQ(byBreed->breedName, std::string("Poodle"));
    PAW_EXPECT_EQ(byBreed->fullLabel(), std::string("Bela (Poodle)"));
    PAW_EXPECT_FALSE(byBreed->description.empty());
    PAW_EXPECT_TRUE(byBreed->available);
    PAW_EXPECT_EQ(byBreed->modelPath, std::string("assets/models/characters/poodle/poodle_complete.obj"));
    PAW_EXPECT_EQ(byBreed->materialPath, std::string("assets/models/characters/poodle/poodle_complete.mtl"));
    PAW_EXPECT_NEAR(byBreed->modelScale.x, 1.0f, 1e-5f);
    PAW_EXPECT_NEAR(byBreed->modelScale.y, 1.0f, 1e-5f);
    PAW_EXPECT_NEAR(byBreed->modelScale.z, 1.0f, 1e-5f);

    const std::vector<const paw::DogAppearance*> entries = catalog.selectableEntries();
    PAW_EXPECT_EQ(entries.size(), static_cast<std::size_t>(4));
    PAW_EXPECT_EQ(entries[0]->breed, paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(entries[1]->breed, paw::DogBreed::Corgi);
    PAW_EXPECT_EQ(entries[2]->breed, paw::DogBreed::Husky);
    PAW_EXPECT_EQ(entries[3]->breed, paw::DogBreed::Beagle);
    PAW_EXPECT_EQ(entries[1]->modelPath, std::string("assets/models/characters/corgi/corgi_complete.obj"));
    PAW_EXPECT_EQ(entries[2]->modelPath, std::string("assets/models/characters/husky/husky_complete.obj"));
    PAW_EXPECT_EQ(entries[3]->modelPath, std::string("assets/models/characters/beagle/beagle_complete.obj"));
    PAW_EXPECT_EQ(entries[0]->gender, paw::DogGender::Female);
    PAW_EXPECT_EQ(entries[1]->gender, paw::DogGender::Male);
    PAW_EXPECT_EQ(entries[2]->gender, paw::DogGender::Male);
    PAW_EXPECT_EQ(entries[3]->gender, paw::DogGender::Female);
    PAW_EXPECT_TRUE(entries[0]->displayName != entries[1]->displayName);
    PAW_EXPECT_TRUE(entries[1]->displayName != entries[2]->displayName);
    PAW_EXPECT_TRUE(entries[2]->displayName != entries[3]->displayName);
}

PAW_TEST(Phase32_SelectedDogGenderAppearsInHudSnapshot) {
    paw::Game game("", "", "");
    PAW_EXPECT_TRUE(game.selectDogBreed(paw::DogBreed::Poodle));
    PAW_EXPECT_EQ(game.hudSnapshot().selectedDogGender, paw::DogGender::Female);
    PAW_EXPECT_TRUE(game.selectDogBreed(paw::DogBreed::Corgi));
    PAW_EXPECT_EQ(game.hudSnapshot().selectedDogGender, paw::DogGender::Male);
    PAW_EXPECT_TRUE(game.selectDogBreed(paw::DogBreed::Husky));
    PAW_EXPECT_EQ(game.hudSnapshot().selectedDogGender, paw::DogGender::Male);
    PAW_EXPECT_TRUE(game.selectDogBreed(paw::DogBreed::Beagle));
    PAW_EXPECT_EQ(game.hudSnapshot().selectedDogGender, paw::DogGender::Female);
}

// ============================================================================
// 2. Catalogo: consulta por ID invalido, fallback seguro e catalogo unitario
// ============================================================================
PAW_TEST(Phase32_CatalogInvalidIdFallbackAndSingleOptionCycling) {
    const paw::DogCatalog catalog = paw::DogCatalog::createDefault();

    PAW_EXPECT_TRUE(catalog.findByBreed(kInvalidBreedId) == nullptr);
    PAW_EXPECT_TRUE(catalog.findById("raca_inexistente") == nullptr);
    PAW_EXPECT_TRUE(catalog.findById("") == nullptr);
    PAW_EXPECT_FALSE(catalog.isRegistered(kInvalidBreedId));
    PAW_EXPECT_FALSE(catalog.isSelectable(kInvalidBreedId));
    PAW_EXPECT_EQ(catalog.selectableIndexOf(kInvalidBreedId), -1);

    // Fallback seguro para Poodle diante de identificador invalido
    const paw::DogAppearance& resolved = catalog.resolveOrDefault(kInvalidBreedId);
    PAW_EXPECT_EQ(resolved.breed, paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(resolved.id, std::string("poodle"));
    PAW_EXPECT_EQ(catalog.cycleSelectable(kInvalidBreedId, 1), paw::DogBreed::Poodle);

    // Navegacao em catalogo com apenas 1 opcao permanece estavel e valida
    paw::DogCatalog singleCatalog;
    PAW_EXPECT_TRUE(singleCatalog.registerDog(paw::DogCatalog::makePoodleAppearance()));
    PAW_EXPECT_EQ(singleCatalog.cycleSelectable(paw::DogBreed::Poodle, 1), paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(singleCatalog.cycleSelectable(paw::DogBreed::Poodle, -1), paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(singleCatalog.cycleSelectable(paw::DogBreed::Poodle, 7), paw::DogBreed::Poodle);

    // Catalogo vazio tambem oferece fallback seguro sem erro
    const paw::DogCatalog emptyCatalog;
    PAW_EXPECT_EQ(emptyCatalog.totalCount(), static_cast<std::size_t>(0));
    PAW_EXPECT_EQ(emptyCatalog.selectableCount(), static_cast<std::size_t>(0));
    PAW_EXPECT_EQ(emptyCatalog.defaultBreed(), paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(emptyCatalog.resolveOrDefault(kInvalidBreedId).breed, paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(emptyCatalog.cycleSelectable(paw::DogBreed::Poodle, 1), paw::DogBreed::Poodle);
}

// ============================================================================
// 3. Catalogo: inclusao futura de racas (fixtures), navegacao multipla e bloqueio de indisponiveis
// ============================================================================
PAW_TEST(Phase32_CatalogMultiOptionNavigationFixtureAndUnavailableGuard) {
    paw::DogCatalog catalog = paw::DogCatalog::createDefault();

    const paw::DogAppearance fixtureA = makeFixtureAppearance(
        kFixtureBreedA, "fixture_alpha", "Fixture Alpha", true,
        paw::Vec3(0.45f, 0.32f, 0.22f), paw::Vec3(1.10f, 0.95f, 1.05f)
    );
    const paw::DogAppearance fixtureUnavailable = makeFixtureAppearance(
        kFixtureBreedUnavailable, "fixture_locked", "Fixture Indisponivel", false,
        paw::Vec3(0.25f, 0.25f, 0.30f), paw::Vec3(1.0f, 1.0f, 1.0f)
    );
    const paw::DogAppearance fixtureC = makeFixtureAppearance(
        kFixtureBreedC, "fixture_gamma", "Fixture Gamma", true,
        paw::Vec3(0.88f, 0.68f, 0.34f), paw::Vec3(0.95f, 1.05f, 1.0f)
    );

    PAW_EXPECT_TRUE(catalog.registerDog(fixtureA));
    PAW_EXPECT_TRUE(catalog.registerDog(fixtureUnavailable));
    PAW_EXPECT_TRUE(catalog.registerDog(fixtureC));

    // Rejeita duplicatas e entradas sem identificador/nome
    PAW_EXPECT_FALSE(catalog.registerDog(fixtureA));
    paw::DogAppearance duplicateId = makeFixtureAppearance(
        static_cast<paw::DogBreed>(199), "fixture_alpha", "Outro Nome", true,
        paw::Vec3(0.5f, 0.5f, 0.5f), paw::Vec3(1.0f, 1.0f, 1.0f)
    );
    PAW_EXPECT_FALSE(catalog.registerDog(duplicateId));
    paw::DogAppearance emptyId = fixtureA;
    emptyId.breed = static_cast<paw::DogBreed>(200);
    emptyId.id = "";
    PAW_EXPECT_FALSE(catalog.registerDog(emptyId));

    PAW_EXPECT_EQ(catalog.totalCount(), static_cast<std::size_t>(7));
    PAW_EXPECT_EQ(catalog.selectableCount(), static_cast<std::size_t>(6));

    // Raca indisponivel existe no registro, mas NAO pode ser listada nem selecionada
    PAW_EXPECT_TRUE(catalog.isRegistered(kFixtureBreedUnavailable));
    PAW_EXPECT_FALSE(catalog.isSelectable(kFixtureBreedUnavailable));
    PAW_EXPECT_EQ(catalog.selectableIndexOf(kFixtureBreedUnavailable), -1);
    PAW_EXPECT_EQ(catalog.resolveOrDefault(kFixtureBreedUnavailable).breed, paw::DogBreed::Poodle);

    const std::vector<const paw::DogAppearance*> selectable = catalog.selectableEntries();
    PAW_EXPECT_EQ(selectable.size(), static_cast<std::size_t>(6));
    PAW_EXPECT_EQ(selectable[0]->breed, paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(selectable[1]->breed, paw::DogBreed::Corgi);
    PAW_EXPECT_EQ(selectable[2]->breed, paw::DogBreed::Husky);
    PAW_EXPECT_EQ(selectable[3]->breed, paw::DogBreed::Beagle);
    PAW_EXPECT_EQ(selectable[4]->breed, kFixtureBreedA);
    PAW_EXPECT_EQ(selectable[5]->breed, kFixtureBreedC);

    // Navegacao ciclica para frente e para tras pula automaticamente a raca indisponivel
    paw::DogBreed cur = paw::DogBreed::Beagle;
    cur = catalog.cycleSelectable(cur, 1);
    PAW_EXPECT_EQ(cur, kFixtureBreedA);
    cur = catalog.cycleSelectable(cur, 1);
    PAW_EXPECT_EQ(cur, kFixtureBreedC);
    cur = catalog.cycleSelectable(cur, 1);
    PAW_EXPECT_EQ(cur, paw::DogBreed::Poodle);

    cur = catalog.cycleSelectable(cur, -1);
    PAW_EXPECT_EQ(cur, kFixtureBreedC);
    cur = catalog.cycleSelectable(cur, -1);
    PAW_EXPECT_EQ(cur, kFixtureBreedA);
    cur = catalog.cycleSelectable(cur, -1);
    PAW_EXPECT_EQ(cur, paw::DogBreed::Beagle);

    // Habilitar disponibilidade dinamicamente permite selecao imediata
    PAW_EXPECT_TRUE(catalog.setAvailable(kFixtureBreedUnavailable, true));
    PAW_EXPECT_TRUE(catalog.isSelectable(kFixtureBreedUnavailable));
    PAW_EXPECT_EQ(catalog.selectableCount(), static_cast<std::size_t>(7));
}

// ============================================================================
// 4. Selecao: fluxo Modo Fuga, confirmacao, cancelamento, fallback e reinicio
// ============================================================================
PAW_TEST(Phase32_SelectionFlowEscapeConfirmCancelAndReset) {
    paw::Game game("");
    game.init(32001u);

    // Padrao inicial: Poodle no Menu principal
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(game.selectedDogAppearance().displayName, std::string("Bela"));
    PAW_EXPECT_EQ(game.selectedDogAppearance().breedName, std::string("Poodle"));
    PAW_EXPECT_EQ(game.dogCatalog().selectableCount(), static_cast<std::size_t>(4));

    // Registra fixtures somente nesta instancia de teste para exercitar selecao multipla
    const paw::DogAppearance fixtureA = makeFixtureAppearance(
        kFixtureBreedA, "fixture_alpha", "Fixture Alpha", true,
        paw::Vec3(0.42f, 0.28f, 0.18f), paw::Vec3(1.05f, 1.0f, 1.0f)
    );
    const paw::DogAppearance fixtureUnavailable = makeFixtureAppearance(
        kFixtureBreedUnavailable, "fixture_locked", "Fixture Indisponivel", false,
        paw::Vec3(0.20f, 0.20f, 0.20f), paw::Vec3(1.0f, 1.0f, 1.0f)
    );
    PAW_EXPECT_TRUE(game.mutableDogCatalogForTest().registerDog(fixtureA));
    PAW_EXPECT_TRUE(game.mutableDogCatalogForTest().registerDog(fixtureUnavailable));

    // Fluxo: Main -> ModeSelect (Modo Fuga = 0) -> DogSelect
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);

    // Cancelamento em DogSelect retorna especificamente a ModeSelect; novo voltar retorna a Main
    game.menuGoBack();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::ModeSelect);
    game.menuGoBack();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);

    // Reentra no fluxo e seleciona raca fixtureA (pulando a indisponivel)
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);

    // Tentativas invalidas e indisponiveis caem com seguranca no Poodle
    PAW_EXPECT_FALSE(game.selectDogBreed(kFixtureBreedUnavailable));
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);
    PAW_EXPECT_FALSE(game.selectDogBreed(kInvalidBreedId));
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);

    // Alterna usando navegacao da tela DogSelect ate chegar a kFixtureBreedA
    game.menuMoveSelection(4);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);
    game.confirmDogSelection();

    // Partida iniciada no Modo Fuga com a aparencia propagada ao DogRenderState e HUD
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Dog);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);
    const paw::DogRenderState dogVis = game.dogRenderState();
    PAW_EXPECT_EQ(dogVis.breed, kFixtureBreedA);
    PAW_EXPECT_NEAR(dogVis.primaryColor.x, fixtureA.primaryColor.x, 1e-5f);
    PAW_EXPECT_NEAR(dogVis.primaryColor.y, fixtureA.primaryColor.y, 1e-5f);
    PAW_EXPECT_NEAR(dogVis.primaryColor.z, fixtureA.primaryColor.z, 1e-5f);

    const paw::DebugHudSnapshot snap = game.hudSnapshot();
    PAW_EXPECT_EQ(snap.selectedDogBreed, kFixtureBreedA);
    PAW_EXPECT_EQ(std::string(snap.selectedDogName), std::string("Fixture Alpha"));
    PAW_EXPECT_EQ(snap.selectableDogCount, 5);
    PAW_EXPECT_EQ(snap.selectedDogIndex, 4);

    // Reiniciar partida preserva raca selecionada e zera acumuladores
    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().addEnergy(60.0f);
    for (int i = 0; i < 45; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_TRUE(game.distanceTraveled() > 3.0f);

    game.reset();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);
    PAW_EXPECT_EQ(game.dogRenderState().breed, kFixtureBreedA);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.player().energy(), 0.0f, 1e-5f);
}

// ============================================================================
// 5. Selecao: fluxo Modo Resgate, troca de modo, retorno ao menu e zero vazamento
// ============================================================================
PAW_TEST(Phase32_SelectionFlowRescueModeSwitchAndNoStateLeakage) {
    paw::Game game("");
    game.init(32002u);

    const paw::DogAppearance fixtureA = makeFixtureAppearance(
        kFixtureBreedA, "fixture_alpha", "Fixture Alpha", true,
        paw::Vec3(0.32f, 0.50f, 0.72f), paw::Vec3(1.0f, 1.0f, 1.0f)
    );
    PAW_EXPECT_TRUE(game.mutableDogCatalogForTest().registerDog(fixtureA));

    // Main -> ModeSelect (Modo Resgate = 1) -> DogSelect -> Confirmar
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.menuMoveSelection(1);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 1);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);

    game.cycleSelectedDog(4);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);
    game.confirmDogSelection();

    // No Modo Resgate: jogador controla Tutora, mas DogAI recebe a aparencia escolhida
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Owner);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);
    PAW_EXPECT_EQ(game.dogRenderState().breed, kFixtureBreedA);
    PAW_EXPECT_NEAR(game.dogRenderState().primaryColor.x, fixtureA.primaryColor.x, 1e-5f);

    game.mutableWorldForTest().clearAllGameplayEntities();
    game.mutablePlayerForTest().addTreat();
    game.mutablePlayerForTest().addTreat();
    for (int i = 0; i < 60; ++i) {
        game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(game.player().treatInventory(), 2);

    // Retorno ao menu permite trocar tanto o modo quanto o cachorro sem vazamento de estado
    game.returnToMenu();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.selectedDogBreed(), kFixtureBreedA);

    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.menuMoveSelection(-1); // volta para 0 = Modo Fuga
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    game.cycleSelectedDog(-4); // volta para Poodle
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);
    game.confirmDogSelection();

    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);
    PAW_EXPECT_EQ(game.controlledCharacter(), paw::CharacterType::Dog);
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(game.dogRenderState().breed, paw::DogBreed::Poodle);
    PAW_EXPECT_EQ(game.player().treatInventory(), 0);
    PAW_EXPECT_NEAR(game.distanceTraveled(), 0.0f, 1e-5f);
    PAW_EXPECT_NEAR(game.matchElapsedTime(), 0.0f, 1e-5f);
    PAW_EXPECT_EQ(game.score(), 0);
}

// ============================================================================
// 6. Regressao: selecao cosmetica preserva 100% dos atributos fisicos e colisoes
// ============================================================================
PAW_TEST(Phase32_RegressionCosmeticSelectionPreservesPhysicsAndCollisions) {
    paw::Game gamePoodle("");
    paw::Game gameFixture("");
    gamePoodle.init(32010u);
    gameFixture.init(32010u);

    // Registra fixture com escala visual diferente para provar isolamento entre aparencia e AABB
    const paw::DogAppearance fixtureScaled = makeFixtureAppearance(
        kFixtureBreedA, "fixture_scaled", "Fixture Escalada", true,
        paw::Vec3(0.22f, 0.65f, 0.45f), paw::Vec3(1.35f, 1.40f, 1.25f)
    );
    PAW_EXPECT_TRUE(gameFixture.mutableDogCatalogForTest().registerDog(fixtureScaled));
    PAW_EXPECT_TRUE(gameFixture.selectDogBreed(kFixtureBreedA));

    // Modo Fuga: AABBs, altura normal (0.65m), agachado (0.32m), salto e NARROW_PASSAGE identicos
    gamePoodle.startGameWithSeed(paw::GameMode::Escape, 32010u);
    gameFixture.startGameWithSeed(paw::GameMode::Escape, 32010u);

    PAW_EXPECT_NEAR(gamePoodle.dogBounds().size().y, paw::config::kPlayerNormalHeight, 1e-5f);
    PAW_EXPECT_NEAR(gameFixture.dogBounds().size().y, paw::config::kPlayerNormalHeight, 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.dogBounds().size().x, paw::config::kPlayerHalfWidth * 2.0f, 1e-5f);
    PAW_EXPECT_NEAR(gameFixture.dogBounds().size().x, paw::config::kPlayerHalfWidth * 2.0f, 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.dogBounds().size().z, paw::config::kPlayerHalfLength * 2.0f, 1e-5f);
    PAW_EXPECT_NEAR(gameFixture.dogBounds().size().z, paw::config::kPlayerHalfLength * 2.0f, 1e-5f);

    // Passagem exclusiva NARROW_PASSAGE (0.82m) continua livre para ambos os cachorros
    gamePoodle.mutableWorldForTest().clearAllGameplayEntities();
    gameFixture.mutableWorldForTest().clearAllGameplayEntities();

    const paw::Obstacle gate = paw::World::createCanonicalObstacle(
        9001u,
        paw::ObstacleType::NarrowPassage,
        paw::ObstacleVisualStyle::DogGatePassage,
        0,
        -5.0f,
        paw::GameMode::Escape
    );
    PAW_EXPECT_TRUE(gamePoodle.mutableWorldForTest().addManualObstacle(gate));
    PAW_EXPECT_TRUE(gameFixture.mutableWorldForTest().addManualObstacle(gate));

    for (int i = 0; i < 65; ++i) {
        if (i == 5) {
            gamePoodle.duckOrFastFallPlayer();
            gameFixture.duckOrFastFallPlayer();
            PAW_EXPECT_NEAR(gamePoodle.dogBounds().size().y, paw::config::kPlayerDuckHeight, 1e-5f);
            PAW_EXPECT_NEAR(gameFixture.dogBounds().size().y, paw::config::kPlayerDuckHeight, 1e-5f);
        }
        gamePoodle.fixedUpdate(paw::config::kFixedTimeStep);
        gameFixture.fixedUpdate(paw::config::kFixedTimeStep);
    }

    PAW_EXPECT_EQ(gamePoodle.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(gameFixture.state(), paw::GameState::Playing);
    PAW_EXPECT_EQ(gamePoodle.totalCollisions(), 0);
    PAW_EXPECT_EQ(gameFixture.totalCollisions(), 0);
    PAW_EXPECT_NEAR(gamePoodle.player().position().z, gameFixture.player().position().z, 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.player().longitudinalSpeed(), gameFixture.player().longitudinalSpeed(), 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.owner().position().z, gameFixture.owner().position().z, 1e-5f);

    // Modo Resgate: fisica da Tutora (1.72m / 0.92m) e da DogAI identicas independente da raca
    gamePoodle.startGameWithSeed(paw::GameMode::Rescue, 32011u);
    gameFixture.startGameWithSeed(paw::GameMode::Rescue, 32011u);

    PAW_EXPECT_NEAR(gamePoodle.ownerBounds().size().y, paw::config::kOwnerHeight, 1e-5f);
    PAW_EXPECT_NEAR(gameFixture.ownerBounds().size().y, paw::config::kOwnerHeight, 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.dogBounds().size().y, paw::config::kPlayerNormalHeight, 1e-5f);
    PAW_EXPECT_NEAR(gameFixture.dogBounds().size().y, paw::config::kPlayerNormalHeight, 1e-5f);

    for (int i = 0; i < 90; ++i) {
        gamePoodle.fixedUpdate(paw::config::kFixedTimeStep);
        gameFixture.fixedUpdate(paw::config::kFixedTimeStep);
    }
    PAW_EXPECT_NEAR(gamePoodle.dogAI().position().x, gameFixture.dogAI().position().x, 1e-5f);
    PAW_EXPECT_NEAR(gamePoodle.dogAI().position().z, gameFixture.dogAI().position().z, 1e-5f);
    PAW_EXPECT_EQ(gamePoodle.dogAI().state(), gameFixture.dogAI().state());
}

// ============================================================================
// 7. Regressao: partidas completas nos dois modos com Poodle e recordes independentes
// ============================================================================
PAW_TEST(Phase32_RegressionFullMatchesBothModesAndIndependentRecords) {
    const std::string tmpEscapeFile = "build/tmp_phase32_highscore.dat";
    const std::string tmpRescueFile = "build/tmp_phase32_rescue_record.dat";
    std::remove(tmpEscapeFile.c_str());
    std::remove(tmpRescueFile.c_str());

    {
        paw::Game game(tmpEscapeFile, tmpRescueFile);
        game.init(32020u);
        PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Poodle);

        // 1) Partida completa no Modo Fuga ate GameOver (OwnerCapture) gravando recorde proprio
        game.openMenuScreen(paw::MenuScreen::ModeSelect);
        game.confirmModeSelection();
        PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
        game.confirmDogSelection();
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Escape);

        game.mutableWorldForTest().clearAllGameplayEntities();
        for (int i = 0; i < 120; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.score() > 10);

        // Aproxima tutora na mesma faixa para capturar o Poodle
        const paw::Vec3 dogPos = game.player().position();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(
            paw::Vec3(dogPos.x, 0.0f, dogPos.z + 1.0f),
            game.player().longitudinalSpeed() + 3.0f
        );
        for (int i = 0; i < 20 && game.state() == paw::GameState::Playing; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        PAW_EXPECT_EQ(game.state(), paw::GameState::GameOver);
        PAW_EXPECT_EQ(game.gameOverReason(), paw::GameOverReason::OwnerCapture);
        const int recordedEscapeScore = game.highScore();
        PAW_EXPECT_TRUE(recordedEscapeScore > 10);
        PAW_EXPECT_FALSE(game.hasRescueRecord());

        // 2) Partida completa no Modo Resgate com petisco + captura manual [F] -> Victory
        game.returnToMenu();
        game.openMenuScreen(paw::MenuScreen::ModeSelect);
        game.menuMoveSelection(1);
        game.confirmModeSelection();
        PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
        game.confirmDogSelection();
        PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
        PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
        PAW_EXPECT_EQ(game.dogRenderState().breed, paw::DogBreed::Poodle);

        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutablePlayerForTest().addTreat();
        PAW_EXPECT_TRUE(game.offerTreat());
        PAW_EXPECT_TRUE(game.dogAI().isAttracted());

        for (int i = 0; i < 40; ++i) {
            game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        // Alinha tutora e cachorro dentro do alcance manual [F] sem obstaculos entre eles
        const paw::Vec3 ownerPos = game.player().position();
        game.mutableDogAIForTest().setPositionAndSpeedForTest(
            paw::Vec3(ownerPos.x, 0.0f, ownerPos.z - 1.1f),
            game.player().longitudinalSpeed() * 0.65f
        );
        PAW_EXPECT_TRUE(game.canCaptureDogNow());
        PAW_EXPECT_TRUE(game.attemptManualCapture());
        PAW_EXPECT_EQ(game.state(), paw::GameState::Victory);
        PAW_EXPECT_TRUE(game.hasRescueRecord());
        PAW_EXPECT_TRUE(game.rescueBestTime() > 0.0f);
        PAW_EXPECT_EQ(game.highScore(), recordedEscapeScore);
        game.shutdown();
    }

    // Recarregamento confirma persistencia independente nos dois arquivos
    {
        paw::HighScore escapeRec(tmpEscapeFile);
        paw::RescueRecord rescueRec(tmpRescueFile);
        PAW_EXPECT_TRUE(escapeRec.load());
        PAW_EXPECT_TRUE(rescueRec.load());
        PAW_EXPECT_TRUE(escapeRec.bestScore() > 10);
        PAW_EXPECT_TRUE(rescueRec.hasRecord());
        PAW_EXPECT_TRUE(rescueRec.bestTimeSeconds() > 0.0f);
    }

    std::remove(tmpEscapeFile.c_str());
    std::remove(tmpRescueFile.c_str());
}

// ============================================================================
// 8. Navegacao direta de menu (mouse / ponteiro): setMenuSelectedOption e setModeSelectedOption
// ============================================================================
PAW_TEST(Phase33_DirectMenuSelectionSettersForMouseNavigation) {
    paw::Game game("");
    game.init(33090u);

    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);

    // Selecao valida no Main e idempotencia
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(0));
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(2));
    PAW_EXPECT_EQ(game.menuSelectedOption(), 2);
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(2));
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(3));
    PAW_EXPECT_EQ(game.menuSelectedOption(), 3);

    // O indice 6 seleciona Sair; indices negativos ou acima do total sao invalidos.
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(4));
    PAW_EXPECT_EQ(game.menuSelectedOption(), 4);
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(3));
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(-1));
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(5));
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(6));
    PAW_EXPECT_EQ(game.menuSelectedOption(), 6);
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(7));
    PAW_EXPECT_TRUE(game.setMenuSelectedOption(3));
    PAW_EXPECT_EQ(game.menuSelectedOption(), 3);
    PAW_EXPECT_FALSE(game.setModeSelectedOption(1));
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);

    // Fluxo ModeSelect -> DogSelect -> Playing via selecao direta
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(0));
    PAW_EXPECT_FALSE(game.setModeSelectedOption(-1));
    PAW_EXPECT_FALSE(game.setModeSelectedOption(2));
    PAW_EXPECT_TRUE(game.setModeSelectedOption(1));
    PAW_EXPECT_EQ(game.modeSelectedOption(), 1);
    PAW_EXPECT_FALSE(game.setModeSelectedOption(1));

    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
    PAW_EXPECT_FALSE(game.setModeSelectedOption(0));

    game.confirmDogSelection();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);
    PAW_EXPECT_FALSE(game.setMenuSelectedOption(1));
    PAW_EXPECT_FALSE(game.setModeSelectedOption(0));
}

PAW_TEST(PhaseFinal_CharacterPageAndDirectModeLaunchKeepSelectedPair) {
    paw::Game game("");
    game.init(33100u);

    game.openMenuScreen(paw::MenuScreen::CharacterSelect);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::CharacterSelect);
    const paw::DogBreed selectedDog = game.selectedDogBreed();
    const paw::OwnerAvatar selectedOwner = game.selectedOwnerAvatar();
    game.confirmDogSelection(true);
    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.selectedDogBreed(), selectedDog);
    PAW_EXPECT_EQ(game.selectedOwnerAvatar(), selectedOwner);

    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.setModeSelectedOption(1);
    game.startSelectedMode();
    PAW_EXPECT_EQ(game.state(), paw::GameState::IntroCutscene);
    PAW_EXPECT_EQ(game.gameMode(), paw::GameMode::Rescue);
    PAW_EXPECT_EQ(game.dogRenderState().breed, selectedDog);
    PAW_EXPECT_EQ(game.ownerRenderState().avatar, selectedOwner);
}

PAW_TEST(Phase33_Menu2DNavigationVerticalPlayAndHorizontalSecondary) {
    paw::Game game("");
    game.init(33091u);

    PAW_EXPECT_EQ(game.state(), paw::GameState::Menu);
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::Main);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);

    // Em JOGAR (0), esquerda/direita nao saem de JOGAR
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);
    game.menuMoveHorizontal(-1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);

    // Seta para baixo desce para as opcoes inferiores (1 = Personagens); repetir baixo nao alterna lateralmente
    game.menuMoveVertical(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 1);
    game.menuMoveVertical(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 1);

    // Direita/esquerda ciclam entre Personagens, Instrucoes, Recordes, Conquistas e Sair
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 2);
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 3);
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 4);
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 5);
    game.menuMoveHorizontal(-1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 4);

    // Seta para cima volta exclusivamente para JOGAR (0) e baixo retorna para a ultima secundaria (4)
    game.menuMoveVertical(-1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 0);
    game.menuMoveVertical(1);
    PAW_EXPECT_EQ(game.menuSelectedOption(), 4);

    // Em ModeSelect (cards lado a lado), esquerda/direita alternam entre 0 e 1
    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
    game.menuMoveHorizontal(1);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 1);
    game.menuMoveHorizontal(-1);
    PAW_EXPECT_EQ(game.modeSelectedOption(), 0);
}

PAW_TEST(Phase32_OwnerAvatarCatalogDualSelectionAndReset) {
    const paw::OwnerCatalog catalog = paw::OwnerCatalog::createDefault();
    PAW_EXPECT_EQ(catalog.totalCount(), static_cast<std::size_t>(4));
    PAW_EXPECT_EQ(catalog.selectableCount(), static_cast<std::size_t>(4));
    PAW_EXPECT_EQ(catalog.defaultAvatar(), paw::OwnerAvatar::Clara);
    PAW_EXPECT_EQ(catalog.resolveOrDefault(static_cast<paw::OwnerAvatar>(999)).avatar, paw::OwnerAvatar::Clara);

    paw::Game game("");
    game.init(33099u);

    game.openMenuScreen(paw::MenuScreen::ModeSelect);
    game.confirmModeSelection();
    PAW_EXPECT_EQ(game.menuScreen(), paw::MenuScreen::DogSelect);
    PAW_EXPECT_EQ(game.characterSelectFocus(), 0);

    // Foco 0: seleciona Thor (Husky)
    game.menuMoveHorizontal(2);
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Husky);
    PAW_EXPECT_EQ(game.selectedDogAppearance().displayName, std::string("Thor"));
    PAW_EXPECT_EQ(game.selectedDogAppearance().breedName, std::string("Husky"));

    // Alterna foco para Tutora (1) com seta vertical e seleciona Lia
    game.menuMoveVertical(1);
    PAW_EXPECT_EQ(game.characterSelectFocus(), 1);
    game.menuMoveHorizontal(-1);
    PAW_EXPECT_EQ(game.selectedOwnerAvatar(), paw::OwnerAvatar::Lia);
    PAW_EXPECT_EQ(game.selectedOwnerAppearance().displayName, std::string("Lia"));

    game.confirmDogSelection();
    PAW_EXPECT_EQ(game.state(), paw::GameState::Playing);

    const paw::OwnerRenderState ownerVis = game.ownerRenderState();
    PAW_EXPECT_EQ(ownerVis.avatar, paw::OwnerAvatar::Lia);
    PAW_EXPECT_EQ(ownerVis.hairStyle, paw::OwnerHairStyle::CurlyAfro);

    const paw::DebugHudSnapshot snap = game.hudSnapshot();
    PAW_EXPECT_EQ(std::string(snap.selectedDogName), std::string("Thor"));
    PAW_EXPECT_EQ(std::string(snap.selectedDogBreedName), std::string("Husky"));
    PAW_EXPECT_EQ(std::string(snap.selectedOwnerName), std::string("Lia"));
    PAW_EXPECT_EQ(snap.selectableDogCount, 4);
    PAW_EXPECT_EQ(snap.selectableOwnerCount, 4);

    // Reset e retorno ao menu preservam tanto o cachorro quanto o avatar da tutora
    game.reset();
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Husky);
    PAW_EXPECT_EQ(game.selectedOwnerAvatar(), paw::OwnerAvatar::Lia);
    game.returnToMenu();
    PAW_EXPECT_EQ(game.selectedDogBreed(), paw::DogBreed::Husky);
    PAW_EXPECT_EQ(game.selectedOwnerAvatar(), paw::OwnerAvatar::Lia);
}
