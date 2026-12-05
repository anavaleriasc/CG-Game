#include "core/Game.h"

#include <cmath>
#include <cstdio>

namespace paw {

namespace {

std::string resolveRescueRecordPath(
    const std::string& highScorePath,
    const std::string& rescueRecordPath
) {
    if (!rescueRecordPath.empty()) {
        return rescueRecordPath;
    }
    // Se testes passarem highScorePath vazio (""), mantem sem I/O em disco tambem no Modo Resgate
    if (highScorePath.empty()) {
        return "";
    }
    return config::kRescueRecordFilePath;
}

} // namespace

Game::Game(const std::string& highScorePath, const std::string& rescueRecordPath)
    : gameMode_(GameMode::Escape),
      state_(GameState::Menu),
      gameOverReason_(GameOverReason::None),
      isNewRecord_(false),
      highScoreAtRunStart_(0),
      hadRescueRecordAtRunStart_(false),
      rescueBestTimeAtRunStart_(0.0f),
      menuScreen_(MenuScreen::Main),
      menuSelectedOption_(0),
      modeSelectedOption_(0),
      dogCatalog_(DogCatalog::createDefault()),
      selectedDogBreed_(dogCatalog_.defaultBreed()),
      timestep_(config::kFixedTimeStep, config::kMaxFrameDelta, config::kMaxSubStepsPerFrame),
      player_(),
      owner_(),
      dogAI_(),
      world_(),
      collision_(),
      lastCollisionResult_(),
      camera_(),
      highScore_(highScorePath),
      rescueRecord_(resolveRescueRecordPath(highScorePath, rescueRecordPath)),
      renderOptions_(),
      worldSeed_(config::kDefaultWorldSeed),
      distanceTraveled_(0.0f),
      matchElapsedTime_(0.0f),
      biscuitsCollected_(0),
      treatsCollectedTotal_(0),
      treatsUsedTotal_(0),
      totalCollisions_(0),
      biscuitAnimTime_(0.0f),
      smoothedFps_(60.0f),
      rescueFeedbackTimer_(0.0f),
      rescueFeedbackMessage_() {}

void Game::init(std::uint32_t seed) {
    highScore_.load();
    rescueRecord_.load();
    worldSeed_ = seed;
    gameMode_ = GameMode::Escape;
    menuScreen_ = MenuScreen::Main;
    menuSelectedOption_ = 0;
    modeSelectedOption_ = 0;
    selectedDogBreed_ = dogCatalog_.defaultBreed();
    camera_.setMode(CameraMode::ThirdPerson);
    resetMatchEntities(worldSeed_);
    state_ = GameState::Menu;
}

void Game::setGameMode(GameMode mode) {
    gameMode_ = mode;
    modeSelectedOption_ = (mode == GameMode::Rescue) ? 1 : 0;
    resetMatchEntities(worldSeed_);
}

void Game::startGame() {
    startGameWithSeed(gameMode_, worldSeed_);
}

void Game::startGame(GameMode mode) {
    startGameWithSeed(mode, worldSeed_);
}

void Game::startGameWithSeed(std::uint32_t seed) {
    startGameWithSeed(gameMode_, seed);
}

void Game::startGameWithSeed(GameMode mode, std::uint32_t seed) {
    saveDirtyRecords();
    gameMode_ = mode;
    modeSelectedOption_ = (mode == GameMode::Rescue) ? 1 : 0;
    worldSeed_ = seed;
    menuScreen_ = MenuScreen::Main;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    resetMatchEntities(worldSeed_);
    state_ = GameState::Playing;
}

void Game::reset() {
    resetWithSeed(worldSeed_);
}

void Game::resetWithSeed(std::uint32_t seed) {
    startGameWithSeed(gameMode_, seed);
}

void Game::returnToMenu() {
    saveDirtyRecords();
    menuScreen_ = MenuScreen::Main;
    menuSelectedOption_ = 0;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    resetMatchEntities(worldSeed_);
    state_ = GameState::Menu;
}

void Game::shutdown() {
    saveDirtyRecords();
}

void Game::menuMoveSelection(int delta) {
    if (state_ != GameState::Menu) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        int next = (menuSelectedOption_ + delta) % 4;
        if (next < 0) {
            next += 4;
        }
        menuSelectedOption_ = next;
    } else if (menuScreen_ == MenuScreen::ModeSelect) {
        int next = (modeSelectedOption_ + delta) % 2;
        if (next < 0) {
            next += 2;
        }
        modeSelectedOption_ = next;
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        cycleSelectedDog(delta);
    }
}

