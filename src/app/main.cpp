#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <GL/freeglut.h>

#include "assets/ImageLoader.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "graphics/Renderer.h"

namespace {

using SteadyClock = std::chrono::steady_clock;

struct AppContext {
    paw::Game game;
    paw::Renderer renderer;
    SteadyClock::time_point lastTickTime;
    bool clockInitialized;
    bool windowVisible;
    bool closing;
    bool visualReviewMode;
    bool visualReviewCompleted;
    std::string reviewTag;
    std::string reviewOutDir;
    std::array<bool, 256> normalKeyHeld;
    std::array<bool, 256> specialKeyHeld;

    AppContext()
        : game(),
          renderer(),
          lastTickTime(),
          clockInitialized(false),
          windowVisible(true),
          closing(false),
          visualReviewMode(false),
          visualReviewCompleted(false),
          reviewTag(),
          reviewOutDir(),
          normalKeyHeld(),
          specialKeyHeld() {
        normalKeyHeld.fill(false);
        specialKeyHeld.fill(false);
    }
};

AppContext* gApp = nullptr;

unsigned char normalizeAsciiKey(unsigned char key) {
    if (key >= 'A' && key <= 'Z') {
        return static_cast<unsigned char>(key - 'A' + 'a');
    }
    return key;
}

void requestCleanExit() {
    if (gApp != nullptr && !gApp->closing) {
        gApp->closing = true;
        gApp->renderer.shutdown();
        gApp->game.shutdown();
        glutLeaveMainLoop();
    }
}

void captureBackbufferBmp(const std::string& path, int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    glFinish();
    glReadBuffer(GL_FRONT);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, &rgb[0]);
    std::string err;
    if (!paw::saveBmp24(path, width, height, &rgb[0], &err)) {
        std::fprintf(stderr, "[VisualReview] Erro ao salvar %s: %s\n", path.c_str(), err.c_str());
    }
}

