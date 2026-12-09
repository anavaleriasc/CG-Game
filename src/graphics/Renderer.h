#pragma once

#include <array>

#include "assets/AssetManager.h"
#include "core/Game.h"
#include "graphics/EnvironmentPalette.h"
#include "graphics/HUD.h"

namespace paw {

struct RenderFrameStats {
    int renderedObjects;
    int culledObjects;
    int loadedTextures;
    int loadedModels;
    int activeParticles;

    RenderFrameStats()
        : renderedObjects(0),
          culledObjects(0),
          loadedTextures(0),
          loadedModels(0),
          activeParticles(0) {}
};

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
    const RenderFrameStats& lastFrameStats() const { return frameStats_; }
    const AssetManager& assetManager() const { return assets_; }

private:
    void applyProjection(const Camera& camera) const;
    void applyCamera(const Camera& camera) const;
    void applyMenuCamera(float animTime) const;
    void applyIntroCutsceneCamera(const Game& game, Vec3& outEye) const;
    void applyGameOverCutsceneCamera(const Game& game, Vec3& outEye) const;
    void setupLighting(const RenderDebugOptions& options) const;
    void setupFog(const RenderDebugOptions& options) const;
    void drawSkyDomeAndClouds(const Vec3& cameraEye, float animTime) const;
    void drawHorizonBackdrop(const Vec3& cameraEye, float animTime, bool includeRearBackdrop) const;

    void drawWorld(const World& world, float biscuitAnimTime, const Vec3& cameraEye, bool cullBehindCamera, bool mischiefActive) const;
    void drawRearStreetExtension(const World& world, float maxZBack, float biscuitAnimTime) const;
    void drawSegment(const World& world, const Segment& segment, float biscuitAnimTime, const Vec3& cameraEye, bool cullBehindCamera, bool mischiefActive) const;
    void drawResidentialLot(const HouseProp& house, float zFront, float zBack, bool isLeft) const;
    void drawStreetDetails(const Segment& segment) const;
    void drawSceneryPropPlacement(const SceneryPropPlacement& placement, float worldX, float baseY, float worldZ) const;
    void drawHouse(const HouseProp& house, float baseX, float baseZ, bool facingRight) const;
    void drawTree(const TreeProp& tree, float baseX, float baseZ, float animTime) const;
    void drawBush(const BushProp& bush, float baseX, float baseZ, float animTime) const;
    void drawFenceSegment(float x, float z0, float z1, int fenceStyle) const;
    void drawFence(float x, float zFront, float zBack, int fenceStyle, float gapCenterZ, float gapHalfW) const;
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

    // Proxies geometricos e modelos 3D articulados dos personagens (desacoplados do controlador:
    // Player vs IA; mesma renderizacao compartilhada entre Modo Fuga, Modo Resgate e DogSelect)
    void drawDogProxy(const DogRenderState& dog) const;
    void drawArticulatedDog(
        const DogRenderState& dog,
        float slideT,
        float gallop,
        float legSwing,
        float earBounce,
        float tailWag,
        bool hitFlash,
        bool boostTint,
        bool overrideCollarColor,
        const Vec3& collarOverrideColor
    ) const;
    void drawDogSelectPreview3D(const Game& game) const;
    void drawOwnerProxy(const OwnerRenderState& owner) const;
    void drawArticulatedOwner(
        const OwnerRenderState& owner,
        float slideT,
        float defeatSitT,
        float stride,
        float limbAngle,
        float forwardLean,
        float crouchDrop,
        float legHeightScale,
        bool recoverFlash
    ) const;
    void drawIntroLeash(const Vec3& handPos, const Vec3& collarPos, const Vec3& collarColor) const;
    Vec3 computeIntroOwnerHandWorld(const OwnerRenderState& owner) const;
    Vec3 computeIntroDogCollarWorld(const DogRenderState& dog) const;
    void drawIntroStimulus(const IntroStimulusRenderState& stimulus) const;
    void drawContactShadow(
        float x,
        float z,
        float radiusX,
        float radiusZ,
        float surfaceY = 0.0f,
        float opacity = 0.48f,
        float sunOffsetX = -0.06f,
        float sunOffsetZ = 0.04f
    ) const;
    void drawGroundRing(float x, float z, float radius, float r, float g, float b, float a, float surfaceY = 0.0f) const;
    void drawSlideDustEffect(float x, float surfaceY, float z, float slideBlend, float slideElapsed, float scale) const;
    void drawBoostLaunchEffect(float x, float y, float z, float timeSinceLaunch, float scale) const;
    void drawLandingDustRing(float x, float surfaceY, float z, float impactTimer, float scale) const;
    void drawDizzyStars(float cx, float cy, float cz, float phase, float radius) const;
    void updateAndDrawGameplayParticles(const Game& game, const DogRenderState& dog, const OwnerRenderState& owner) const;
    void compileProceduralDisplayLists();
    void destroyProceduralDisplayLists();

    void drawDebugOverlay3D(const Game& game) const;
    void drawWireframeAABB(const AABB& box, float r, float g, float b) const;

    // Primitivas com orientacao CCW e normais coerentes para GL_CULL_FACE
    void drawBox(float width, float height, float depth) const;
    void drawPitchedRoof(float width, float height, float depth) const;
    void drawGroundQuad(float x0, float x1, float y, float zFront, float zBack) const;
    void drawTexturedGroundQuad(
        float x0,
        float x1,
        float y,
        float zFront,
        float zBack,
        float u0,
        float u1,
        float vFront,
        float vBack
    ) const;

    enum class MaterialKind {
        Default,
        MatteTerrain,
        Wood,
        Metal,
        Glossy
    };
    void applyMaterialStyle(MaterialKind kind) const;

    struct GameplayParticle {
        Vec3 pos;
        Vec3 vel;
        Vec3 color;
        float life;
        float maxLife;
        float size;
        bool active;
        bool isSparkle;

        GameplayParticle()
            : pos(0.0f, 0.0f, 0.0f),
              vel(0.0f, 0.0f, 0.0f),
              color(0.95f, 0.90f, 0.80f),
              life(0.0f),
              maxLife(0.5f),
              size(0.08f),
              active(false),
              isSparkle(false) {}
    };
    static constexpr std::size_t kMaxGameplayParticles = 48u;

    int viewportWidth_;
    int viewportHeight_;
    int mouseWindowX_;
    int mouseWindowY_;
    bool mousePosValid_;
    EnvironmentPalette palette_;
    AssetManager assets_;
    HUD hud_;
    GLuint skyDomeList_;
    GLuint unitSphereLowList_;
    GLuint unitConeLowList_;
    GLuint biscuitList_;
    std::array<GLuint, 4> powerUpLists_;
    std::array<GLuint, 2> dogBootLists_;
    mutable RenderFrameStats frameStats_;
    mutable std::array<GameplayParticle, kMaxGameplayParticles> particles_;
    mutable std::size_t nextParticleSlot_;
    mutable float lastParticleAnimTime_;
    mutable float pawDustAccum_;
    mutable int lastObservedBiscuits_;
};

} // namespace paw
