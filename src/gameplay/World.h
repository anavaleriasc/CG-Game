#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/WalkableSurface.h"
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
    int modelVariant;
    bool hasChimney;
    float yardSetback;
    bool hasDriveway;
    float drivewayLocalZ;
    float walkwayLocalZ;
    int fenceStyle; // 0 = cerca branca quente, 1 = madeira cedro, 2 = sebe viva aparada

    HouseProp()
        : localZ(0.0f),
          width(5.0f),
          height(3.6f),
          depth(6.0f),
          roofHeight(1.8f),
          wallColorIndex(0),
          roofColorIndex(0),
          modelVariant(0),
          hasChimney(false),
          yardSetback(2.45f),
          hasDriveway(false),
          drivewayLocalZ(0.0f),
          walkwayLocalZ(0.0f),
          fenceStyle(0) {}
};

struct BushProp {
    float localZ;
    float offsetFromSidewalk;
    float radius;
    int colorIndex;
    bool hasFlowers;

    BushProp()
        : localZ(0.0f),
          offsetFromSidewalk(1.1f),
          radius(0.55f),
          colorIndex(0),
          hasFlowers(false) {}
};

// Mobiliario urbano e itens de jardim 3D (0=Bench, 1=MailboxTall, 2=MailboxPost, 3=StreetSign,
// 4=CafeTable, 5=Lawnmower, 6=Crate, 7=Barrel; puramente decorativos fora da pista)
struct SceneryPropPlacement {
    int kind;
    float localZ;
    float offsetFromRoadEdge;
    float yawDeg;
    bool active;

    SceneryPropPlacement()
        : kind(0),
          localZ(0.0f),
          offsetFromRoadEdge(2.0f),
          yawDeg(0.0f),
          active(false) {}
};

struct TreeProp {
    float localZ;
    float offsetFromRoadEdge;
    float trunkHeight;
    float crownRadius;
    int foliageColorIndex;
    int modelVariant;
    float yawDeg;

    TreeProp()
        : localZ(0.0f),
          offsetFromRoadEdge(3.4f),
          trunkHeight(1.6f),
          crownRadius(1.2f),
          foliageColorIndex(0),
          modelVariant(0),
          yawDeg(0.0f) {}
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
    bool destructible;
    bool destroyed;
    bool hasHiddenBiscuit;
    bool clearedTriggered;
    float destroyAnimTimer;

    Obstacle()
        : id(0),
          type(ObstacleType::LowJumpable),
          visualStyle(ObstacleVisualStyle::Cone),
          lane(0),
          position(0.0f, 0.0f, 0.0f),
          bounds(),
          hitTriggered(false),
          ownerHitTriggered(false),
          dogAiHitTriggered(false),
          destructible(false),
          destroyed(false),
          hasHiddenBiscuit(false),
          clearedTriggered(false),
          destroyAnimTimer(0.0f) {}
};

struct Biscuit {
    std::uint64_t id;
    int lane;
    Vec3 position;
    AABB bounds;
    bool collected;
    bool beingPulled;

    Biscuit()
        : id(0),
          lane(0),
          position(0.0f, 0.35f, 0.0f),
          bounds(),
          collected(false),
          beingPulled(false) {}
};

struct PowerUpItem {
    std::uint64_t id;
    PowerUpType type;
    int lane;
    Vec3 position;
    AABB bounds;
    bool collected;

    PowerUpItem()
        : id(0),
          type(PowerUpType::ProtectiveCollar),
          lane(0),
          position(0.0f, 0.48f, 0.0f),
          bounds(),
          collected(false) {}
};

struct DynamicProp {
    std::uint64_t id;
    DynamicPropType type;
    int lane;
    Vec3 position;
    Vec3 basePosition;
    AABB bounds;
    float phaseTimer;
    float cycleOffset;
    float spinDegrees;
    float openness; // 1.0 = aberto/inativo, 0.0 = fechado/ativo
    bool activeHazard;
    bool destructible;
    bool destroyed;
    bool hasHiddenBiscuit;
    bool hitTriggered;
    bool clearedTriggered;