void runVisualReviewCaptureSequence() {
    if (gApp == nullptr || gApp->visualReviewCompleted) {
        return;
    }
    gApp->visualReviewCompleted = true;

    const int w = paw::config::kWindowWidth;
    const int h = paw::config::kWindowHeight;
    const std::string base = gApp->reviewOutDir + "/" + gApp->reviewTag;
    const std::uint32_t kReviewSeed = 20261208u;

    auto renderAndSave = [&](const std::string& suffix) {
        gApp->renderer.render(gApp->game);
        captureBackbufferBmp(base + "_" + suffix + ".bmp", w, h);
    };

    // 1. Escape mode - ground run (fixed seed, clear track + houses + obstacles + HUD)
    gApp->game.selectDogBreed(paw::DogBreed::Poodle);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Clara);
    gApp->game.setVerticalDebugCourseEnabled(false);
    gApp->game.setTrampolineDebugCourseEnabled(false);
    gApp->game.startGameWithSeed(paw::GameMode::Escape, kReviewSeed);
    for (int i = 0; i < 165; ++i) {
        if (gApp->game.state() != paw::GameState::Playing) {
            break;
        }
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("escape_ground");

    // 2. Benchmark 120 real OpenGL rendered frames in Escape mode
    std::vector<double> frameMs;
    frameMs.reserve(120u);
    for (int i = 0; i < 120; ++i) {
        const SteadyClock::time_point t0 = SteadyClock::now();
        if (gApp->game.state() == paw::GameState::Playing) {
            gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
        }
        gApp->renderer.render(gApp->game);
        glFinish();
        const SteadyClock::time_point t1 = SteadyClock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        frameMs.push_back(ms);
    }

    double sumMs = 0.0;
    for (std::size_t i = 0; i < frameMs.size(); ++i) {
        sumMs += frameMs[i];
    }
    const double avgMs = frameMs.empty() ? 0.0 : (sumMs / static_cast<double>(frameMs.size()));
    const double avgFps = (avgMs > 1e-6) ? (1000.0 / avgMs) : 0.0;
    std::sort(frameMs.begin(), frameMs.end());
    const double p95Ms = frameMs.empty() ? 0.0 : frameMs[(frameMs.size() * 95u) / 100u];
    const paw::RenderFrameStats stats = gApp->renderer.lastFrameStats();

    {
        std::ofstream mf((base + "_metrics.txt").c_str(), std::ios::out);
        if (mf.is_open()) {
            mf << "tag=" << gApp->reviewTag << "\n"
               << "avg_fps=" << avgFps << "\n"
               << "avg_frame_ms=" << avgMs << "\n"
               << "p95_frame_ms=" << p95Ms << "\n"
               << "rendered_objects=" << stats.renderedObjects << "\n"
               << "culled_objects=" << stats.culledObjects << "\n"
               << "loaded_textures=" << stats.loadedTextures << "\n"
               << "loaded_models=" << stats.loadedModels << "\n"
               << "active_particles=" << stats.activeParticles << "\n";
        }
    }

    // 3. Escape mode - mid-jump shot
    gApp->game.startGameWithSeed(paw::GameMode::Escape, kReviewSeed);
    for (int i = 0; i < 95; ++i) {
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    gApp->game.jumpPlayer();
    for (int i = 0; i < 18; ++i) {
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("escape_jump");

    // 4. Escape mode - F4 vertical course on top of a parked truck
    gApp->game.setTrampolineDebugCourseEnabled(false);
    gApp->game.setVerticalDebugCourseEnabled(true);
    gApp->game.startGameWithSeed(paw::GameMode::Escape, kReviewSeed);
    for (int i = 0; i < 360; ++i) {
        if (gApp->game.state() != paw::GameState::Playing) {
            break;
        }
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
        if (gApp->game.player().isGrounded() && gApp->game.player().supportHeight() >= 2.0f) {
            break;
        }
    }
    renderAndSave("escape_truck");

    // 5. Escape mode - F5 trampoline course during boosted launch
    gApp->game.setVerticalDebugCourseEnabled(false);
    gApp->game.setTrampolineDebugCourseEnabled(true);
    gApp->game.startGameWithSeed(paw::GameMode::Escape, kReviewSeed);
    int postBoostSteps = 0;
    for (int i = 0; i < 420; ++i) {
        if (gApp->game.state() != paw::GameState::Playing) {
            break;
        }
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
        if (gApp->game.player().isBoostedJumping()) {
            ++postBoostSteps;
            if (postBoostSteps >= 22) {
                break;
            }
        }
    }
    renderAndSave("escape_trampoline");

    // 6. Rescue mode - Tutora chasing Bela
    gApp->game.setVerticalDebugCourseEnabled(false);
    gApp->game.setTrampolineDebugCourseEnabled(false);
    gApp->game.startGameWithSeed(paw::GameMode::Rescue, kReviewSeed);
    for (int i = 0; i < 140; ++i) {
        if (gApp->game.state() != paw::GameState::Playing) {
            break;
        }
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("rescue_mode");

    // 7. Rescue mode - mid-slide articulation check (Maya com rabo de cavalo)
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Maya);
    gApp->game.duckOrFastFallPlayer();
    for (int i = 0; i < 12; ++i) {
        if (gApp->game.state() != paw::GameState::Playing) {
            break;
        }
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("rescue_slide");

    // 8. Character select 3D showcase - todas as 4 tutoras + 4 racas em vista 3/4 frontal
    gApp->game.returnToMenu();
    gApp->game.openMenuScreen(paw::MenuScreen::DogSelect);
    gApp->game.selectDogBreed(paw::DogBreed::Poodle);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Clara);
    renderAndSave("select_clara");

    gApp->game.selectDogBreed(paw::DogBreed::Corgi);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Maya);
    renderAndSave("select_maya");

    gApp->game.selectDogBreed(paw::DogBreed::Husky);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Sofia);
    renderAndSave("select_sofia");

    gApp->game.selectDogBreed(paw::DogBreed::Beagle);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Lia);
    renderAndSave("select_lia");

    requestCleanExit();
}

void onDisplay() {
    if (gApp == nullptr || gApp->closing || !gApp->windowVisible) {
        return;
    }
    if (gApp->visualReviewMode && !gApp->visualReviewCompleted) {
        runVisualReviewCaptureSequence();
        return;
    }
    gApp->renderer.render(gApp->game);
}