void Game::openMenuScreen(MenuScreen screen) {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = screen;
}

void Game::confirmModeSelection() {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::ModeSelect) {
        return;
    }
    const GameMode chosen = (modeSelectedOption_ == 1)
        ? GameMode::Rescue
        : GameMode::Escape;
    setGameMode(chosen);
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    menuScreen_ = MenuScreen::DogSelect;
}

void Game::confirmDogSelection() {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::DogSelect) {
        return;
    }
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    startGame(gameMode_);
}

void Game::menuGoBack() {
    if (state_ != GameState::Menu) {
        return;
    }
    if (menuScreen_ == MenuScreen::DogSelect) {
        menuScreen_ = MenuScreen::ModeSelect;
    } else {
        menuScreen_ = MenuScreen::Main;
    }
}

void Game::toggleMenuInstructions() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = (menuScreen_ == MenuScreen::Instructions)
        ? MenuScreen::Main
        : MenuScreen::Instructions;
}

void Game::closeSubMenu() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = MenuScreen::Main;
}

DogBreed Game::selectedDogBreed() const {
    return selectedDogAppearance().breed;
}

const DogAppearance& Game::selectedDogAppearance() const {
    return dogCatalog_.resolveOrDefault(selectedDogBreed_);
}

bool Game::selectDogBreed(DogBreed breed) {
    if (dogCatalog_.isSelectable(breed)) {
        selectedDogBreed_ = breed;
        return true;
    }
    selectedDogBreed_ = dogCatalog_.defaultBreed();
    return false;
}

DogBreed Game::cycleSelectedDog(int delta) {
    selectedDogBreed_ = dogCatalog_.cycleSelectable(selectedDogBreed_, delta);
    return selectedDogBreed_;
}

int Game::advanceFrame(float rawFrameDt) {
    if (isFiniteFloat(rawFrameDt) && rawFrameDt > 1e-4f) {
        const float instantFps = clamp(1.0f / rawFrameDt, 1.0f, 1000.0f);
        smoothedFps_ = lerp(smoothedFps_, instantFps, 0.12f);
    }

    // Em Menu, Paused, GameOver e Victory nenhum temporizador ou simulacao avanca
    if (state_ != GameState::Playing) {
        timestep_.resetAccumulator();
        return 0;
    }

    const int steps = timestep_.consumeSteps(rawFrameDt);
    for (int i = 0; i < steps; ++i) {
        if (state_ != GameState::Playing) {
            break;
        }
        fixedUpdate(timestep_.fixedDt());
    }
    return steps;
}

