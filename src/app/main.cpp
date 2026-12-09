#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#else
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include "graphics/GlPlatform.h"

#include "assets/ImageLoader.h"
#include "audio/AudioManager.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "graphics/Renderer.h"

namespace {

using SteadyClock = std::chrono::steady_clock;

struct AppContext {
    paw::Game game;
    paw::Renderer renderer;
    paw::AudioManager audio;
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
          audio(),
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

void flushGameAudio() {
    if (gApp != nullptr && !gApp->closing) {
        gApp->audio.consumeAndPlay(gApp->game.mutableSoundEvents());
    }
}

void syncAudioFromGame() {
    if (gApp != nullptr && !gApp->closing) {
        gApp->audio.setVolume(gApp->game.audioVolume());
        gApp->audio.setMuted(gApp->game.isAudioMuted());
    }
}

void requestCleanExit() {
    if (gApp != nullptr && !gApp->closing) {
        gApp->closing = true;
        gApp->audio.shutdown();
        gApp->renderer.shutdown();
        gApp->game.shutdown();
#if PAW_HAS_FREEGLUT
        glutLeaveMainLoop();
#else
        std::exit(0);
#endif
    }
}

bool dirOrFileExists(const std::string& path) {
#ifdef _WIN32
    struct _stat st;
    return ::_stat(path.c_str(), &st) == 0;
#else
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
#endif
}

std::string parentDirectory(const std::string& path) {
    const std::size_t sep = path.find_last_of("/\\");
    if (sep == std::string::npos) {
        return std::string();
    }
    if (sep == 0u) {
        return path.substr(0u, 1u);
    }
    return path.substr(0u, sep);
}

std::string resolveExecutablePath(const char* argv0) {
#if defined(__APPLE__)
    uint32_t size = 0u;
    (void)_NSGetExecutablePath(nullptr, &size);
    if (size > 0u) {
        std::vector<char> buf(size + 1u, '\0');
        if (_NSGetExecutablePath(&buf[0], &size) == 0) {
            return std::string(&buf[0]);
        }
    }
#elif !defined(_WIN32)
    char buf[PATH_MAX];
    const ssize_t len = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1u);
    if (len > 0) {
        buf[len] = '\0';
        return std::string(buf);
    }
#endif
    return (argv0 != nullptr) ? std::string(argv0) : std::string();
}

void ensureProjectRootWorkingDir(const char* argv0) {
    if (dirOrFileExists("assets/fonts/NotoSans-Regular.ttf") || dirOrFileExists("assets")) {
        return;
    }

    const std::string exePath = resolveExecutablePath(argv0);
    const std::string exeDir = parentDirectory(exePath);
    if (exeDir.empty()) {
        return;
    }

    const std::string candidates[] = {
        exeDir,
        exeDir + "/..",
        exeDir + "/../Resources",
        exeDir + "/../..",
        exeDir + "/../../.."
    };
    for (std::size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        const std::string assetsPath = candidates[i] + "/assets";
        if (dirOrFileExists(assetsPath)) {
#ifdef _WIN32
            ::_chdir(candidates[i].c_str());
#else
            if (::chdir(candidates[i].c_str()) == 0) {
                return;
            }
#endif
            return;
        }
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

    // 9. Quebra do escudo em obstaculo de Game Over: fumaca na tela + pista limpa por 5s
    gApp->game.selectDogBreed(paw::DogBreed::Poodle);
    gApp->game.selectOwnerAvatar(paw::OwnerAvatar::Clara);
    gApp->game.startGameWithSeed(paw::GameMode::Escape, kReviewSeed);
    for (int i = 0; i < 60; ++i) {
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    gApp->game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::ProtectiveCollar);
    gApp->game.mutableWorldForTest().addManualObstacle(
        paw::World::createCanonicalObstacle(
            99001u,
            paw::ObstacleType::HighBlocking,
            paw::ObstacleVisualStyle::HighBarrier,
            gApp->game.player().currentLane(),
            gApp->game.player().position().z - 1.2f,
            paw::GameMode::Escape
        )
    );
    for (int i = 0; i < 12; ++i) {
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("shield_smoke");
    for (int i = 0; i < 75; ++i) {
        gApp->game.fixedUpdate(paw::config::kFixedTimeStep);
    }
    renderAndSave("shield_clear_road");

    requestCleanExit();
}

// APRESENTACAO - Separacao entre simular e desenhar.
// Este callback apenas solicita a imagem do estado atual. O tempo do jogo avanca
// em onTimer -> Game::advanceFrame; redesenhar a janela nao acelera a corrida.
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

// APRESENTACAO - Entrada do loop do jogo.
// Medimos o tempo real desde a chamada anterior e o entregamos ao acumulador de
// passo fixo. O timer de 16 ms agenda trabalho, mas nao garante exatamente 60 FPS.
// Depois da simulacao, os eventos de audio sao consumidos e pedimos um novo quadro.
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
        gApp->audio.update(elapsed.count());
        gApp->audio.consumeAndPlay(gApp->game.mutableSoundEvents());
        glutPostRedisplay();
    } else {
        gApp->game.onWindowMinimized();
    }

    glutTimerFunc(16, onTimer, 0);
}

void ensureDirRecursive(const std::string& dirPath) {
    if (dirPath.empty()) {
        return;
    }
    std::string current;
    for (std::size_t i = 0; i < dirPath.size(); ++i) {
        current.push_back(dirPath[i]);
        if (dirPath[i] == '/' || dirPath[i] == '\\' || i + 1 == dirPath.size()) {
            if (!current.empty() && current != "/" && current != "\\") {
#ifdef _WIN32
                (void)::_mkdir(current.c_str());
#else
                (void)::mkdir(current.c_str(), 0755);
#endif
            }
        }
    }
}

bool captureBackbufferToBmp(AppContext& app, const std::string& filePath) {
    const int w = app.renderer.viewportWidth();
    const int h = app.renderer.viewportHeight();
    if (w <= 0 || h <= 0) {
        return false;
    }

    app.renderer.renderNoSwap(app.game);
    glFinish();

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    std::vector<std::uint8_t> rgb(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 3u);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, &rgb[0]);
    glutSwapBuffers();