void onReshape(int width, int height) {
    if (gApp == nullptr) {
        return;
    }
    if (width <= 0 || height <= 0) {
        gApp->windowVisible = false;
        gApp->game.onWindowMinimized();
        return;
    }

    const bool wasHidden = !gApp->windowVisible;
    gApp->windowVisible = true;
    if (wasHidden) {
        gApp->lastTickTime = SteadyClock::now();
    }
    gApp->renderer.reshape(width, height);
    gApp->game.onViewportResized(width, height);
}

void onVisibility(int state) {
    if (gApp == nullptr) {
        return;
    }
    const bool visible = (state == GLUT_VISIBLE);
    if (!visible) {
        gApp->windowVisible = false;
        gApp->game.onWindowMinimized();
        gApp->renderer.clearMouseCursor();
        gApp->normalKeyHeld.fill(false);
        gApp->specialKeyHeld.fill(false);
    } else {
        gApp->windowVisible = true;
        gApp->lastTickTime = SteadyClock::now();
    }
}

void onTimer(int /*value*/) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }

    const SteadyClock::time_point now = SteadyClock::now();
    if (!gApp->clockInitialized) {
        gApp->lastTickTime = now;
        gApp->clockInitialized = true;
    }

    const std::chrono::duration<float> elapsed = now - gApp->lastTickTime;
    gApp->lastTickTime = now;

    if (gApp->windowVisible) {
        gApp->game.advanceFrame(elapsed.count());
        glutPostRedisplay();
    } else {
        gApp->game.onWindowMinimized();
    }

    glutTimerFunc(16, onTimer, 0);
}

void activateMenuSelection() {
    if (gApp == nullptr) {
        return;
    }
    const paw::MenuScreen screen = gApp->game.menuScreen();
    if (screen == paw::MenuScreen::Main) {
        const int opt = gApp->game.menuSelectedOption();
        if (opt == 0) {
            gApp->game.openMenuScreen(paw::MenuScreen::ModeSelect);
        } else if (opt == 1) {
            gApp->game.openMenuScreen(paw::MenuScreen::Instructions);
        } else if (opt == 2) {
            gApp->game.openMenuScreen(paw::MenuScreen::Records);
        } else {
            requestCleanExit();
        }
    } else if (screen == paw::MenuScreen::ModeSelect) {
        gApp->game.confirmModeSelection();
    } else if (screen == paw::MenuScreen::DogSelect) {
        gApp->game.confirmDogSelection(true);
        gApp->lastTickTime = SteadyClock::now();
    } else {
        gApp->game.menuGoBack();
    }
}