void Game::fixedUpdate(float dt) {
    if (state_ != GameState::Playing || !isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    biscuitAnimTime_ += dt;
    matchElapsedTime_ += dt;

    if (rescueFeedbackTimer_ > 0.0f) {
        rescueFeedbackTimer_ -= dt;
        if (rescueFeedbackTimer_ <= 0.0f) {
            rescueFeedbackTimer_ = 0.0f;
            rescueFeedbackMessage_.clear();
        }
    }

    if (gameMode_ == GameMode::Rescue) {
        fixedUpdateRescue(dt);
    } else {
        fixedUpdateEscape(dt);
    }
}

void Game::fixedUpdateEscape(float dt) {
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();

    // 1. Guarda AABB anterior e avalia obstrucao de teto antes de atualizar o cachorro
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, penalidade (1s) e vulnerabilidade (5s) do Player
    player_.update(dt, targetBaseSpeed, preCeilingBlocked);

    // 3. Acumula distancia efetivamente percorrida
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }

    // 4. Avalia colisoes 3D (swept AABB deduplicadas por ID)
    collision_.evaluatePlayerStep(
        prevPlayerBounds,
        player_.bounds(),
        player_.standingBounds(),
        world_,
        lastCollisionResult_,
        CharacterType::Dog,
        player_.profile().duckHeight
    );

    // 5. Resolucao deterministica de gravidade (Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            const CollisionSeverity sev = lastCollisionResult_.enteredObstacles[i].severity;
            if (sev == CollisionSeverity::Major) {
                ++majorHits;
            } else if (sev == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        totalCollisions_ += static_cast<int>(lastCollisionResult_.enteredObstacles.size());

        if (majorHits > 0) {
            highScore_.updateBestInMemory(score());
            if (score() > highScoreAtRunStart_ && score() > 0) {
                isNewRecord_ = true;
            }
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            const bool alreadyVulnerable = player_.isVulnerable();
            player_.applyMinorCollision();
            if (alreadyVulnerable || minorHits >= 2) {
                highScore_.updateBestInMemory(score());
                if (score() > highScoreAtRunStart_ && score() > 0) {
                    isNewRecord_ = true;
                }
                triggerGameOver(GameOverReason::RepeatedMinorCollision);
                return;
            }
        }
    }

    // 6. Coleta de biscoitos (pontuacao + energia do Modo Travessura)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        biscuitsCollected_ += lastCollisionResult_.biscuitsCollected;
        player_.addEnergy(
            static_cast<float>(lastCollisionResult_.biscuitsCollected) * config::kEnergyPerBiscuit
        );
    }

    const int currentScore = score();
    if (highScore_.updateBestInMemory(currentScore)) {
        if (currentScore > highScoreAtRunStart_ && currentScore > 0) {
            isNewRecord_ = true;
        }
    }

    // 7. Atualiza OwnerAI autonoma (FSM 5 estados)
    const bool captured = owner_.update(dt, player_, world_, targetBaseSpeed);
    if (captured) {
        triggerGameOver(GameOverReason::OwnerCapture);
        return;
    }

    // 8. Recicla segmentos considerando ambas as entidades
    world_.update(player_.position().z, owner_.position().z, diff);

    // 9. Atualiza camera principal
    camera_.update(dt, player_.position());
}

void Game::fixedUpdateRescue(float dt) {
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();

    // 1. Guarda AABB anterior e avalia obstrucao de teto para altura humana deslizando (0.92m)
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, salto, deslizamento e timers da Tutora controlavel
    player_.update(dt, targetBaseSpeed, preCeilingBlocked);

    // 3. Acumula distancia percorrida pela tutora
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }

    // 4. Avalia colisoes 3D com classificacao especifica da Tutora (NARROW_PASSAGE = Major!)
    collision_.evaluatePlayerStep(
        prevPlayerBounds,
        player_.bounds(),
        player_.standingBounds(),
        world_,
        lastCollisionResult_,
        CharacterType::Owner,
        player_.profile().duckHeight
    );

    // 5. Resolucao deterministica de gravidade (Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            const CollisionSeverity sev = lastCollisionResult_.enteredObstacles[i].severity;
            if (sev == CollisionSeverity::Major) {
                ++majorHits;
            } else if (sev == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        totalCollisions_ += static_cast<int>(lastCollisionResult_.enteredObstacles.size());

        if (majorHits > 0) {
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            const bool alreadyVulnerable = player_.isVulnerable();
            player_.applyMinorCollision();
            if (alreadyVulnerable || minorHits >= 2) {
                triggerGameOver(GameOverReason::RepeatedMinorCollision);
                return;
            }
        }
    }

    // 6. Coleta de petiscos armazenaveis (inventario ate kRescueMaxTreats = 5;
    //    quando cheio, o item ainda e recolhido e contabilizado em treatsCollectedTotal_
    //    sem ultrapassar o limite do inventario)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        biscuitsCollected_ += lastCollisionResult_.biscuitsCollected;
        treatsCollectedTotal_ += lastCollisionResult_.biscuitsCollected;
        bool addedAny = false;
        for (int i = 0; i < lastCollisionResult_.biscuitsCollected; ++i) {
            if (player_.addTreat()) {
                addedAny = true;
            }
        }
        char msg[96];
        if (addedAny) {
            std::snprintf(
                msg, sizeof(msg),
                "Petisco coletado! (%d/%d)",
                player_.treatInventory(),
                config::kRescueMaxTreats
            );
        } else {
            std::snprintf(
                msg, sizeof(msg),
                "Inventario de petiscos cheio (%d/%d)!",
                player_.treatInventory(),
                config::kRescueMaxTreats
            );
        }
        setRescueFeedback(msg);
    }

    // 7. Atualiza DogAI autonoma (FSM 5 estados: RUNNING, AVOIDING, ESCAPING, ATTRACTED, CAUGHT)
    dogAI_.update(dt, player_, world_, diff);

    // 8. Verifica derrota por fuga excessiva do cachorro (> 40m)
    const float currentGap = chaseDistance();
    if (currentGap > config::kRescueMaxEscapeDistance) {
        triggerGameOver(GameOverReason::DogEscaped);
        return;
    }

    // 9. Recicla segmentos considerando ambas as entidades (dogAI a frente, tutora atras)
    world_.update(player_.position().z, dogAI_.position().z, diff);

    // 10. Atualiza camera vinculada a tutora
    camera_.update(dt, player_.position());
}

