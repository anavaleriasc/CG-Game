#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "math/MathTypes.h"

namespace paw {

class World;

// Superficie explicitamente transitavel no cenario (chao, teto de veiculo/plataforma ou rampa).
// Separada conceitualmente do volume solido de colisao e da geometria visual.
struct WalkableSurface {
    std::uint64_t id;              // 0 = Ground virtual (Y = 0); > 0 = superficie de segmento
    int segmentId;                 // ID do Segment proprietario (-1 para Ground)
    std::uint64_t ownerObstacleId; // ID do Obstacle associado (0 para rampa independente ou Ground)
    int lane;
    SurfaceType type;

    // Limites horizontais no sistema destro (X lateral, -Z avanco -> zFront < zBack)
    float minX;
    float maxX;
    float zFront;                  // Limite mais avancado (menor Z, t = 1 na rampa)
    float zBack;                   // Limite de entrada (maior Z, t = 0 na rampa)

    // Alturas inicial (em zBack, t = 0) e final (em zFront, t = 1)
    float startHeight;
    float endHeight;
    Vec3 normal;
    float slopeAngleRadians;       // atan2(endHeight - startHeight, zBack - zFront)

    bool active;

    // Flags independentes de deduplicacao para colisao contra o corpo solido da rampa
    bool hitTriggered;
    bool ownerHitTriggered;
    bool dogAiHitTriggered;

    WalkableSurface()
        : id(0),
          segmentId(-1),
          ownerObstacleId(0),
          lane(0),
          type(SurfaceType::Ground),
          minX(-1000.0f),
          maxX(1000.0f),
          zFront(-100000.0f),
          zBack(100000.0f),
          startHeight(0.0f),
          endHeight(0.0f),
          normal(0.0f, 1.0f, 0.0f),
          slopeAngleRadians(0.0f),
          active(true),
          hitTriggered(false),
          ownerHitTriggered(false),
          dogAiHitTriggered(false) {}

    float lengthZ() const {
        const float len = zBack - zFront;
        return (len > kEpsilon) ? len : kEpsilon;
    }

    float maxHeight() const {
        return (startHeight >= endHeight) ? startHeight : endHeight;
    }

    float minHeight() const {
        return (startHeight <= endHeight) ? startHeight : endHeight;
    }

    // Progresso normalizado t in [0, 1] ao longo do eixo longitudinal (-Z).
    // Em zBack (entrada): t = 0 -> startHeight. Em zFront (saida): t = 1 -> endHeight.
    float progressAtZ(float z) const {
        const float len = zBack - zFront;
        if (len <= kEpsilon) {
            return 0.0f;
        }
        return clamp((zBack - z) / len, 0.0f, 1.0f);
    }

    // Altura exata da superficie em um Z especificado (h(t) = h0 + (h1 - h0) * t).
    float heightAtZ(float z) const {
        if (type == SurfaceType::Ground) {
            return 0.0f;
        }
        if (type == SurfaceType::FlatPlatform) {
            return endHeight;
        }
        const float t = progressAtZ(z);
        return startHeight + (endHeight - startHeight) * t;
    }

    // Altura efetiva de contato considerando a base longitudinal do personagem:
    // em rampas ascendentes, o contato dianteiro alcanca endHeight exatamente ao chegar em zFront,
    // eliminando colisao falsa na emenda rampa -> caminhao/van.
    float contactHeightForFootprint(float centerZ, float halfLength) const {
        if (type != SurfaceType::Ramp) {
            return heightAtZ(centerZ);
        }
        if (endHeight > startHeight) {
            const float sampleZ = clamp(centerZ - halfLength * 0.50f, zFront, zBack);
            return heightAtZ(sampleZ);
        }
        if (endHeight < startHeight) {
            const float sampleZ = clamp(centerZ + halfLength * 0.50f, zFront, zBack);
            return heightAtZ(sampleZ);
        }
        return startHeight;
    }

    // Avalia apoio horizontal considerando a largura e o comprimento fisicos da base
    // (evita tanto o uso ingenuo de ponto unico quanto flutuacao na borda lateral).
    bool supportsFootprint(float x, float z, float halfWidth, float halfLength) const {
        if (!active) {
            return false;
        }
        if (type == SurfaceType::Ground) {
            return true;
        }
        // Exige que o centro do personagem esteja dentro da superficie com pequena margem
        // proporcional a base fisica (garante apoio real sem cair prematuramente nas emendas).
        const float xMargin = halfWidth * config::kSurfaceSupportFootprintFactor;
        if (x < (minX - xMargin) || x > (maxX + xMargin)) {
            return false;
        }
        // Em Z, exige sobreposicao da base fisica [z - halfLength, z + halfLength] com [zFront, zBack]
        const float zMin = z - halfLength * 0.55f;
        const float zMax = z + halfLength * 0.55f;
        return (zMax >= zFront && zMin <= zBack);
    }

    // Caixa envolvente da rampa ou plataforma (usada apenas como broad phase / debug)
    AABB broadBounds() const {
        return AABB(
            Vec3(minX, 0.0f, zFront),
            Vec3(maxX, maxHeight(), zBack)
        );
    }

    static WalkableSurface makeGround();

    static WalkableSurface makeFlatPlatform(
        std::uint64_t id,
        int segmentId,
        std::uint64_t ownerObstacleId,
        int lane,
        float centerX,
        float width,
        float zFront,
        float zBack,
        float height
    );