void onKeyboard(unsigned char rawKey, int /*x*/, int /*y*/) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }

    const unsigned char key = normalizeAsciiKey(rawKey);
    // Bloqueia repeticao automatica do teclado (inclusive para captura F e petisco E)
    if (gApp->normalKeyHeld[key]) {
        return;
    }
    gApp->normalKeyHeld[key] = true;

    // Alternancia de camera disponivel em qualquer estado (3a Pessoa / Lateral / Longe)
    if (key == 'c') {
        gApp->game.cycleCameraMode();
        glutPostRedisplay();
        return;
    }

    const paw::GameState state = gApp->game.state();

    if (state == paw::GameState::Menu) {
        const paw::MenuScreen screen = gApp->game.menuScreen();
        if (key == 27) { // ESC
            if (screen != paw::MenuScreen::Main) {
                gApp->game.menuGoBack();
            } else {
                requestCleanExit();
                return;
            }
        } else if (key == 'm' && screen != paw::MenuScreen::Main) {
            gApp->game.menuGoBack();
        } else if (key == 'a') {
            gApp->game.menuMoveHorizontal(-1);
        } else if (key == 'd') {
            gApp->game.menuMoveHorizontal(1);
        } else if (key == 'w') {
            gApp->game.menuMoveVertical(-1);
        } else if (key == 's') {
            gApp->game.menuMoveVertical(1);
        } else if (key == 'i' && (screen == paw::MenuScreen::Main || screen == paw::MenuScreen::Instructions)) {
            gApp->game.toggleMenuInstructions();
        } else if (key == '\r' || key == '\n' || key == ' ') {
            activateMenuSelection();
            if (gApp->closing) {
                return;
            }
        }
        if (!gApp->closing) {
            glutPostRedisplay();
        }
        return;
    }

    if (state == paw::GameState::IntroCutscene) {
        if (key == ' ' || key == '\r' || key == '\n' || key == 27) {
            gApp->game.skipIntroCutscene();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
        } else if (key == 'm') {
            gApp->game.returnToMenu();
            glutPostRedisplay();
        }
        return;
    }

    if (state == paw::GameState::GameOver || state == paw::GameState::Victory) {
        if (key == '\r' || key == '\n' || key == ' ' || key == 'r') {
            gApp->game.startGameWithIntro();
            gApp->lastTickTime = SteadyClock::now();
        } else if (key == 'm' || key == 27) {
            gApp->game.returnToMenu();
        }
        glutPostRedisplay();
        return;
    }

    if (state == paw::GameState::Paused) {
        if (key == 'p' || key == 27) {
            gApp->game.togglePause();
            gApp->lastTickTime = SteadyClock::now();
        } else if (key == 'r') {
            gApp->game.reset();
            gApp->lastTickTime = SteadyClock::now();
        } else if (key == 'm') {
            gApp->game.returnToMenu();
        }
        glutPostRedisplay();
        return;
    }

    // GameState::Playing
    switch (key) {
        case 27: // ESC pausa a corrida sem encerrar acidentalmente
        case 'p':
            gApp->game.togglePause();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
            break;
        case 'a':
            gApp->game.movePlayerLeft();
            glutPostRedisplay();
            break;
        case 'd':
            gApp->game.movePlayerRight();
            glutPostRedisplay();
            break;
        case 'w':
        case ' ':
            gApp->game.jumpPlayer();
            glutPostRedisplay();
            break;
        case 's':
            gApp->game.duckOrFastFallPlayer();
            glutPostRedisplay();
            break;
        case 'e':
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.offerTreat();
            } else {
                gApp->game.activateMischiefMode();
            }
            glutPostRedisplay();
            break;
        case 'f':
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.attemptManualCapture();
                glutPostRedisplay();
            }
            break;
        case 'r':
            gApp->game.reset();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
            break;
        default:
            break;
    }
}

void onKeyboardUp(unsigned char rawKey, int /*x*/, int /*y*/) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }
    const unsigned char key = normalizeAsciiKey(rawKey);
    gApp->normalKeyHeld[key] = false;
}