bool Game::movePlayerLeft() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.moveLeft();
}

bool Game::movePlayerRight() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.moveRight();
}

bool Game::jumpPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.jump();
}

bool Game::duckOrFastFallPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    if (player_.isGrounded()) {
        return player_.startDuck();
    }
    return player_.triggerFastFall();
}

bool Game::activateMischiefMode() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Escape) {
        return false;
    }
    return player_.activateMischiefMode();
}

bool Game::offerTreat() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    if (player_.treatInventory() <= 0) {
        setRescueFeedback("Sem petiscos! Colete ossinhos na pista.");
        return false;
    }

    if (player_.treatCooldownRemaining() > 0.0f) {
        char msg[96];
        std::snprintf(
            msg, sizeof(msg),
            "Petiscos em recarga (%.1fs)!",
            static_cast<double>(player_.treatCooldownRemaining())
        );
        setRescueFeedback(msg);
        return false;
    }

    if (dogAI_.isAttracted()) {
        setRescueFeedback("O cachorro ja esta atraido por um petisco!");
        return false;
    }

    if (!isDogWithinTreatRange()) {
        setRescueFeedback("Cachorro fora do alcance (max 20m)! Petisco mantido.");
        return false;
    }

    // Consome o petisco somente quando todos os requisitos sao validos
    if (!player_.consumeTreat()) {
        return false;
    }

    if (!dogAI_.applyTreatAttraction(config::kRescueTreatAttractDuration)) {
        return false;
    }

    ++treatsUsedTotal_;
    setRescueFeedback("Petisco oferecido! Cachorro atraido (-35% vel por 2s)!");
    return true;
}

bool Game::attemptManualCapture() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    // Estado fisico de tropeco/recuperacao impede acao de captura
    if (player_.isRecovering()) {
        setRescueFeedback("Recuperando do tropeco! Aguarde para capturar.");
        return false;
    }

    player_.triggerCaptureAnim();

    bool blockedByObstacle = false;
    if (canCaptureDogNow(&blockedByObstacle)) {
        dogAI_.markCaught();
        triggerVictory();
        return true;
    }

    if (blockedByObstacle) {
        setRescueFeedback("Obstaculo bloqueando o alcance da captura!");
    } else {
        setRescueFeedback("Aproxime-se na mesma faixa para capturar [F]!");
    }
    return false;
}

void Game::setState(GameState state) {
    if (state_ != state) {
        state_ = state;
        timestep_.resetAccumulator();
    }
}

void Game::togglePause() {
    if (state_ == GameState::Playing) {
        state_ = GameState::Paused;
        timestep_.resetAccumulator();
    } else if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
        timestep_.resetAccumulator();
    }
}

CameraMode Game::cycleCameraMode() {
    const CameraMode next = camera_.cycleMode();
    if (state_ != GameState::Playing) {
        camera_.snapToTarget(player_.position());
    }
    return next;
}

void Game::setCameraMode(CameraMode mode) {
    camera_.setMode(mode);
    if (state_ != GameState::Playing) {
        camera_.snapToTarget(player_.position());
    }
}