    static WalkableSurface makeRamp(
        std::uint64_t id,
        int segmentId,
        int lane,
        float centerX,
        float width,
        float zFront,
        float zBack,
        float startHeight,
        float endHeight
    );
};

// Resultado do contato vertical de uma entidade em um passo fixo de simulacao.
struct SurfaceContact {
    std::uint64_t surfaceId;
    std::uint64_t previousSurfaceId;
    std::uint64_t ownerObstacleId;
    SurfaceType surfaceType;
    ContactType contactType;
    float supportHeight;
    float slopeAngleRadians;
    Vec3 normal;
    bool grounded;

    SurfaceContact()
        : surfaceId(0),
          previousSurfaceId(0),
          ownerObstacleId(0),
          surfaceType(SurfaceType::Ground),
          contactType(ContactType::Support),
          supportHeight(0.0f),
          slopeAngleRadians(0.0f),
          normal(0.0f, 1.0f, 0.0f),
          grounded(true) {}
};

// Entrada para resolucao vertical fisica continua (Player, OwnerAI ou DogAI)
struct VerticalResolutionInput {
    Vec3 previousPosition;
    Vec3 tentativePosition;
    float verticalVelocity;
    float halfWidth;
    float halfLength;
    float entityHeight;
    bool wasGrounded;
    std::uint64_t previousSurfaceId;

    VerticalResolutionInput()
        : previousPosition(0.0f, 0.0f, 0.0f),
          tentativePosition(0.0f, 0.0f, 0.0f),
          verticalVelocity(0.0f),
          halfWidth(config::kPlayerHalfWidth),
          halfLength(config::kPlayerHalfLength),
          entityHeight(config::kPlayerNormalHeight),
          wasGrounded(true),
          previousSurfaceId(0) {}
};

struct VerticalResolutionOutput {
    float resolvedY;
    float resolvedVerticalVelocity;
    bool grounded;
    bool landedThisStep;
    bool leftSurfaceThisStep;
    SurfaceContact contact;

    VerticalResolutionOutput()
        : resolvedY(0.0f),
          resolvedVerticalVelocity(0.0f),
          grounded(true),
          landedThisStep(false),
          leftSurfaceThisStep(false),
          contact() {}
};

// Sistema puro de consulta e sustentacao vertical (ZERO dependencias de OpenGL).
class SurfaceSystem {
public:
    // Bit de marcacao para diferenciar IDs sinteticos de topo de obstaculo convencional
    // dos IDs de WalkableSurface registrados em Segment::surfaces.
    static constexpr std::uint64_t kObstacleTopSurfaceFlag =
        (static_cast<std::uint64_t>(1u) << 62);

    static std::uint64_t makeObstacleTopSurfaceId(std::uint64_t obstacleId) {
        return kObstacleTopSurfaceFlag | obstacleId;
    }

    static bool isObstacleTopSurfaceId(std::uint64_t surfaceId) {
        return (surfaceId & kObstacleTopSurfaceFlag) != 0u;
    }

    static std::uint64_t extractObstacleIdFromTopSurface(std::uint64_t surfaceId) {
        return surfaceId & ~kObstacleTopSurfaceFlag;
    }

    // Localiza superficie ativa pelo ID estavel (retorna nullptr se reciclada ou inexistente).
    static const WalkableSurface* findSurfaceById(const World& world, std::uint64_t surfaceId);

    // Consulta a superficie mais alta diretamente abaixo ou no nivel da base do personagem
    // (usada para sombra de contato e telemetria sem afetar a fisica).
    static float queryShadowHeightUnder(
        const World& world,
        float x,
        float z,
        float halfWidth,
        float halfLength,
        float feetY
    );

    // Resolve sustentacao em chao, rampas lineares e plataformas elevadas,
    // aterrissagem continua anti-tunneling (inclusive fast-fall) e queda natural ao sair de bordas.
    static VerticalResolutionOutput resolveVerticalMovement(
        const World& world,
        const VerticalResolutionInput& input
    );

    // Utilidades fisicas reais para validar geracao procedural de saltos entre plataformas e muros.
    static float computeMaxJumpHeight(float jumpInitialVelocity, float gravity);
    static float computeDiscreteMaxJumpHeight(float jumpInitialVelocity, float gravity, float dt = config::kFixedTimeStep);
    static float computeJumpFlightTime(float jumpInitialVelocity, float gravity, float deltaHeight);
    static float computeDiscreteFlightTime(float launchY, float jumpInitialVelocity, float gravity, float targetY, float dt = config::kFixedTimeStep);
    static float sampleBallisticHeight(float launchY, float jumpInitialVelocity, float gravity, float elapsedTime, float dt = config::kFixedTimeStep);
    static float computeMaxReachableHorizontalGap(
        float speed,
        float jumpInitialVelocity,
        float gravity,
        float deltaHeight,
        float halfLength
    );

    struct WallClearanceWindow {
        bool valid;
        float tEnter;
        float tExit;
        float minWallDist;
        float maxWallDist;
        float optimalWallDist;
        float apexY;
        float flightTimeToGround;

        WallClearanceWindow()
            : valid(false),
              tEnter(0.0f),
              tExit(0.0f),
              minWallDist(0.0f),
              maxWallDist(0.0f),
              optimalWallDist(0.0f),
              apexY(0.0f),
              flightTimeToGround(0.0f) {}
    };

    // Calcula janela temporal e intervalo horizontal fisicamente validos para um salto impulsionado
    // ultrapassar integralmente um muro (HighWall) considerando velocidade minima, nominal e maxima.
    static WallClearanceWindow computeBoostedWallClearance(
        float launchY,
        float boostVelocity,
        float gravity,
        float wallHeight,
        float wallThickness,
        float entityHalfLength,
        float minSpeed,
        float maxSpeed,
        float nominalSpeed
    );
};

} // namespace paw
