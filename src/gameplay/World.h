#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "math/MathTypes.h"

namespace paw {

struct HouseProp {
    float localZ;
    float width;
    float height;
    float depth;
    float roofHeight;
    int wallColorIndex;
    int roofColorIndex;
    bool hasChimney;

    HouseProp()
        : localZ(0.0f),
          width(5.0f),
          height(3.6f),
          depth(6.0f),
          roofHeight(1.8f),
          wallColorIndex(0),
          roofColorIndex(0),
          hasChimney(false) {}
};

struct TreeProp {
    float localZ;
    float offsetFromRoadEdge;
    float trunkHeight;
    float crownRadius;
    int foliageColorIndex;

    TreeProp()
        : localZ(0.0f),
          offsetFromRoadEdge(3.4f),
          trunkHeight(1.6f),
          crownRadius(1.2f),
          foliageColorIndex(0) {}
};

struct Obstacle {
    std::uint64_t id;
    ObstacleType type;
    ObstacleVisualStyle visualStyle;
    int lane;
    Vec3 position;
    AABB bounds;
    bool hitTriggered;       // Deduplicacao para o jogador
    bool ownerHitTriggered;  // Deduplicacao independente para a OwnerAI
    bool dogAiHitTriggered;  // Deduplicacao independente para a DogAI

    Obstacle()
        : id(0),
          type(ObstacleType::LowJumpable),
          visualStyle(ObstacleVisualStyle::Cone),
          lane(0),
          position(0.0f, 0.0f, 0.0f),
          bounds(),
          hitTriggered(false),
          ownerHitTriggered(false),
          dogAiHitTriggered(false) {}
};

struct Biscuit {
    std::uint64_t id;
    int lane;
    Vec3 position;
    AABB bounds;
    bool collected;

    Biscuit()
        : id(0),
          lane(0),
          position(0.0f, 0.35f, 0.0f),
          bounds(),
          collected(false) {}
};

struct Segment {
    int id;
    float zFront; // Limite frontal (menor Z, direcao de avanco -Z)
    float zBack;  // Limite traseiro (maior Z)
    HouseProp leftHouse;
    HouseProp rightHouse;
    std::array<TreeProp, 2> leftTrees;
    std::array<TreeProp, 2> rightTrees;
    bool hasFenceLeft;
    bool hasFenceRight;
    bool hasLampLeft;
    bool hasLampRight;

    // Conteudo jogavel reutilizado no pool do segmento (sem crescimento ilimitado)
    bool hasGameplayRows;
    std::array<int, config::kObstacleRowsPerSegment> rowSafeLanes;
    std::vector<Obstacle> obstacles;
    std::vector<Biscuit> biscuits;

    Segment()
        : id(0),
          zFront(0.0f),
          zBack(0.0f),
          leftHouse(),
          rightHouse(),
          leftTrees(),
          rightTrees(),
          hasFenceLeft(true),
          hasFenceRight(true),
          hasLampLeft(false),
          hasLampRight(false),
          hasGameplayRows(false),
          rowSafeLanes(),
          obstacles(),
          biscuits() {
        rowSafeLanes.fill(0);
    }

    bool containsZ(float z) const {
        return z >= zFront && z <= zBack;
    }

    float length() const {
        return zBack - zFront;
    }

    AABB bounds(float halfWidth) const {
        return AABB(
            Vec3(-halfWidth, 0.0f, zFront),
            Vec3(halfWidth, 12.0f, zBack)
        );
    }
};

class World {
public:
    World();

    void init(
        int segmentCount = config::kSegmentCount,
        float segmentLength = config::kSegmentLength,
        int initialRearSegments = config::kInitialRearSegments,
        float recycleMargin = config::kRecycleBehindMargin,
        float minForwardRunway = config::kMinForwardRunway,
        std::uint32_t seed = config::kDefaultWorldSeed,
        GameMode mode = GameMode::Escape
    );

    // Atualiza reciclagem considerando limites espaciais completos [zFront, zBack]
    // e posicoes de ambas as entidades (independentemente de quem esta a frente),
    // com salvaguarda de horizonte minimo a frente da entidade mais avancada.
    int update(float entityAZ, float entityBZ, float difficultyFactor = 0.0f);

    // Utilitario para testes de colisao/gameplay inserirem entidades controladas
    void clearAllGameplayEntities();
    bool addManualObstacle(const Obstacle& obstacle);
    bool addManualBiscuit(const Biscuit& biscuit);

    const std::vector<Segment>& segments() const { return segments_; }
    std::vector<Segment>& mutableSegments() { return segments_; }
    const Segment& segmentAtOrder(int orderedIndex) const;

    int segmentCount() const { return static_cast<int>(segments_.size()); }
    float segmentLength() const { return segmentLength_; }
    int recycledCount() const { return recycledCount_; }
    int activeObstacleCount() const;
    int activeBiscuitCount() const;
    int totalUncollectedBiscuitCount() const;
    std::uint32_t seed() const { return seed_; }
    float minFrontZ() const;
    float maxBackZ() const;
    bool isZCovered(float z) const;
    bool ownerOutsideActiveWorld() const { return ownerOutsideActiveWorld_; }
    bool trailingEntityOutsideActiveWorld() const { return ownerOutsideActiveWorld_; }
    GameMode gameMode() const { return gameMode_; }

    // Helper publico para construir obstaculo com dimensoes fisicas canonicas
    // (no Modo Resgate, OVERHEAD_DUCKABLE usa abertura compativel com deslizamento humano).
    static Obstacle createCanonicalObstacle(
        std::uint64_t id,
        ObstacleType type,
        ObstacleVisualStyle style,
        int lane,
        float worldZ,
        GameMode mode = GameMode::Escape
    );

    static Biscuit createCanonicalBiscuit(
        std::uint64_t id,
        int lane,
        float worldY,
        float worldZ
    );

private:
    void populateDecor(Segment& seg) const;
    void populateGameplayContent(Segment& seg, float difficultyFactor);
    void recycleRearmostSegment(float difficultyFactor);

    int pickNextSafeLane(int previousSafeLane);
    void spawnRowObstacles(Segment& seg, int safeLane, float rowZ, float difficultyFactor);
    void spawnSegmentBiscuits(
        Segment& seg,
        int safeLaneRow0,
        int safeLaneRow1,
        float row0Z,
        float row1Z
    );
    bool overlapsAnySegmentObstacle(const Segment& seg, const AABB& candidate, float padding) const;

    std::vector<Segment> segments_;
    float segmentLength_;
    float recycleMargin_;
    float minForwardRunway_;
    int rearIndex_;
    int frontIndex_;
    int nextSegmentId_;
    int recycledCount_;
    bool ownerOutsideActiveWorld_;

    std::uint32_t seed_;
    std::mt19937 rng_;
    std::uint64_t nextEntityId_;
    int lastSafeLane_;
    GameMode gameMode_;
};

} // namespace paw