void Game::toggleLighting() {
    renderOptions_.lightingEnabled = !renderOptions_.lightingEnabled;
}

void Game::toggleShadingMode() {
    renderOptions_.smoothShading = !renderOptions_.smoothShading;
}

void Game::toggleDebugOverlay() {
    renderOptions_.debugOverlay = !renderOptions_.debugOverlay;
}

void Game::onViewportResized(int width, int height) {
    if (width > 0 && height > 0) {
        camera_.setAspect(static_cast<float>(width) / static_cast<float>(height));
    }
}

void Game::onWindowMinimized() {
    timestep_.resetAccumulator();
}

CharacterType Game::controlledCharacter() const {
    return (gameMode_ == GameMode::Rescue)
        ? CharacterType::Owner
        : CharacterType::Dog;
}

ProxyEntityState Game::ownerProxy() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.proxySnapshot();
    }
    return owner_.proxySnapshot();
}

float Game::chaseDistance() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.position().z - dogAI_.position().z;
    }
    return owner_.position().z - player_.position().z;
}

float Game::lateralDistance() const {
    if (gameMode_ == GameMode::Rescue) {
        return std::fabs(player_.position().x - dogAI_.position().x);
    }
    return std::fabs(owner_.position().x - player_.position().x);
}

bool Game::isDogWithinTreatRange() const {
    if (gameMode_ != GameMode::Rescue) {
        return false;
    }
    const float dz = player_.position().z - dogAI_.position().z;
    return dz >= -2.0f && dz <= config::kRescueTreatRange;
}

bool Game::canCaptureDogNow(bool* outBlockedByObstacle) const {
    if (outBlockedByObstacle != nullptr) {
        *outBlockedByObstacle = false;
    }
    if (gameMode_ != GameMode::Rescue || state_ != GameState::Playing) {
        return false;
    }
    if (player_.isRecovering() || dogAI_.state() == DogState::Caught) {
        return false;
    }

    const Vec3& ownerPos = player_.position();
    const Vec3& dogPos = dogAI_.position();

    const float dz = ownerPos.z - dogPos.z;
    if (dz < config::kRescueCaptureRearLimit || dz > config::kRescueCaptureDistance) {
        return false;
    }

    const float dx = std::fabs(ownerPos.x - dogPos.x);
    if (dx > config::kRescueCaptureLateralTolerance) {
        return false;
    }

    const float dy = std::fabs(ownerPos.y - dogPos.y);
    if (dy > config::kRescueCaptureHeightTolerance) {
        return false;
    }

    // Impede captura atraves de obstaculos solidos (incluindo carros, cercas e portoes)
    if (collision_.hasSolidObstacleBetween(ownerPos, dogPos, world_)) {
        if (outBlockedByObstacle != nullptr) {
            *outBlockedByObstacle = true;
        }
        return false;
    }

    return true;
}

int Game::score() const {
    const int distancePts = static_cast<int>(std::floor(distanceTraveled_));
    const int total = distancePts + biscuitsCollected_ * config::kBiscuitScorePoints;
    return (total > 0) ? total : 0;
}

float Game::difficultyFactor() const {
    if (config::kMaxDifficultyDistance <= kEpsilon) {
        return 0.0f;
    }
    return clamp(distanceTraveled_ / config::kMaxDifficultyDistance, 0.0f, 1.0f);
}

float Game::progressiveBaseSpeed() const {
    if (gameMode_ == GameMode::Rescue) {
        return lerp(config::kRescueOwnerInitialSpeed, config::kRescueOwnerMaxBaseSpeed, difficultyFactor());
    }
    return lerp(config::kPlayerInitialSpeed, config::kPlayerMaxBaseSpeed, difficultyFactor());
}

