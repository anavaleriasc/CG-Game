#include <array>
#include <chrono>

#include <GL/freeglut.h>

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
    std::array<bool, 256> normalKeyHeld;
    std::array<bool, 256> specialKeyHeld;

    AppContext()
        : game(),
          renderer(),
          lastTickTime(),
          clockInitialized(false),
          windowVisible(true),
          closing(false),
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
        gApp->game.shutdown();
        glutLeaveMainLoop();
    }
}

void onDisplay() {
    if (gApp == nullptr || gApp->closing || !gApp->windowVisible) {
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
        gApp->game.confirmDogSelection();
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
        } else if (key == 'a' && screen == paw::MenuScreen::DogSelect) {
            gApp->game.cycleSelectedDog(-1);
        } else if (key == 'd' && screen == paw::MenuScreen::DogSelect) {
            gApp->game.cycleSelectedDog(1);
        } else if (key == 'w') {
            gApp->game.menuMoveSelection(-1);
        } else if (key == 's') {
            gApp->game.menuMoveSelection(1);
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

    if (state == paw::GameState::GameOver || state == paw::GameState::Victory) {
        if (key == '\r' || key == '\n' || key == ' ' || key == 'r') {
            gApp->game.startGame();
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

    const paw::GameState state = gApp->game.state();
    if (state == paw::GameState::Menu) {
        const paw::MenuScreen screen = gApp->game.menuScreen();
        if (key == GLUT_KEY_UP) {
            gApp->game.menuMoveSelection(-1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_DOWN) {
            gApp->game.menuMoveSelection(1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_LEFT && screen == paw::MenuScreen::DogSelect) {
            gApp->game.cycleSelectedDog(-1);
            glutPostRedisplay();
        } else if (key == GLUT_KEY_RIGHT && screen == paw::MenuScreen::DogSelect) {
            gApp->game.cycleSelectedDog(1);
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

void onClose() {
    requestCleanExit();
}

} // namespace

int main(int argc, char** argv) {
    AppContext app;
    gApp = &app;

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
    glutCloseFunc(onClose);
    glutTimerFunc(16, onTimer, 0);

    glutMainLoop();

    app.game.shutdown();
    gApp = nullptr;
    return 0;
}