    DynamicProp()
        : id(0),
          type(DynamicPropType::LeafPile),
          lane(0),
          position(0.0f, 0.0f, 0.0f),
          basePosition(0.0f, 0.0f, 0.0f),
          bounds(),
          phaseTimer(0.0f),
          cycleOffset(0.0f),
          spinDegrees(0.0f),
          openness(1.0f),
          activeHazard(false),
          destructible(false),
          destroyed(false),
          hasHiddenBiscuit(false),
          hitTriggered(false),
          clearedTriggered(false) {}
};

// Trampolim interativo da Fase 3.4 (diferencia superficie elastica ativa, estrutura de suporte
// e estado de disparo independente por entidade: Player, OwnerAI e DogAI).
struct Trampoline {
    std::uint64_t id;
    int segmentId;
    int lane;
    Vec3 position;          // Centro na superficie de apoio (y = baseY)
    float baseY;            // 0 = chao, > 0 = instalado sobre plataforma elevada
    float width;
    float length;
    float padHeight;        // Altura da lona elastica ativa acima de baseY
    float boostVelocity;    // Velocidade vertical aplicada no lancamento (m/s)
    std::uint64_t associatedWallId;
    float associatedWallZ;
    AABB activePadBounds;   // Regiao fisica exata de disparo
    AABB supportFrameBounds;// Estrutura de suporte abaixo da lona elastica
    bool active;

    // Travas independentes por entidade (evita disparos repetidos no mesmo contato e
    // garante que uma entidade nao inutilize o trampolim para a outra)
    bool playerContactLatched;
    bool ownerAiContactLatched;
    bool dogAiContactLatched;

    // Animacao simples de compressao e retorno (controlada por dt fixo -> respeita pausa)
    float bounceAnimTimer;
    float bounceAnimDuration;

    Trampoline()
        : id(0),
          segmentId(-1),
          lane(0),
          position(0.0f, 0.0f, 0.0f),
          baseY(0.0f),
          width(config::kTrampolineWidth),
          length(config::kTrampolineLength),
          padHeight(config::kTrampolinePadHeight),
          boostVelocity(config::kTrampolineBoostVelocity),
          associatedWallId(0),
          associatedWallZ(0.0f),
          activePadBounds(),
          supportFrameBounds(),
          active(true),
          playerContactLatched(false),
          ownerAiContactLatched(false),
          dogAiContactLatched(false),
          bounceAnimTimer(0.0f),
          bounceAnimDuration(config::kTrampolineBounceAnimDuration) {}

    float padTopY() const { return baseY + padHeight; }

    void triggerBounceAnimation() {
        bounceAnimTimer = bounceAnimDuration;
    }

    void resetRuntimeState() {
        playerContactLatched = false;
        ownerAiContactLatched = false;
        dogAiContactLatched = false;
        bounceAnimTimer = 0.0f;
    }
};

struct Segment {
    int id;
    float zFront; // Limite frontal (menor Z, direcao de avanco -Z)
    float zBack;  // Limite traseiro (maior Z)
    HouseProp leftHouse;
    HouseProp rightHouse;
    std::array<TreeProp, 2> leftTrees;
    std::array<TreeProp, 2> rightTrees;
    std::array<BushProp, 3> leftBushes;
    std::array<BushProp, 3> rightBushes;
    SceneryPropPlacement leftSidewalkProp;
    SceneryPropPlacement rightSidewalkProp;
    SceneryPropPlacement leftYardProp;
    SceneryPropPlacement rightYardProp;
    bool hasFenceLeft;
    bool hasFenceRight;
    bool hasLampLeft;
    bool hasLampRight;
    bool hasCrosswalk;
    bool hasStormDrainLeft;
    bool hasStormDrainRight;

    // Conteudo jogavel reutilizado no pool do segmento (sem crescimento ilimitado)
    bool hasGameplayRows;
    VerticalPatternType verticalPattern;
    SegmentRouteProfile routeProfile;
    std::array<int, config::kObstacleRowsPerSegment> rowSafeLanes;
    std::vector<Obstacle> obstacles;
    std::vector<Biscuit> biscuits;
    std::vector<WalkableSurface> surfaces;
    std::vector<Trampoline> trampolines;
    std::vector<PowerUpItem> powerUps;
    std::vector<DynamicProp> dynamicProps;