DogRenderState Game::dogRenderState() const {
    const DogAppearance& appearance = selectedDogAppearance();
    DogRenderState st;
    st.breed = appearance.breed;
    st.primaryColor = appearance.primaryColor;
    st.secondaryColor = appearance.secondaryColor;
    st.accentColor = appearance.accentColor;
    st.collarColor = appearance.collarColor;
    st.modelScale = appearance.modelScale;
    st.modelRotationDeg = appearance.modelRotationDeg;

    if (gameMode_ == GameMode::Escape) {
        st.position = player_.position();
        st.verticalVelocity = player_.verticalVelocity();
        st.leanDegrees = player_.leanDegrees();
        st.animPhase = player_.animPhase();
        st.tailPhase = player_.tailPhase();
        st.grounded = player_.isGrounded();
        st.ducking = player_.isDucking();
        st.recovering = player_.isRecovering();
        st.penaltyTimer = player_.penaltyTimeRemaining();
        st.vulnerable = player_.isVulnerable();
        st.vulnerabilityTimer = player_.vulnerabilityTimeRemaining();
        st.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();
        st.mischiefActive = player_.isMischiefActive();
    } else {
        st.position = dogAI_.position();
        st.verticalVelocity = 0.0f;
        st.leanDegrees = dogAI_.leanDegrees();
        st.animPhase = dogAI_.animPhase();
        st.tailPhase = dogAI_.tailPhase();
        st.grounded = true;
        st.ducking = false;
        st.recovering = dogAI_.isRecoveringFromCollision();
        st.penaltyTimer = dogAI_.collisionRecoverTimeRemaining();
        st.attracted = dogAI_.isAttracted();
        st.attractedTimer = dogAI_.attractedTimeRemaining();
        st.escaping = (dogAI_.state() == DogState::Escaping);
        st.caught = (dogAI_.state() == DogState::Caught);
    }
    return st;
}

OwnerRenderState Game::ownerRenderState() const {
    OwnerRenderState st;
    if (gameMode_ == GameMode::Escape) {
        st.position = owner_.position();
        st.verticalVelocity = 0.0f;
        st.leanDegrees = owner_.leanDegrees();
        st.animPhase = owner_.animPhase();
        st.grounded = true;
        st.sliding = false;
        st.recovering = (owner_.state() == OwnerState::Recover);
        st.recoverTimer = owner_.recoverTimeRemaining();
        st.approaching = (owner_.state() == OwnerState::Approach);
        st.capturing = (owner_.state() == OwnerState::Capture);
    } else {
        st.position = player_.position();
        st.verticalVelocity = player_.verticalVelocity();
        st.leanDegrees = player_.leanDegrees();
        st.animPhase = player_.animPhase();
        st.grounded = player_.isGrounded();
        st.sliding = player_.isDucking();
        st.recovering = player_.isRecovering();
        st.recoverTimer = player_.penaltyTimeRemaining();
        st.vulnerable = player_.isVulnerable();
        st.vulnerabilityTimer = player_.vulnerabilityTimeRemaining();
        st.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();
        st.capturing = player_.isCaptureAnimActive() || (state_ == GameState::Victory);
        st.celebrating = (state_ == GameState::Victory);
    }
    return st;
}

AABB Game::dogBounds() const {
    if (gameMode_ == GameMode::Rescue) {
        return dogAI_.bounds();
    }
    return player_.bounds();
}

AABB Game::ownerBounds() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.bounds();
    }
    return owner_.bounds();
}