    const std::size_t rowBytes = static_cast<std::size_t>(w) * 3u;
    const std::size_t paddedRowBytes = (rowBytes + 3u) & ~static_cast<std::size_t>(3u);
    const std::size_t imageBytes = paddedRowBytes * static_cast<std::size_t>(h);
    const std::uint32_t fileSize = static_cast<std::uint32_t>(54u + imageBytes);

    std::uint8_t header[54];
    std::memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    header[2] = static_cast<std::uint8_t>(fileSize & 0xFFu);
    header[3] = static_cast<std::uint8_t>((fileSize >> 8) & 0xFFu);
    header[4] = static_cast<std::uint8_t>((fileSize >> 16) & 0xFFu);
    header[5] = static_cast<std::uint8_t>((fileSize >> 24) & 0xFFu);
    header[10] = 54;
    header[14] = 40;
    const std::uint32_t uw = static_cast<std::uint32_t>(w);
    const std::uint32_t uh = static_cast<std::uint32_t>(h);
    header[18] = static_cast<std::uint8_t>(uw & 0xFFu);
    header[19] = static_cast<std::uint8_t>((uw >> 8) & 0xFFu);
    header[20] = static_cast<std::uint8_t>((uw >> 16) & 0xFFu);
    header[21] = static_cast<std::uint8_t>((uw >> 24) & 0xFFu);
    header[22] = static_cast<std::uint8_t>(uh & 0xFFu);
    header[23] = static_cast<std::uint8_t>((uh >> 8) & 0xFFu);
    header[24] = static_cast<std::uint8_t>((uh >> 16) & 0xFFu);
    header[25] = static_cast<std::uint8_t>((uh >> 24) & 0xFFu);
    header[26] = 1;
    header[28] = 24;

    std::ofstream out(filePath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(header), 54);

