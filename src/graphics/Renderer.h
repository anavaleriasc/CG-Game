#pragma once

#include "assets/AssetManager.h"
#include "core/Game.h"
#include "graphics/HUD.h"

namespace paw {

class Renderer {
public:
    Renderer();

    void init();
    void shutdown();
    void reshape(int width, int height);
    void render(const Game& game) const;
    void renderNoSwap(const Game& game) const;

    int viewportWidth() const { return viewportWidth_; }
    int viewportHeight() const { return viewportHeight_; }

    void setMouseCursor(int windowX, int windowY);
    void clearMouseCursor();
    HudHitAction hitTestHud(const Game& game, int windowX, int windowY) const;

private:
    void applyProjection(const Camera& camera) const;
    void applyCamera(const Camera& camera) const;
    void applyIntroCutsceneCamera(const Game& game) const;
    void applyGameOverCutsceneCamera(const Game& game) const;
    void setupLighting(const RenderDebugOptions& options) const;
    void setupFog(const RenderDebugOptions& options) const;

    void drawWorld(const World& world, float biscuitAnimTime) const;
    void drawSegment(const World& world, const Segment& segment, float biscuitAnimTime) const;
    void drawHouse(const HouseProp& house, float baseX, float baseZ, bool facingRight) const;
    void drawTree(const TreeProp& tree, float baseX, float baseZ) const;
    void drawFence(float x, float zFront, float zBack) const;
    void drawStreetLamp(float x, float z, bool armPointsRight) const;

    // Obstaculos e biscoitos em primitivas geometricas (Fase 2)
    void drawObstacle(const Obstacle& obstacle) const;
    void drawConeObstacle(const Obstacle& obs) const;
    void drawSmallCrateObstacle(const Obstacle& obs) const;
    void drawLowFenceObstacle(const Obstacle& obs) const;
    void drawParkedCarObstacle(const Obstacle& obs) const;
    void drawLargeTrashBinObstacle(const Obstacle& obs) const;
    void drawHighBarrierObstacle(const Obstacle& obs) const;
    void drawOverheadBarrierObstacle(const Obstacle& obs) const;
    void drawGardenBenchObstacle(const Obstacle& obs) const;
    void drawDogGatePassageObstacle(const Obstacle& obs) const;
    void drawParkedTruckObstacle(const Obstacle& obs) const;
    void drawParkedVanObstacle(const Obstacle& obs) const;
    void drawLoadingTrailerObstacle(const Obstacle& obs) const;
    void drawConstructionPlatformObstacle(const Obstacle& obs) const;
    void drawHighWallObstacle(const Obstacle& obs) const;
    void drawCardboardBoxObstacle(const Obstacle& obs) const;
    void drawInteractiveTrashBinObstacle(const Obstacle& obs) const;
    void drawRampSurface(const WalkableSurface& ramp) const;
    void drawTrampoline(const Trampoline& trampoline) const;
    void drawPowerUpItem(const PowerUpItem& item, float animTime, float shadowY) const;
    void drawDynamicProp(const DynamicProp& prop, float animTime) const;
    void drawBiscuit(const Biscuit& biscuit, float animTime, float shadowY) const;
    void drawParticles(const ParticleSystem& particles) const;

    // Proxies geometricos dos personagens (desacoplados do controlador: Player vs IA;
    // substituiveis por modelos externos uma unica vez na Fase 4)
    void drawDogProxy(const DogRenderState& dog) const;
    void drawDogSelectPreview3D(const Game& game) const;
    void drawOwnerProxy(const OwnerRenderState& owner) const;
    void drawIntroLeash(const Vec3& handPos, const Vec3& collarPos, const Vec3& collarColor) const;
    void drawIntroStimulus(const IntroStimulusRenderState& stimulus) const;
    void drawContactShadow(float x, float z, float radiusX, float radiusZ, float surfaceY = 0.0f) const;
    void drawGroundRing(float x, float z, float radius, float r, float g, float b, float a, float surfaceY = 0.0f) const;
    void drawSlideDustEffect(float x, float surfaceY, float z, float slideBlend, float slideElapsed, float scale) const;
    void drawBoostLaunchEffect(float x, float y, float z, float timeSinceLaunch, float scale) const;
    void drawLandingDustRing(float x, float surfaceY, float z, float impactTimer, float scale) const;
    void drawDizzyStars(float cx, float cy, float cz, float phase, float radius) const;

    void drawDebugOverlay3D(const Game& game) const;
    void drawWireframeAABB(const AABB& box, float r, float g, float b) const;

    // Primitivas com orientacao CCW e normais coerentes para GL_CULL_FACE
    void drawBox(float width, float height, float depth) const;
    void drawPitchedRoof(float width, float height, float depth) const;
    void drawGroundQuad(float x0, float x1, float y, float zFront, float zBack) const;

    int viewportWidth_;
    int viewportHeight_;
    int mouseWindowX_;
    int mouseWindowY_;
    bool mousePosValid_;
    AssetManager assets_;
    HUD hud_;
};

} // namespace paw