DebugHudSnapshot Game::hudSnapshot() const {
    DebugHudSnapshot snap;
    snap.gameMode = gameMode_;
    snap.controlledCharacter = controlledCharacter();
    snap.gameState = state_;
    snap.gameOverReason = gameOverReason_;
    snap.isNewRecord = isNewRecord_;
    snap.menuScreen = menuScreen_;
    snap.showMenuInstructions = (menuScreen_ == MenuScreen::Instructions);
    snap.menuSelectedOption = menuSelectedOption_;
    snap.modeSelectedOption = modeSelectedOption_;

    const DogAppearance& dogApp = selectedDogAppearance();
    snap.selectedDogBreed = dogApp.breed;
    const int selIdx = dogCatalog_.selectableIndexOf(dogApp.breed);
    snap.selectedDogIndex = (selIdx >= 0) ? selIdx : 0;
    const std::size_t selCount = dogCatalog_.selectableCount();
    snap.selectableDogCount = (selCount > 0) ? static_cast<int>(selCount) : 1;
    std::snprintf(snap.selectedDogName, sizeof(snap.selectedDogName), "%s", dogApp.displayName.c_str());
    std::snprintf(snap.selectedDogDescription, sizeof(snap.selectedDogDescription), "%s", dogApp.description.c_str());
    std::snprintf(snap.selectedDogModelPath, sizeof(snap.selectedDogModelPath), "%s", dogApp.modelPath.c_str());

    snap.renderOptions = renderOptions_;
    snap.cameraMode = camera_.mode();
    snap.fps = smoothedFps_;

    snap.playerPosition = player_.position();
    snap.playerSpeed = player_.longitudinalSpeed();
    snap.playerLane = player_.currentLane();
    snap.playerTargetLane = player_.targetLane();
    snap.playerGrounded = player_.isGrounded();
    snap.playerDucking = player_.isDucking();
    snap.playerRecovering = player_.isRecovering();
    snap.penaltyTimeRemaining = player_.penaltyTimeRemaining();
    snap.playerVulnerable = player_.isVulnerable();
    snap.vulnerabilityTimeRemaining = player_.vulnerabilityTimeRemaining();
    snap.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();

    snap.ownerPosition = owner_.position();
    snap.ownerSpeed = owner_.longitudinalSpeed();
    snap.ownerLane = owner_.currentLane();
    snap.ownerTargetLane = owner_.targetLane();
    snap.ownerState = owner_.state();
    snap.ownerRecoverTimer = owner_.recoverTimeRemaining();
    snap.ownerHasDetectedObstacle = owner_.hasDetectedObstacle();
    snap.ownerDetectedObstacleType = owner_.detectedObstacleType();
    snap.ownerDetectedObstacleDistance = owner_.detectedObstacleDistance();

    snap.dogAiPosition = dogAI_.position();
    snap.dogAiSpeed = dogAI_.longitudinalSpeed();
    snap.dogAiLane = dogAI_.currentLane();
    snap.dogAiTargetLane = dogAI_.targetLane();
    snap.dogAiState = dogAI_.state();
    snap.dogAiEscapeTimer = dogAI_.escapeTimeRemaining();
    snap.dogAiEscapeCooldown = dogAI_.escapeCooldownRemaining();
    snap.dogAiAttractedTimer = dogAI_.attractedTimeRemaining();
    snap.dogAiRecoverTimer = dogAI_.collisionRecoverTimeRemaining();
    snap.dogAiHasDetectedObstacle = dogAI_.hasDetectedObstacle();
    snap.dogAiDetectedObstacleType = dogAI_.detectedObstacleType();
    snap.dogAiDetectedObstacleDistance = dogAI_.detectedObstacleDistance();

    snap.chaseDistance = chaseDistance();
    snap.lateralDistance = lateralDistance();
    snap.ownerDangerClose = (gameMode_ == GameMode::Escape) &&
        (snap.chaseDistance <= config::kDangerChaseDistance);

    snap.distanceTraveled = distanceTraveled_;
    snap.biscuitsCollected = biscuitsCollected_;
    snap.score = score();
    snap.highScore = highScore_.bestScore();
    snap.energy = player_.energy();
    snap.maxEnergy = config::kEnergyMax;
    snap.mischiefReady = player_.isMischiefReady();
    snap.mischiefActive = player_.isMischiefActive();
    snap.mischiefTimeRemaining = player_.mischiefTimeRemaining();
    snap.difficultyFactor = difficultyFactor();

    snap.matchElapsedTime = matchElapsedTime_;
    snap.treatInventory = player_.treatInventory();
    snap.treatMaxInventory = config::kRescueMaxTreats;
    snap.treatsCollectedTotal = treatsCollectedTotal_;
    snap.treatsUsedTotal = treatsUsedTotal_;
    snap.treatCooldownRemaining = player_.treatCooldownRemaining();
    snap.dogWithinTreatRange = isDogWithinTreatRange();
    snap.dogAttracted = dogAI_.isAttracted();

    bool blockedByObs = false;
    snap.canCaptureDog = canCaptureDogNow(&blockedByObs);
    snap.captureBlockedByObstacle = blockedByObs;
    snap.dogEscapeDanger = (gameMode_ == GameMode::Rescue) &&
        (snap.chaseDistance >= config::kRescueEscapeDangerDistance);
    snap.maxEscapeDistance = config::kRescueMaxEscapeDistance;
    snap.hasRescueRecord = rescueRecord_.hasRecord();
    snap.rescueBestTime = rescueRecord_.bestTimeSeconds();
    snap.rescueFeedbackTimer = rescueFeedbackTimer_;
    std::snprintf(
        snap.rescueFeedbackMessage,
        sizeof(snap.rescueFeedbackMessage),
        "%s",
        rescueFeedbackMessage_.c_str()
    );

    snap.activeSegments = world_.segmentCount();
    snap.recycledSegments = world_.recycledCount();
    snap.activeObstacles = world_.activeObstacleCount();
    snap.activeBiscuits = world_.totalUncollectedBiscuitCount();
    snap.totalCollisions = totalCollisions_;
    snap.ownerOutsideActiveWorld = world_.ownerOutsideActiveWorld();
    return snap;
}