void onSpecialKey(int key, int /*x*/, int /*y*/) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }

    if (key >= 0 && key < 256) {
        if (gApp->specialKeyHeld[static_cast<std::size_t>(key)]) {
            return;
        }
        gApp->specialKeyHeld[static_cast<std::size_t>(key)] = true;
    }

    // Atalhos tecnicos disponiveis em qualquer estado
    if (key == GLUT_KEY_F1) {
        gApp->game.toggleLighting();
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F2) {
        gApp->game.toggleShadingMode();
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F3) {
        gApp->game.toggleDebugOverlay();
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F4) {
        gApp->game.toggleVerticalDebugCourse();
        gApp->lastTickTime = SteadyClock::now();
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F5) {
        gApp->game.toggleTrampolineDebugCourse();
        gApp->lastTickTime = SteadyClock::now();
        glutPostRedisplay();
        return;
    }

    const paw::GameState state = gApp->game.state();
    if (state == paw::GameState::Menu) {
        if (key == GLUT_KEY_UP) {
            gApp->game.menuMoveVertical(-1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_DOWN) {
            gApp->game.menuMoveVertical(1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_LEFT) {
            gApp->game.menuMoveHorizontal(-1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_RIGHT) {
            gApp->game.menuMoveHorizontal(1);
            glutPostRedisplay();
        }
        return;
    }

    if (state != paw::GameState::Playing) {
        return;
    }

    switch (key) {
        case GLUT_KEY_LEFT:
            gApp->game.movePlayerLeft();
            glutPostRedisplay();
            break;
        case GLUT_KEY_RIGHT:
            gApp->game.movePlayerRight();
            glutPostRedisplay();
            break;
        case GLUT_KEY_UP:
            gApp->game.jumpPlayer();
            glutPostRedisplay();
            break;
        case GLUT_KEY_DOWN:
            gApp->game.duckOrFastFallPlayer();
            glutPostRedisplay();
            break;
        default:
            break;
    }
}

void onSpecialKeyUp(int key, int /*x*/, int /*y*/) {
    if (gApp == nullptr) {
        return;
    }
    if (key >= 0 && key < 256) {
        gApp->specialKeyHeld[static_cast<std::size_t>(key)] = false;
    }
}

void onPassiveMouseMotion(int x, int y) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }

    gApp->renderer.setMouseCursor(x, y);
    if (gApp->game.state() == paw::GameState::Playing ||
        gApp->game.state() == paw::GameState::IntroCutscene) {
        return;
    }

    const paw::HudHitAction hit = gApp->renderer.hitTestHud(gApp->game, x, y);
    if (gApp->game.state() == paw::GameState::Menu) {
        if (hit == paw::HudHitAction::MainPlay) {
            gApp->game.setMenuSelectedOption(0);
        } else if (hit == paw::HudHitAction::MainInstructions) {
            gApp->game.setMenuSelectedOption(1);
        } else if (hit == paw::HudHitAction::MainRecords) {
            gApp->game.setMenuSelectedOption(2);
        } else if (hit == paw::HudHitAction::MainExit) {
            gApp->game.setMenuSelectedOption(3);
        } else if (hit == paw::HudHitAction::ModeEscape) {
            gApp->game.setModeSelectedOption(0);
        } else if (hit == paw::HudHitAction::ModeRescue) {
            gApp->game.setModeSelectedOption(1);
        }
    }

    glutPostRedisplay();
}

