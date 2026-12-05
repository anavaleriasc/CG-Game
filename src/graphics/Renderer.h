#pragma once

#include "core/Game.h"
#include "graphics/HUD.h"

namespace paw {

class Renderer {
public:
    Renderer();

    void init();
    void reshape(int width, int height);
    void render(const Game& game) const;

    int viewportWidth() const { return viewportWidth_; }
    int viewportHeight() const { return viewportHeight_; }

private:
    void applyProjection(const Camera& camera) const;
    void applyCamera(const Camera& camera) const;
    void setupLighting(const RenderDebugOptions& options) const;
    void setupFog(const RenderDebugOptions& options) const;

    void drawWorld(const World& world, float biscuitAnimTime) const;
    void drawSegment(const Segment& segment, float biscuitAnimTime) const;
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
    void drawBiscuit(const Biscuit& biscuit, float animTime) const;

    // Proxies geometricos dos personagens (desacoplados do controlador: Player vs IA;
    // substituiveis por modelos externos uma unica vez na Fase 4)
    void drawDogProxy(const DogRenderState& dog) const;
    void drawDogSelectPreview3D(const Game& game) const;
    void drawOwnerProxy(const OwnerRenderState& owner) const;
    void drawContactShadow(float x, float z, float radiusX, float radiusZ) const;
    void drawGroundRing(float x, float z, float radius, float r, float g, float b, float a) const;

    void drawDebugOverlay3D(const Game& game) const;
    void drawWireframeAABB(const AABB& box, float r, float g, float b) const;

    // Primitivas com orientacao CCW e normais coerentes para GL_CULL_FACE
    void drawBox(float width, float height, float depth) const;
    void drawPitchedRoof(float width, float height, float depth) const;
    void drawGroundQuad(float x0, float x1, float y, float zFront, float zBack) const;

    int viewportWidth_;
    int viewportHeight_;
    HUD hud_;
};

} // namespace paw