void Game::resetMatchEntities(std::uint32_t seed) {
    timestep_.resetAll();
    collision_.reset();
    lastCollisionResult_.clear();

    gameOverReason_ = GameOverReason::None;
    isNewRecord_ = false;
    highScoreAtRunStart_ = highScore_.bestScore();
    hadRescueRecordAtRunStart_ = rescueRecord_.hasRecord();
    rescueBestTimeAtRunStart_ = rescueRecord_.bestTimeSeconds();

    distanceTraveled_ = 0.0f;
    matchElapsedTime_ = 0.0f;
    biscuitsCollected_ = 0;
    treatsCollectedTotal_ = 0;
    treatsUsedTotal_ = 0;
    totalCollisions_ = 0;
    biscuitAnimTime_ = 0.0f;
    rescueFeedbackTimer_ = 0.0f;
    rescueFeedbackMessage_.clear();

    if (gameMode_ == GameMode::Rescue) {
        player_.resetAs(CharacterType::Owner);
        dogAI_.reset(player_.position().z);
        owner_.reset(0.0f);
    } else {
        player_.resetAs(CharacterType::Dog);
        owner_.reset(player_.position().z);
        dogAI_.reset(0.0f);
    }

    world_.init(
        config::kSegmentCount,
        config::kSegmentLength,
        config::kInitialRearSegments,
        config::kRecycleBehindMargin,
        config::kMinForwardRunway,
        seed,
        gameMode_
    );

    camera_.setGameMode(gameMode_);
    camera_.reset(player_.position());
}

void Game::triggerGameOver(GameOverReason reason) {
    state_ = GameState::GameOver;
    gameOverReason_ = reason;
    timestep_.resetAccumulator();

    // No Modo Fuga, salva novo recorde de pontuacao; no Modo Resgate, derrotas NUNCA atualizam o melhor tempo
    if (gameMode_ == GameMode::Escape) {
        const int finalScore = score();
        if (highScore_.updateBestInMemory(finalScore)) {
            if (finalScore > highScoreAtRunStart_ && finalScore > 0) {
                isNewRecord_ = true;
            }
        }
    }
    saveDirtyRecords();
}

void Game::triggerVictory() {
    if (state_ == GameState::Victory) {
        return;
    }
    state_ = GameState::Victory;
    gameOverReason_ = GameOverReason::None;
    timestep_.resetAccumulator();

    if (gameMode_ == GameMode::Rescue) {
        if (rescueRecord_.updateBestTimeInMemory(matchElapsedTime_)) {
            if (!hadRescueRecordAtRunStart_ || matchElapsedTime_ < rescueBestTimeAtRunStart_) {
                isNewRecord_ = true;
            }
        }
    }
    saveDirtyRecords();
}

void Game::setRescueFeedback(const char* text) {
    if (text == nullptr) {
        rescueFeedbackMessage_.clear();
        rescueFeedbackTimer_ = 0.0f;
        return;
    }
    rescueFeedbackMessage_ = text;
    rescueFeedbackTimer_ = config::kRescueFeedbackDuration;
}

void Game::saveDirtyRecords() {
    if (highScore_.isDirty()) {
        highScore_.save();
    }
    if (rescueRecord_.isDirty()) {
        rescueRecord_.save();
    }
}

} // namespace paw