void onMouseButton(int button, int state, int x, int y) {
    if (gApp == nullptr || gApp->closing) {
        return;
    }

    gApp->renderer.setMouseCursor(x, y);
    if (state != GLUT_DOWN) {
        return;
    }

    const paw::GameState gameState = gApp->game.state();

    if (gameState == paw::GameState::IntroCutscene) {
        if (button == GLUT_LEFT_BUTTON || button == GLUT_RIGHT_BUTTON) {
            gApp->game.skipIntroCutscene();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
        }
        return;
    }

    // Em partida: mouse como alternativa direta aos comandos E (esquerdo) e F (direito)
    if (gameState == paw::GameState::Playing) {
        if (button == GLUT_LEFT_BUTTON) {
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.offerTreat();
            } else {
                gApp->game.activateMischiefMode();
            }
            glutPostRedisplay();
        } else if (button == GLUT_RIGHT_BUTTON) {
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.attemptManualCapture();
                glutPostRedisplay();
            }
        }
        return;
    }

    // Roda do mouse no Menu (FreeGLUT: 3 = cima, 4 = baixo)
    if (gameState == paw::GameState::Menu && (button == 3 || button == 4)) {
        gApp->game.menuMoveSelection(button == 3 ? -1 : 1);
        glutPostRedisplay();
        return;
    }

    // Botao direito nas subtelas do Menu funciona como atalho intuitivo para Voltar
    if (button == GLUT_RIGHT_BUTTON &&
        gameState == paw::GameState::Menu &&
        gApp->game.menuScreen() != paw::MenuScreen::Main) {
        gApp->game.menuGoBack();
        glutPostRedisplay();
        return;
    }

    if (button != GLUT_LEFT_BUTTON) {
        return;
    }

    const paw::HudHitAction hit = gApp->renderer.hitTestHud(gApp->game, x, y);
    switch (hit) {
        case paw::HudHitAction::MainPlay:
            gApp->game.setMenuSelectedOption(0);
            gApp->game.openMenuScreen(paw::MenuScreen::ModeSelect);
            break;
        case paw::HudHitAction::MainInstructions:
            gApp->game.setMenuSelectedOption(1);
            gApp->game.openMenuScreen(paw::MenuScreen::Instructions);
            break;
        case paw::HudHitAction::MainRecords:
            gApp->game.setMenuSelectedOption(2);
            gApp->game.openMenuScreen(paw::MenuScreen::Records);
            break;
        case paw::HudHitAction::MainExit:
            gApp->game.setMenuSelectedOption(3);
            requestCleanExit();
            return;
        case paw::HudHitAction::ModeEscape:
            gApp->game.setModeSelectedOption(0);
            gApp->game.confirmModeSelection();
            break;
        case paw::HudHitAction::ModeRescue:
            gApp->game.setModeSelectedOption(1);
            gApp->game.confirmModeSelection();
            break;
        case paw::HudHitAction::DogPrev:
            gApp->game.setCharacterSelectFocus(0);
            gApp->game.cycleSelectedDog(-1);
            break;
        case paw::HudHitAction::DogNext:
            gApp->game.setCharacterSelectFocus(0);
            gApp->game.cycleSelectedDog(1);
            break;
        case paw::HudHitAction::OwnerPrev:
            gApp->game.setCharacterSelectFocus(1);
            gApp->game.cycleSelectedOwner(-1);
            break;
        case paw::HudHitAction::OwnerNext:
            gApp->game.setCharacterSelectFocus(1);
            gApp->game.cycleSelectedOwner(1);
            break;
        case paw::HudHitAction::DogConfirm:
            gApp->game.confirmDogSelection(true);
            gApp->lastTickTime = SteadyClock::now();
            break;
        case paw::HudHitAction::MenuBack:
            gApp->game.menuGoBack();
            break;
        case paw::HudHitAction::PauseResume:
            gApp->game.togglePause();
            gApp->lastTickTime = SteadyClock::now();
            break;
        case paw::HudHitAction::PauseRestart:
            gApp->game.reset();
            gApp->lastTickTime = SteadyClock::now();
            break;
        case paw::HudHitAction::PauseMenu:
            gApp->game.returnToMenu();
            break;
        case paw::HudHitAction::EndPlayAgain:
            gApp->game.startGameWithIntro();
            gApp->lastTickTime = SteadyClock::now();
            break;
        case paw::HudHitAction::EndMenu:
            gApp->game.returnToMenu();
            break;
        case paw::HudHitAction::None:
        default:
            return;
    }

    if (!gApp->closing) {
        glutPostRedisplay();
    }
}

void onClose() {
    requestCleanExit();
}

} // namespace

int main(int argc, char** argv) {
    AppContext app;
    gApp = &app;

    for (int i = 1; i + 2 < argc; ++i) {
        if (std::strcmp(argv[i], "--visual-review") == 0) {
            app.visualReviewMode = true;
            app.reviewTag = argv[i + 1];
            app.reviewOutDir = argv[i + 2];
            break;
        }
    }

    glutInit(&argc, argv);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(paw::config::kWindowWidth, paw::config::kWindowHeight);
    glutCreateWindow(paw::config::kWindowTitle);

    glutIgnoreKeyRepeat(1);

    app.game.init();
    app.renderer.init();
    app.renderer.reshape(paw::config::kWindowWidth, paw::config::kWindowHeight);
    app.game.onViewportResized(paw::config::kWindowWidth, paw::config::kWindowHeight);
    app.lastTickTime = SteadyClock::now();
    app.clockInitialized = true;

    glutDisplayFunc(onDisplay);
    glutReshapeFunc(onReshape);
    glutVisibilityFunc(onVisibility);
    glutKeyboardFunc(onKeyboard);
    glutKeyboardUpFunc(onKeyboardUp);
    glutSpecialFunc(onSpecialKey);
    glutSpecialUpFunc(onSpecialKeyUp);
    glutMouseFunc(onMouseButton);
    glutPassiveMotionFunc(onPassiveMouseMotion);
    glutMotionFunc(onPassiveMouseMotion);
    glutCloseFunc(onClose);
    glutTimerFunc(16, onTimer, 0);

    glutMainLoop();

    app.game.shutdown();
    gApp = nullptr;
    return 0;
}