    // GL_RGB vem bottom-up (y=0 na base), compativel direto com BMP; converte RGB -> BGR
    std::vector<std::uint8_t> row(paddedRowBytes, 0u);
    for (int y = 0; y < h; ++y) {
        const std::size_t srcBase = static_cast<std::size_t>(y) * rowBytes;
        for (int x = 0; x < w; ++x) {
            const std::size_t sx = srcBase + static_cast<std::size_t>(x) * 3u;
            const std::size_t dx = static_cast<std::size_t>(x) * 3u;
            row[dx + 0u] = rgb[sx + 2u];
            row[dx + 1u] = rgb[sx + 1u];
            row[dx + 2u] = rgb[sx + 0u];
        }
        out.write(reinterpret_cast<const char*>(&row[0]), static_cast<std::streamsize>(paddedRowBytes));
    }
    out.close();
    return out.good();
}

void runShowcaseCapture(AppContext& app, const std::string& outDir) {
    ensureDirRecursive(outDir);
#ifdef __APPLE__
    glutCheckLoop();
    glutCheckLoop();
#else
    glutMainLoopEvent();
    glutMainLoopEvent();
#endif

    // 1. Tela inicial
    app.game.returnToMenu();
    app.game.openMenuScreen(paw::MenuScreen::Main);
    captureBackbufferToBmp(app, outDir + "/01_start_menu.bmp");

    // Selecao de modo e pagina dedicada de personagens
    app.game.openMenuScreen(paw::MenuScreen::ModeSelect);
    captureBackbufferToBmp(app, outDir + "/02_mode_select.bmp");
    app.game.openMenuScreen(paw::MenuScreen::CharacterSelect);
    captureBackbufferToBmp(app, outDir + "/02b_character_select.bmp");

    // Instrucoes (3 abas ilustradas)
    app.game.openMenuScreen(paw::MenuScreen::Instructions);
    app.game.setInstructionsTab(0);
    captureBackbufferToBmp(app, outDir + "/02_instructions_tab1_controls.bmp");
    app.game.setInstructionsTab(1);
    captureBackbufferToBmp(app, outDir + "/03_instructions_tab2_escape.bmp");
    app.game.setInstructionsTab(2);
    captureBackbufferToBmp(app, outDir + "/04_instructions_tab3_rescue.bmp");

    // 5. Conquistas & 6. Recordes
    app.game.openMenuScreen(paw::MenuScreen::Achievements);
    captureBackbufferToBmp(app, outDir + "/05_achievements_screen.bmp");
    app.game.openMenuScreen(paw::MenuScreen::Records);
    captureBackbufferToBmp(app, outDir + "/06_records_screen.bmp");

    // 7. Cutscene inicial com borboleta perto do cachorro e ruptura da coleira
    app.game.startGameWithSeedAndIntro(paw::GameMode::Escape, 20262u);
    for (int i = 0; i < 140; ++i) { // ~2.33s: borboleta bem visivel ao lado do cachorro
        app.game.advanceFrame(paw::config::kFixedTimeStep);
    }
    captureBackbufferToBmp(app, outDir + "/07_intro_cutscene_butterfly.bmp");
    for (int i = 0; i < 66; ++i) { // ~3.43s: cachorro soltando-se para perseguir a borboleta
        app.game.advanceFrame(paw::config::kFixedTimeStep);
    }
    captureBackbufferToBmp(app, outDir + "/07b_intro_cutscene_breakfree.bmp");

    // 8. Modo Fuga: Onboarding guiado + power-ups + combo + area [E] destacada
    app.game.startGameWithSeed(paw::GameMode::Escape, 20262u);
    app.game.enableOnboardingForRun(true);
    app.game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::ProtectiveCollar);
    app.game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperJumpBoots);
    app.game.mutablePlayerForTest().activatePowerUp(paw::PowerUpType::SuperScent);
    app.game.mutablePlayerForTest().addEnergy(72.0f);
    for (int i = 0; i < 36; ++i) {
        app.game.advanceFrame(paw::config::kFixedTimeStep);
    }
    captureBackbufferToBmp(app, outDir + "/08_escape_onboarding_and_powerups.bmp");

    // 9. Modo Resgate: Dock interativo [E]/[T]/[Q]/[F] + DogAI + tutora
    app.game.startGameWithSeed(paw::GameMode::Rescue, 20262u);
    app.game.skipOnboarding();
    for (int i = 0; i < 3; ++i) {
        app.game.mutablePlayerForTest().addTreat();
    }
    for (int i = 0; i < 2; ++i) {
        app.game.mutablePlayerForTest().addFavoriteToy();
    }
    for (int i = 0; i < 75; ++i) {
        app.game.advanceFrame(paw::config::kFixedTimeStep);
    }
    app.game.useFavoriteToy();
    captureBackbufferToBmp(app, outDir + "/09_rescue_hud_and_skills.bmp");

    // 10. Tela de fim de partida (Jogar novamente + Missoes da partida)
    app.game.startGameWithSeed(paw::GameMode::Escape, 20262u);
    app.game.skipOnboarding();
    app.game.mutablePlayerForTest().addEnergy(100.0f);
    app.game.activateMischiefMode();
    for (int i = 0; i < 45; ++i) {
        app.game.advanceFrame(paw::config::kFixedTimeStep);
    }
    app.game.setState(paw::GameState::GameOver);
    for (int i = 0; i < 70; ++i) {
        app.game.advanceFrame(0.035f);
    }
    captureBackbufferToBmp(app, outDir + "/10_end_screen_summary.bmp");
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
            gApp->game.openMenuScreen(paw::MenuScreen::CharacterSelect);
        } else if (opt == 2) {
            gApp->game.openMenuScreen(paw::MenuScreen::Instructions);
        } else if (opt == 3) {
            gApp->game.openMenuScreen(paw::MenuScreen::Skills);
        } else if (opt == 4) {
            gApp->game.openMenuScreen(paw::MenuScreen::Records);
        } else if (opt == 5) {
            gApp->game.openMenuScreen(paw::MenuScreen::Achievements);
        } else {
            gApp->game.requestExitConfirmation();
        }
    } else if (screen == paw::MenuScreen::ModeSelect) {
        gApp->game.startSelectedMode();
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

    // Controle global de volume e mudo disponivel em qualquer estado
    if (key == 'm') {
        const bool muted = gApp->game.toggleAudioMute();
        syncAudioFromGame();
        std::printf("[Audio] %s\n", muted ? "Mudo ativado" : "Som ativado");
        glutPostRedisplay();
        return;
    }
    if (key == '-' || key == '_' || key == '[') {
        gApp->game.stepAudioVolumeDown();
        syncAudioFromGame();
        (void)gApp->audio.play(paw::SoundId::UiNavigate);
        std::printf("[Audio] Volume: %d%%\n", gApp->game.audioVolumePercent());
        glutPostRedisplay();
        return;
    }
    if (key == '+' || key == '=' || key == ']') {
        gApp->game.stepAudioVolumeUp();
        syncAudioFromGame();
        (void)gApp->audio.play(paw::SoundId::UiNavigate);
        std::printf("[Audio] Volume: %d%%\n", gApp->game.audioVolumePercent());
        glutPostRedisplay();
        return;
    }

    const paw::GameState state = gApp->game.state();

    if (state == paw::GameState::Menu) {
        const paw::MenuScreen screen = gApp->game.menuScreen();
        if (key == 27) { // ESC
            if (gApp->game.exitConfirmationOpen() ||
                screen != paw::MenuScreen::Main) {
                gApp->game.menuGoBack();
            } else {
                gApp->game.requestExitConfirmation();
            }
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
        } else if (screen == paw::MenuScreen::Instructions && (key == '1' || key == '2' || key == '3')) {
            gApp->game.setInstructionsTab(static_cast<int>(key - '1'));
        } else if (key == '\r' || key == '\n' || key == ' ') {
            if (gApp->game.exitConfirmationOpen()) {
                if (gApp->game.confirmExitConfirmation()) {
                    requestCleanExit();
                    return;
                }
            } else {
                activateMenuSelection();
            }
            if (gApp->closing) {
                return;
            }
        }
        if (!gApp->closing) {
            flushGameAudio();
            glutPostRedisplay();
        }
        return;
    }

    if (state == paw::GameState::IntroCutscene) {
        if (key == ' ' || key == '\r' || key == '\n' || key == 27) {
            gApp->game.skipIntroCutscene();
            gApp->lastTickTime = SteadyClock::now();
            flushGameAudio();
            glutPostRedisplay();
        }
        return;
    }

    if (state == paw::GameState::GameOver || state == paw::GameState::Victory) {
        if (key == '\r' || key == '\n' || key == ' ' || key == 'r') {
            gApp->game.startGameWithIntro();
            gApp->lastTickTime = SteadyClock::now();
        } else if (key == 27) {
            gApp->game.returnToMenu();
        }
        flushGameAudio();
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
        }
        flushGameAudio();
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
        case 't':
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.useFavoriteToy();
                glutPostRedisplay();
            }
            break;
        case 'q':
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.callDogByName();
                glutPostRedisplay();
            }
            break;
        case '\t':
            gApp->game.skipOnboarding();
            glutPostRedisplay();
            break;
        case 'r':
            gApp->game.reset();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
            break;
        default:
            break;
    }
    flushGameAudio();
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
    if (key == GLUT_KEY_F6) {
        const bool muted = gApp->game.toggleAudioMute();
        syncAudioFromGame();
        std::printf("[Audio] %s\n", muted ? "Mudo ativado" : "Som ativado");
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F7) {
        gApp->game.stepAudioVolumeDown();
        syncAudioFromGame();
        (void)gApp->audio.play(paw::SoundId::UiNavigate);
        std::printf("[Audio] Volume: %d%%\n", gApp->game.audioVolumePercent());
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F8) {
        gApp->game.stepAudioVolumeUp();
        syncAudioFromGame();
        (void)gApp->audio.play(paw::SoundId::UiNavigate);
        std::printf("[Audio] Volume: %d%%\n", gApp->game.audioVolumePercent());
        glutPostRedisplay();
        return;
    }
    if (key == GLUT_KEY_F12) {
        ensureDirRecursive("docs/screenshots");
        captureBackbufferToBmp(*gApp, "docs/screenshots/manual_capture.bmp");
        glutPostRedisplay();
        return;
    }

    const paw::GameState state = gApp->game.state();
    if (state == paw::GameState::Menu) {
        if (key == GLUT_KEY_UP) {
            gApp->game.menuMoveVertical(-1);
            flushGameAudio();
            glutPostRedisplay();
        } else if (key == GLUT_KEY_DOWN) {
            gApp->game.menuMoveVertical(1);
            flushGameAudio();
            glutPostRedisplay();
        } else if (key == GLUT_KEY_LEFT) {
            gApp->game.menuMoveHorizontal(-1);
            flushGameAudio();
            glutPostRedisplay();
        } else if (key == GLUT_KEY_RIGHT) {
            gApp->game.menuMoveHorizontal(1);
            flushGameAudio();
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
    flushGameAudio();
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

    const paw::HudHitAction hit = gApp->renderer.hitTestHud(gApp->game, x, y);
    if (gApp->game.state() == paw::GameState::Menu) {
        if (hit == paw::HudHitAction::MainPlay) {
            gApp->game.setMenuSelectedOption(0);
        } else if (hit == paw::HudHitAction::MainCharacters) {
            gApp->game.setMenuSelectedOption(1);
        } else if (hit == paw::HudHitAction::MainInstructions) {
            gApp->game.setMenuSelectedOption(2);
        } else if (hit == paw::HudHitAction::MainSkills) {
            gApp->game.setMenuSelectedOption(3);
        } else if (hit == paw::HudHitAction::MainRecords) {
            gApp->game.setMenuSelectedOption(4);
        } else if (hit == paw::HudHitAction::MainAchievements) {
            gApp->game.setMenuSelectedOption(5);
        } else if (hit == paw::HudHitAction::MainExit) {
            gApp->game.setMenuSelectedOption(6);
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

    if (button == GLUT_LEFT_BUTTON) {
        const paw::HudHitAction globalHit = gApp->renderer.hitTestHud(gApp->game, x, y);
        if (globalHit == paw::HudHitAction::AudioMuteToggle) {
            gApp->game.toggleAudioMute();
            syncAudioFromGame();
            glutPostRedisplay();
            return;
        }
        if (globalHit == paw::HudHitAction::AudioVolumeDown) {
            gApp->game.stepAudioVolumeDown();
            syncAudioFromGame();
            (void)gApp->audio.play(paw::SoundId::UiNavigate);
            glutPostRedisplay();
            return;
        }
        if (globalHit == paw::HudHitAction::AudioVolumeUp) {
            gApp->game.stepAudioVolumeUp();
            syncAudioFromGame();
            (void)gApp->audio.play(paw::SoundId::UiNavigate);
            glutPostRedisplay();
            return;
        }
    }

    if (gameState == paw::GameState::IntroCutscene) {
        if (button == GLUT_LEFT_BUTTON || button == GLUT_RIGHT_BUTTON) {
            gApp->game.skipIntroCutscene();
            gApp->lastTickTime = SteadyClock::now();
            glutPostRedisplay();
        }
        return;
    }

    // Em partida: prioriza botoes interativos destacados no HUD, mantendo atalho de clique na pista
    if (gameState == paw::GameState::Playing) {
        if (button == GLUT_LEFT_BUTTON) {
            const paw::HudHitAction playHit = gApp->renderer.hitTestHud(gApp->game, x, y);
            if (playHit == paw::HudHitAction::PlayPause) {
                gApp->game.togglePause();
                gApp->lastTickTime = SteadyClock::now();
            } else if (playHit == paw::HudHitAction::PlaySkipOnboarding) {
                gApp->game.skipOnboarding();
            } else if (playHit == paw::HudHitAction::PlayEscapeMischief) {
                gApp->game.activateMischiefMode();
            } else if (playHit == paw::HudHitAction::PlayRescueTreat) {
                gApp->game.offerTreat();
            } else if (playHit == paw::HudHitAction::PlayRescueToy) {
                gApp->game.useFavoriteToy();
            } else if (playHit == paw::HudHitAction::PlayRescueCall) {
                gApp->game.callDogByName();
            } else if (playHit == paw::HudHitAction::PlayRescueCapture) {
                gApp->game.attemptManualCapture();
            } else if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.offerTreat();
            } else {
                gApp->game.activateMischiefMode();
            }
            flushGameAudio();
            glutPostRedisplay();
        } else if (button == GLUT_RIGHT_BUTTON) {
            if (gApp->game.gameMode() == paw::GameMode::Rescue) {
                gApp->game.attemptManualCapture();
                flushGameAudio();
                glutPostRedisplay();
            }
        }
        return;
    }

    // Roda do mouse no Menu (FreeGLUT: 3 = cima, 4 = baixo)
    if (gameState == paw::GameState::Menu && (button == 3 || button == 4)) {
        gApp->game.menuMoveSelection(button == 3 ? -1 : 1);
        flushGameAudio();
        glutPostRedisplay();
        return;
    }

    // Botao direito nas subtelas do Menu funciona como atalho intuitivo para Voltar
    if (button == GLUT_RIGHT_BUTTON &&
        gameState == paw::GameState::Menu &&
        gApp->game.menuScreen() != paw::MenuScreen::Main) {
        gApp->game.menuGoBack();
        flushGameAudio();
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
        case paw::HudHitAction::MainCharacters:
            gApp->game.setMenuSelectedOption(1);
            gApp->game.openMenuScreen(paw::MenuScreen::CharacterSelect);
            break;
        case paw::HudHitAction::MainInstructions:
            gApp->game.setMenuSelectedOption(2);
            gApp->game.openMenuScreen(paw::MenuScreen::Instructions);
            break;
        case paw::HudHitAction::MainSkills:
            gApp->game.setMenuSelectedOption(3);
            gApp->game.openMenuScreen(paw::MenuScreen::Skills);
            break;
        case paw::HudHitAction::MainRecords:
            gApp->game.setMenuSelectedOption(4);
            gApp->game.openMenuScreen(paw::MenuScreen::Records);
            break;
        case paw::HudHitAction::MainAchievements:
            gApp->game.setMenuSelectedOption(5);
            gApp->game.openMenuScreen(paw::MenuScreen::Achievements);
            break;
        case paw::HudHitAction::MainExit:
            gApp->game.setMenuSelectedOption(6);
            gApp->game.requestExitConfirmation();
            break;
        case paw::HudHitAction::ExitConfirm:
            if (gApp->game.confirmExitConfirmation()) {
                requestCleanExit();
                return;
            }
            break;
        case paw::HudHitAction::ExitCancel:
            gApp->game.cancelExitConfirmation();
            break;
        case paw::HudHitAction::InstrTab0:
            gApp->game.setInstructionsTab(0);
            break;
        case paw::HudHitAction::InstrTab1:
            gApp->game.setInstructionsTab(1);
            break;
        case paw::HudHitAction::InstrTab2:
            gApp->game.setInstructionsTab(2);
            break;
        case paw::HudHitAction::InstrReplayTutorial:
            gApp->game.requestTutorialReplay();
            gApp->game.openMenuScreen(paw::MenuScreen::ModeSelect);
            break;
        case paw::HudHitAction::ModeEscape:
            gApp->game.setModeSelectedOption(0);
            gApp->game.startSelectedMode();
            break;
        case paw::HudHitAction::ModeRescue:
            gApp->game.setModeSelectedOption(1);
            gApp->game.startSelectedMode();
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
        flushGameAudio();
        glutPostRedisplay();
    }
}

#if PAW_HAS_FREEGLUT
void onClose() {
    requestCleanExit();
}
#else
void onAtExitCleanup() {
    if (gApp != nullptr && !gApp->closing) {
        gApp->closing = true;
        gApp->audio.shutdown();
        gApp->renderer.shutdown();
        gApp->game.shutdown();
    }
}
#endif

} // namespace

// APRESENTACAO - Ordem sugerida para explicar o projeto:
// 1) main/onTimer: janela, entrada e loop; 2) Game: modos e regras;
// 3) Player/Collision/World/IAs: simulacao; 4) Renderer/HUD: apresentacao visual.
// O contexto OpenGL precisa existir antes de criar texturas e listas de desenho.
int main(int argc, char** argv) {
    ensureProjectRootWorkingDir(argc > 0 ? argv[0] : nullptr);

    std::string showcaseDir;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--capture-showcase") == 0 && (i + 1) < argc) {
            showcaseDir = argv[++i];
        }
    }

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
#if PAW_HAS_FREEGLUT
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
#endif
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(paw::config::kWindowWidth, paw::config::kWindowHeight);
    glutCreateWindow(paw::config::kWindowTitle);

    glutIgnoreKeyRepeat(1);

    const int actualW = glutGet(GLUT_WINDOW_WIDTH);
    const int actualH = glutGet(GLUT_WINDOW_HEIGHT);
    const int initW = (actualW > 0) ? actualW : paw::config::kWindowWidth;
    const int initH = (actualH > 0) ? actualH : paw::config::kWindowHeight;

    app.game.init(static_cast<std::uint32_t>(
        std::chrono::system_clock::now().time_since_epoch().count()));
    app.renderer.init();
    app.audio.init(app.visualReviewMode || !showcaseDir.empty());
    syncAudioFromGame();
    app.renderer.reshape(initW, initH);
    app.game.onViewportResized(initW, initH);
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
#if PAW_HAS_FREEGLUT
    glutCloseFunc(onClose);
#else
    std::atexit(onAtExitCleanup);
#endif

    if (!showcaseDir.empty()) {
        runShowcaseCapture(app, showcaseDir);
        app.audio.shutdown();
        app.renderer.shutdown();
        app.game.shutdown();
        gApp = nullptr;
        return 0;
    }

    glutTimerFunc(16, onTimer, 0);

    glutMainLoop();

    app.audio.shutdown();
    app.game.shutdown();
    gApp = nullptr;
    return 0;
}