    Segment()
        : id(0),
          zFront(0.0f),
          zBack(0.0f),
          leftHouse(),
          rightHouse(),
          leftTrees(),
          rightTrees(),
          leftBushes(),
          rightBushes(),
          leftSidewalkProp(),
          rightSidewalkProp(),
          leftYardProp(),
          rightYardProp(),
          hasFenceLeft(true),
          hasFenceRight(true),
          hasLampLeft(false),
          hasLampRight(false),
          hasCrosswalk(false),
          hasStormDrainLeft(false),
          hasStormDrainRight(false),
          hasGameplayRows(false),
          verticalPattern(VerticalPatternType::Conventional),
          routeProfile(SegmentRouteProfile::Safe),
          rowSafeLanes(),
          obstacles(),
          biscuits(),
          surfaces(),
          trampolines(),
          powerUps(),
          dynamicProps() {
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

    // Atualiza reciclagem considerando limites espaciais completos [zFront, zBack],
    // posicoes de ambas as entidades e superficies atualmente ocupadas (sem reciclar apoio ativo).
    int update(
        float entityAZ,
        float entityBZ,
        float difficultyFactor = 0.0f,
        std::uint64_t entityASurfaceId = 0,
        std::uint64_t entityBSurfaceId = 0
    );

    // Utilitario para testes de colisao/gameplay inserirem entidades controladas
    void clearAllGameplayEntities();
    void clearAllObstaclesAndHazards();
    void repopulateObstaclesSafelyAhead(float maxAllowedZBack, float difficultyFactor);
    void setSuppressObstacles(bool suppress) { suppressObstacles_ = suppress; }
    bool isSuppressingObstacles() const { return suppressObstacles_; }
    bool addManualObstacle(const Obstacle& obstacle);
    bool addManualBiscuit(const Biscuit& biscuit);
    bool addManualSurface(const WalkableSurface& surface);
    // Helper de teste que insere um veiculo transitavel (corpo solido + superficie superior pareada)
    bool addManualWalkableVehicle(
        std::uint64_t obstacleId,
        std::uint64_t surfaceId,
        ObstacleVisualStyle style,
        int lane,
        float zBack,
        float customHeight = -1.0f
    );
    bool addManualRamp(
        std::uint64_t surfaceId,
        int lane,
        float zBack,
        float length,
        float startHeight,
        float endHeight
    );
    bool addManualTrampoline(const Trampoline& trampoline);
    bool addManualHighWall(
        std::uint64_t obstacleId,
        int lane,
        float worldZ,
        ObstacleVisualStyle style = ObstacleVisualStyle::BrickWall,
        float customHeight = -1.0f,
        float customThickness = -1.0f
    );
    bool addManualPowerUp(const PowerUpItem& powerUp);
    bool addManualDynamicProp(const DynamicProp& prop);

    // Avanca animacoes visuais de compressao/retorno dos trampolins e obstaculos dinamicos em passo fixo
    void updateTrampolineAnimations(float dt);
    void updateDynamicProps(float dt);

    void setActiveWorldEvent(WorldEventType eventType) { activeWorldEvent_ = eventType; }
    WorldEventType activeWorldEvent() const { return activeWorldEvent_; }

    // Ativa ou desativa os percursos deterministicos de depuracao (F4 = Fase 3.3, F5 = Fase 3.4)
    // sem substituir a geracao procedural padrao.
    void setVerticalDebugCourseEnabled(bool enabled);
    bool verticalDebugCourseEnabled() const { return verticalDebugCourseEnabled_; }
    void setTrampolineDebugCourseEnabled(bool enabled);
    bool trampolineDebugCourseEnabled() const { return trampolineDebugCourseEnabled_; }

    const std::vector<Segment>& segments() const { return segments_; }
    std::vector<Segment>& mutableSegments() { return segments_; }
    const Segment& segmentAtOrder(int orderedIndex) const;

    int segmentCount() const { return static_cast<int>(segments_.size()); }
    float segmentLength() const { return segmentLength_; }
    int recycledCount() const { return recycledCount_; }
    int activeObstacleCount() const;
    int activeBiscuitCount() const;
    int activePlatformCount() const;
    int activeRampCount() const;
    int activeTrampolineCount() const;
    int activeHighWallCount() const;
    int totalUncollectedBiscuitCount() const;
    VerticalPatternType activeVerticalPatternAtZ(float z) const;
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

    static PowerUpItem createCanonicalPowerUp(
        std::uint64_t id,
        PowerUpType type,
        int lane,
        float worldY,
        float worldZ
    );

    static DynamicProp createCanonicalDynamicProp(
        std::uint64_t id,
        DynamicPropType type,
        int lane,
        float worldZ,
        float cycleOffset = 0.0f
    );

    static Trampoline createCanonicalTrampoline(
        std::uint64_t id,
        int lane,
        float worldZ,
        float baseY = 0.0f,
        float boostVelocity = config::kTrampolineBoostVelocity
    );

    static Obstacle createCanonicalHighWall(
        std::uint64_t id,
        int lane,
        float worldZ,
        ObstacleVisualStyle style = ObstacleVisualStyle::BrickWall,
        float customHeight = -1.0f,
        float customThickness = -1.0f
    );

    static void getWalkableVehicleDimensions(
        ObstacleVisualStyle style,
        float& outWidth,
        float& outLength,
        float& outHeight
    );

private:
    struct PendingVerticalContinuation {
        bool active;
        VerticalPatternType pattern;
        int lane;
        int safeLane;
        float prevEndZ;
        float prevTopY;
        float desiredGap;
        ObstacleVisualStyle nextStyle;
        bool landingRunwayOnly;   // Reserva faixa de aterrissagem livre apos salto impulsionado
        float clearUntilZ;        // Limite frontal ate onde a faixa de aterrissagem permanece livre
        bool placeVehicleInNext;  // Posiciona caminhao/plataforma de destino no segmento seguinte
        float nextVehicleZBack;

        PendingVerticalContinuation()
            : active(false),
              pattern(VerticalPatternType::Conventional),
              lane(0),
              safeLane(0),
              prevEndZ(0.0f),
              prevTopY(0.0f),
              desiredGap(0.0f),
              nextStyle(ObstacleVisualStyle::ParkedTruck),
              landingRunwayOnly(false),
              clearUntilZ(0.0f),
              placeVehicleInNext(false),
              nextVehicleZBack(0.0f) {}
    };

    void populateDecor(Segment& seg) const;
    void populateGameplayContent(Segment& seg, float difficultyFactor);
    void populateDebugVerticalCourseSegment(Segment& seg);
    void populateDebugTrampolineCourseSegment(Segment& seg);
    bool tryPopulateVerticalPattern(Segment& seg, float difficultyFactor);
    bool tryPopulateTrampolinePattern(Segment& seg, float difficultyFactor);
    void populatePendingVerticalContinuation(Segment& seg, float difficultyFactor);
    void recycleRearmostSegment(float difficultyFactor);
    bool segmentContainsSurfaceId(const Segment& seg, std::uint64_t surfaceId) const;

    bool addTrampolineInSegment(
        Segment& seg,
        int lane,
        float centerZ,
        float baseY,
        float boostVelocity,
        std::uint64_t* outTrampolineId = nullptr
    );
    bool addHighWallInSegment(
        Segment& seg,
        int lane,
        float centerZ,
        ObstacleVisualStyle style = ObstacleVisualStyle::BrickWall,
        std::uint64_t* outWallId = nullptr
    );
    void spawnBallisticBiscuitArc(
        Segment& seg,
        int lane,
        float launchZ,
        float launchY,
        float boostVelocity,
        float nominalSpeed,
        float tStart,
        float tEnd,
        int count
    );

    bool addVehicleWithSurface(
        Segment& seg,
        ObstacleVisualStyle style,
        int lane,
        float zBack,
        float* outZFront = nullptr,
        float* outTopY = nullptr
    );
    bool addRampSurface(
        Segment& seg,
        int lane,
        float zBack,
        float length,
        float startHeight,
        float endHeight,
        float* outZFront = nullptr
    );
    void spawnElevatedBiscuits(
        Segment& seg,
        int lane,
        float zStart,
        float zEnd,
        float startSurfaceY,
        float endSurfaceY,
        int count
    );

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
    bool overlapsAnySegmentSurface(const Segment& seg, float minX, float maxX, float zFront, float zBack, float padding) const;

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

    bool verticalDebugCourseEnabled_;
    bool trampolineDebugCourseEnabled_;
    bool suppressObstacles_;
    int debugCourseStage_;
    int segmentsUntilNextHighWall_;
    int segmentsUntilNextPowerUp_;
    WorldEventType activeWorldEvent_;
    PendingVerticalContinuation pendingVertical_;
};

} // namespace paw
