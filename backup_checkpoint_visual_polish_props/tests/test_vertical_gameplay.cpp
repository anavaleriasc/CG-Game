#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "TestFramework.h"
#include "core/FixedTimestep.h"
#include "core/Game.h"
#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/Camera.h"
#include "gameplay/Collision.h"
#include "gameplay/DogAI.h"
#include "gameplay/OwnerAI.h"
#include "gameplay/Player.h"
#include "gameplay/WalkableSurface.h"
#include "gameplay/World.h"

namespace {

using namespace paw;

struct StepResult {
    bool hitObstacle;
    CollisionSeverity severity;
    ContactType contactType;
    bool hitUnderside;
    bool hitLateralBounce;
    int biscuitsCollected;

    StepResult()
        : hitObstacle(false),
          severity(CollisionSeverity::None),
          contactType(ContactType::None),
          hitUnderside(false),
          hitLateralBounce(false),
          biscuitsCollected(0) {}
};

// Avanca Player + CollisionSystem em passo fixo 1/60s sobre um World controlado
StepResult stepPlayerInWorld(
    Player& player,
    CollisionSystem& collision,
    World& world,
    float speed,
    float dt = config::kFixedTimeStep
) {
    const AABB prevBounds = player.bounds();
    const bool ceilingBlocked = collision.isCeilingBlocked(
        player.standingBounds(),
        world,
        player.profile().duckHeight
    );
    player.update(dt, speed, ceilingBlocked, world);

    CollisionFrameResult frame;
    collision.evaluatePlayerStep(
        prevBounds,
        player.bounds(),
        player.standingBounds(),
        world,
        frame,
        player.characterType(),
        player.profile().duckHeight,
        player.surfaceContact()
    );

    if (frame.hitUnderside) {
        player.applyUndersideBump(frame.undersideCeilingY);
    }
    if (frame.hitLateralBounce) {
        player.applyLateralBounce(
            frame.lateralBounceLane,
            frame.lateralBounceDirection,
            frame.lateralBounceWallX
        );
    }

    StepResult out;
    out.hitUnderside = frame.hitUnderside;
    out.hitLateralBounce = frame.hitLateralBounce;
    out.biscuitsCollected = frame.biscuitsCollected;
    out.contactType = frame.lastContactType;
    if (!frame.enteredObstacles.empty()) {
        out.hitObstacle = true;
        out.severity = frame.enteredObstacles[0].severity;
        out.contactType = frame.enteredObstacles[0].contactType;
        for (std::size_t i = 1; i < frame.enteredObstacles.size(); ++i) {
            if (frame.enteredObstacles[i].severity == CollisionSeverity::Major) {
                out.severity = CollisionSeverity::Major;
                out.contactType = frame.enteredObstacles[i].contactType;
                break;
            }
        }
    }
    return out;
}

} // namespace

// ============================================================================
// 28.1 — Testes de superficies transitaveis
// ============================================================================

PAW_TEST(VerticalSurface_GroundPlatformAndRampHeightQueriesAndBounds) {
    const WalkableSurface ground = WalkableSurface::makeGround();
    PAW_EXPECT_EQ(ground.id, static_cast<std::uint64_t>(0));
    PAW_EXPECT_TRUE(ground.type == SurfaceType::Ground);
    PAW_EXPECT_NEAR(ground.heightAtZ(-12.3f), 0.0f, 1e-4);
    PAW_EXPECT_TRUE(ground.supportsFootprint(0.0f, -12.3f, 0.30f, 0.58f));

    // Plataforma plana em faixa 0, Z in [-24.2, -16.0], altura 2.25m
    const WalkableSurface roof = WalkableSurface::makeFlatPlatform(
        100u, 1, 50u, 0,
        0.0f, config::kTruckWidth,
        -24.2f, -16.0f, config::kTruckHeight
    );
    PAW_EXPECT_TRUE(roof.type == SurfaceType::FlatPlatform);
    PAW_EXPECT_NEAR(roof.heightAtZ(-16.0f), config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(roof.heightAtZ(-20.1f), config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(roof.heightAtZ(-24.2f), config::kTruckHeight, 1e-4);
    PAW_EXPECT_TRUE(roof.supportsFootprint(0.0f, -20.0f, 0.30f, 0.58f));
    PAW_EXPECT_FALSE(roof.supportsFootprint(config::laneToWorldX(1), -20.0f, 0.30f, 0.58f));
    PAW_EXPECT_FALSE(roof.supportsFootprint(0.0f, -14.0f, 0.30f, 0.58f));

    // Rampa linear conectada exatamente em zFront = -16.0f (zBack = -10.0f -> zFront = -16.0f)
    const WalkableSurface ramp = WalkableSurface::makeRamp(
        101u, 1, 0,
        0.0f, config::kRampWidth,
        -16.0f, -10.0f,
        0.0f, config::kTruckHeight
    );
    PAW_EXPECT_TRUE(ramp.type == SurfaceType::Ramp);
    PAW_EXPECT_NEAR(ramp.progressAtZ(-10.0f), 0.0f, 1e-4);
    PAW_EXPECT_NEAR(ramp.progressAtZ(-11.5f), 0.25f, 1e-4);
    PAW_EXPECT_NEAR(ramp.progressAtZ(-13.0f), 0.50f, 1e-4);
    PAW_EXPECT_NEAR(ramp.progressAtZ(-14.5f), 0.75f, 1e-4);
    PAW_EXPECT_NEAR(ramp.progressAtZ(-16.0f), 1.0f, 1e-4);

    // h(t) = h0 + (h1 - h0) * t
    PAW_EXPECT_NEAR(ramp.heightAtZ(-10.0f), 0.0f, 1e-4);
    PAW_EXPECT_NEAR(ramp.heightAtZ(-11.5f), 0.25f * config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(ramp.heightAtZ(-13.0f), 0.50f * config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(ramp.heightAtZ(-14.5f), 0.75f * config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(ramp.heightAtZ(-16.0f), config::kTruckHeight, 1e-4);
    PAW_EXPECT_NEAR(ramp.endHeight, roof.endHeight, 1e-4);

    // Normal unitaria com y > 0 e z > 0 (rampa ascendente no sentido -Z) e angulo <= 30 deg
    PAW_EXPECT_NEAR(ramp.normal.length(), 1.0f, 1e-4);
    PAW_EXPECT_TRUE(ramp.normal.y > 0.85f);
    PAW_EXPECT_TRUE(ramp.normal.z > 0.20f);
    const float slopeDeg = ramp.slopeAngleRadians * kRadToDeg;
    PAW_EXPECT_TRUE(slopeDeg > 18.0f && slopeDeg < 24.0f);

    // Superficie invalidada apos reciclagem retorna nullptr em findSurfaceById
    World world;
    world.init(6, 18.0f, 1, 8.0f, 54.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualRamp(777u, 0, -5.0f, 6.0f, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(SurfaceSystem::findSurfaceById(world, 777u) != nullptr);

    // Avanca o suficiente para reciclar o segmento onde a superficie 777u estava (sem ocupa-la)
    for (int step = 0; step < 30; ++step) {
        const float z = -10.0f * static_cast<float>(step);
        world.update(z, z + 6.0f, 0.0f, 0u, 0u);
    }
    PAW_EXPECT_TRUE(SurfaceSystem::findSurfaceById(world, 777u) == nullptr);
}

PAW_TEST(VerticalSurface_MultipleNearbySurfacesSelectsPhysicallyReachable) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Faixa 0: reboque baixo (0.78m); Faixa 1: caminhao alto (2.25m) no mesmo intervalo Z
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(
        10u, 110u, ObstacleVisualStyle::LoadingTrailer, 0, -10.0f
    ));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(
        11u, 111u, ObstacleVisualStyle::ParkedTruck, 1, -10.0f
    ));

    // Entidade descendo sobre a faixa 0 em Y = 0.85 -> 0.72 deve selecionar o reboque #110, nunca o caminhao #111
    VerticalResolutionInput input;
    input.previousPosition = Vec3(0.0f, 0.86f, -12.0f);
    input.tentativePosition = Vec3(0.0f, 0.72f, -12.2f);
    input.verticalVelocity = -4.0f;
    input.wasGrounded = false;
    input.previousSurfaceId = 0u;

    const VerticalResolutionOutput out = SurfaceSystem::resolveVerticalMovement(world, input);
    PAW_EXPECT_TRUE(out.grounded);
    PAW_EXPECT_TRUE(out.landedThisStep);
    PAW_EXPECT_EQ(out.contact.surfaceId, static_cast<std::uint64_t>(110u));
    PAW_EXPECT_NEAR(out.resolvedY, config::kTrailerHeight, 1e-3);

    // Entidade correndo no chao (Y = 0) em faixa 1 NAO deve ser teleportada para o teto do caminhao (2.25m)
    VerticalResolutionInput groundInput;
    groundInput.previousPosition = Vec3(config::laneToWorldX(1), 0.0f, -9.8f);
    groundInput.tentativePosition = Vec3(config::laneToWorldX(1), 0.0f, -10.2f);
    groundInput.verticalVelocity = 0.0f;
    groundInput.wasGrounded = true;
    groundInput.previousSurfaceId = 0u;

    const VerticalResolutionOutput groundOut = SurfaceSystem::resolveVerticalMovement(world, groundInput);
    PAW_EXPECT_TRUE(groundOut.grounded);
    PAW_EXPECT_EQ(groundOut.contact.surfaceId, static_cast<std::uint64_t>(0u));
    PAW_EXPECT_NEAR(groundOut.resolvedY, 0.0f, 1e-4);
}

// ============================================================================
// 28.2 — Testes de sustentacao (rampa real -> caminhao -> descida natural)
// ============================================================================

PAW_TEST(VerticalSupport_ContinuousRampClimbToTruckRoofAndNaturalEdgeDescent) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Rampa [-16, -10] (0 -> 2.25m) conectada exatamente ao caminhao [-24.2, -16] (2.25m)
    PAW_EXPECT_TRUE(world.addManualRamp(201u, 0, -10.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(202u, 203u, ObstacleVisualStyle::ParkedTruck, 0, -16.0f));

    Player player;
    player.resetAs(CharacterType::Dog);
    CollisionSystem collision;

    bool sawRamp = false;
    bool sawTruckRoof = false;
    bool sawAirborneDropAfterTruck = false;
    bool landedBackOnGround = false;
    int roofFrames = 0;
    float maxY = 0.0f;
    float maxSingleStepRise = 0.0f;
    bool hadAnyDamageCollision = false;

    for (int step = 0; step < 300; ++step) {
        const float prevY = player.position().y;
        const StepResult res = stepPlayerInWorld(player, collision, world, 10.0f);
        if (res.hitObstacle) {
            hadAnyDamageCollision = true;
        }
        const float currY = player.position().y;
        PAW_EXPECT_TRUE(currY >= -1e-4f);

        if (currY > maxY) {
            maxY = currY;
        }
        if (currY - prevY > maxSingleStepRise) {
            maxSingleStepRise = currY - prevY;
        }

        if (player.isGrounded() && player.supportSurfaceType() == SurfaceType::Ramp) {
            sawRamp = true;
            PAW_EXPECT_TRUE(player.supportSlopeDegrees() > 15.0f);
            PAW_EXPECT_TRUE(currY + 0.02f >= prevY); // subida monotona sem oscilar
        }
        if (player.isGrounded() && player.supportSurfaceId() == 203u) {
            sawTruckRoof = true;
            ++roofFrames;
            PAW_EXPECT_NEAR(currY, config::kTruckHeight, 0.02);
        }
        if (sawTruckRoof && !player.isGrounded() && player.position().z < -24.0f) {
            sawAirborneDropAfterTruck = true;
        }
        if (sawAirborneDropAfterTruck && player.isGrounded() && player.supportSurfaceType() == SurfaceType::Ground) {
            landedBackOnGround = true;
            PAW_EXPECT_NEAR(currY, 0.0f, 1e-3);
            break;
        }
    }

    PAW_EXPECT_FALSE(hadAnyDamageCollision);
    PAW_EXPECT_TRUE(sawRamp);
    PAW_EXPECT_TRUE(sawTruckRoof);
    PAW_EXPECT_TRUE(roofFrames >= 30); // corrida continua real sobre o teto
    PAW_EXPECT_NEAR(maxY, config::kTruckHeight, 0.02);
    PAW_EXPECT_TRUE(maxSingleStepRise < 0.16f); // zero teletransporte vertical
    PAW_EXPECT_TRUE(sawAirborneDropAfterTruck);
    PAW_EXPECT_TRUE(landedBackOnGround);
}

PAW_TEST(VerticalSupport_NaturalDescentFromTruckOntoLowerPlatform) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Rampa [-12, -6] -> Caminhao [-20.2, -12] (2.25m) -> espaco 1.5m -> Reboque [-26.7, -21.7] (0.78m)
    PAW_EXPECT_TRUE(world.addManualRamp(210u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(211u, 212u, ObstacleVisualStyle::ParkedTruck, 0, -12.0f));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(213u, 214u, ObstacleVisualStyle::LoadingTrailer, 0, -21.7f));

    Player player;
    player.resetAs(CharacterType::Dog);
    CollisionSystem collision;

    bool visitedTruck = false;
    bool airborneFromTruck = false;
    bool landedOnTrailer = false;
    bool landedOnGroundAfterTrailer = false;
    bool hitAnyObstacle = false;

    for (int step = 0; step < 320; ++step) {
        const StepResult res = stepPlayerInWorld(player, collision, world, 10.0f);
        if (res.hitObstacle) {
            hitAnyObstacle = true;
        }
        if (player.isGrounded() && player.supportSurfaceId() == 212u) {
            visitedTruck = true;
        }
        if (visitedTruck && !player.isGrounded() && !landedOnTrailer) {
            airborneFromTruck = true;
        }
        if (airborneFromTruck && player.isGrounded() && player.supportSurfaceId() == 214u) {
            landedOnTrailer = true;
            PAW_EXPECT_NEAR(player.position().y, config::kTrailerHeight, 0.02);
        }
        if (landedOnTrailer && player.isGrounded() && player.supportSurfaceType() == SurfaceType::Ground) {
            landedOnGroundAfterTrailer = true;
            break;
        }
    }

    PAW_EXPECT_FALSE(hitAnyObstacle);
    PAW_EXPECT_TRUE(visitedTruck);
    PAW_EXPECT_TRUE(airborneFromTruck);
    PAW_EXPECT_TRUE(landedOnTrailer);
    PAW_EXPECT_TRUE(landedOnGroundAfterTrailer);
}

// ============================================================================
// 28.3 — Testes de saltos (chao, rampa, plataformas consecutivas, fast-fall)
// ============================================================================

PAW_TEST(VerticalJump_FromGroundAndMidRampDetachment) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Parte 1: Salto no chao alcanca ~1.86m e retorna a 0
    Player dog;
    dog.resetAs(CharacterType::Dog);
    CollisionSystem collision;

    PAW_EXPECT_TRUE(dog.jump());
    float peakGroundJumpY = 0.0f;
    for (int step = 0; step < 70; ++step) {
        stepPlayerInWorld(dog, collision, world, 8.0f);
        if (dog.position().y > peakGroundJumpY) {
            peakGroundJumpY = dog.position().y;
        }
    }
    // Pico discreto em Euler semi-implicito a 60Hz: v0^2/(2g) - 0.5*v0*dt ~= 1.773m (continuo: 1.858m)
    PAW_EXPECT_NEAR(peakGroundJumpY, 1.773f, 0.05);
    PAW_EXPECT_TRUE(peakGroundJumpY > config::kVanHeight + 0.15f);
    PAW_EXPECT_TRUE(peakGroundJumpY < config::kTruckHeight - 0.35f);
    PAW_EXPECT_TRUE(dog.isGrounded());
    PAW_EXPECT_NEAR(dog.position().y, 0.0f, 1e-3);

    // Parte 2: Salto disparado NO MEIO DA RAMPA descola da inclinacao e supera altura do teto
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualRamp(220u, 0, -10.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(221u, 222u, ObstacleVisualStyle::ParkedTruck, 0, -16.0f));

    dog.resetAs(CharacterType::Dog);
    bool jumpedOnRamp = false;
    bool detachedAboveRamp = false;
    bool landedOnTruckAfterRampJump = false;

    for (int step = 0; step < 220; ++step) {
        if (!jumpedOnRamp && dog.isGrounded() &&
            dog.supportSurfaceType() == SurfaceType::Ramp &&
            dog.position().y >= 0.85f) {
            PAW_EXPECT_TRUE(dog.jump());
            jumpedOnRamp = true;
        }
        const StepResult res = stepPlayerInWorld(dog, collision, world, 9.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);

        if (jumpedOnRamp && !dog.isGrounded() && dog.position().y > config::kTruckHeight + 0.15f) {
            detachedAboveRamp = true;
        }
        if (detachedAboveRamp && dog.isGrounded() && dog.supportSurfaceId() == 222u) {
            landedOnTruckAfterRampJump = true;
            break;
        }
    }

    PAW_EXPECT_TRUE(jumpedOnRamp);
    PAW_EXPECT_TRUE(detachedAboveRamp);
    PAW_EXPECT_TRUE(landedOnTruckAfterRampJump);
}

PAW_TEST(VerticalJump_ConsecutiveTrucksAndAscendingVanToTruck) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Cenario A: Rampa -> Caminhao 1 -> Gap 3.0m -> Caminhao 2 (mesma altura 2.25m)
    PAW_EXPECT_TRUE(world.addManualRamp(230u, 0, -8.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(231u, 232u, ObstacleVisualStyle::ParkedTruck, 0, -14.0f));
    // Caminhao 1 termina em -22.2; gap 3.0m -> Caminhao 2 inicia em -25.2
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(233u, 234u, ObstacleVisualStyle::ParkedTruck, 0, -25.2f));

    Player player;
    player.resetAs(CharacterType::Dog);
    CollisionSystem collision;

    bool jumpedFromTruck1 = false;
    bool landedOnTruck2 = false;
    for (int step = 0; step < 300; ++step) {
        if (!jumpedFromTruck1 && player.isGrounded() &&
            player.supportSurfaceId() == 232u && player.position().z <= -21.5f) {
            PAW_EXPECT_TRUE(player.jump());
            jumpedFromTruck1 = true;
        }
        const StepResult res = stepPlayerInWorld(player, collision, world, 10.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);
        if (jumpedFromTruck1 && player.isGrounded() && player.supportSurfaceId() == 234u) {
            landedOnTruck2 = true;
            PAW_EXPECT_NEAR(player.position().y, config::kTruckHeight, 0.02);
            break;
        }
    }
    PAW_EXPECT_TRUE(jumpedFromTruck1);
    PAW_EXPECT_TRUE(landedOnTruck2);

    // Cenario B: Salto ascendente Van (1.52m) -> Gap 2.4m -> Caminhao (2.25m, dH = +0.73m < 1.86m)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualRamp(240u, 0, -6.0f, config::kRampVanLength, 0.0f, config::kVanHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(241u, 242u, ObstacleVisualStyle::ParkedVan, 0, -11.0f));
    // Van termina em -16.5; gap 2.4m -> Caminhao inicia em -18.9
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(243u, 244u, ObstacleVisualStyle::ParkedTruck, 0, -18.9f));

    player.resetAs(CharacterType::Dog);
    bool jumpedFromVan = false;
    bool landedOnHigherTruck = false;
    for (int step = 0; step < 280; ++step) {
        if (!jumpedFromVan && player.isGrounded() &&
            player.supportSurfaceId() == 242u && player.position().z <= -15.9f) {
            PAW_EXPECT_TRUE(player.jump());
            jumpedFromVan = true;
        }
        const StepResult res = stepPlayerInWorld(player, collision, world, 10.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);
        if (jumpedFromVan && player.isGrounded() && player.supportSurfaceId() == 244u) {
            landedOnHigherTruck = true;
            PAW_EXPECT_NEAR(player.position().y, config::kTruckHeight, 0.02);
            break;
        }
    }
    PAW_EXPECT_TRUE(jumpedFromVan);
    PAW_EXPECT_TRUE(landedOnHigherTruck);
}

PAW_TEST(VerticalJump_UnreachableDirectTruckFailsAndFastFallPreventsTunneling) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Cenario A: Tentar saltar diretamente do chao (pico ~1.86m) para cima de um caminhao (2.25m) -> colide!
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(250u, 251u, ObstacleVisualStyle::ParkedTruck, 0, -8.0f));

    Player player;
    player.resetAs(CharacterType::Dog);
    CollisionSystem collision;

    bool jumped = false;
    bool hitMajorWall = false;
    for (int step = 0; step < 120; ++step) {
        if (!jumped && player.position().z <= -5.2f) {
            PAW_EXPECT_TRUE(player.jump());
            jumped = true;
        }
        const StepResult res = stepPlayerInWorld(player, collision, world, 10.0f);
        if (res.hitObstacle) {
            PAW_EXPECT_TRUE(res.severity == CollisionSeverity::Major);
            PAW_EXPECT_TRUE(res.contactType == ContactType::FrontalCollision);
            hitMajorWall = true;
            break;
        }
    }
    PAW_EXPECT_TRUE(jumped);
    PAW_EXPECT_TRUE(hitMajorWall);
    PAW_EXPECT_TRUE(player.supportSurfaceId() != 251u);

    // Cenario B: Fast-fall em alta velocidade (16 m/s) sobre Reboque (0.78m) e troca lateral aerea
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualRamp(252u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(253u, 254u, ObstacleVisualStyle::ParkedTruck, 0, -12.0f));
    // Reboque longo na faixa 1 logo apos o fim do caminhao (-20.2) para testar fast-fall + controle lateral aereo
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(255u, 256u, ObstacleVisualStyle::LoadingTrailer, 1, -22.2f));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(257u, 258u, ObstacleVisualStyle::LoadingTrailer, 1, -27.2f));

    player.resetAs(CharacterType::Dog);
    bool triggeredFastFall = false;
    bool landedOnTrailerViaFastFall = false;
    for (int step = 0; step < 260; ++step) {
        if (!triggeredFastFall && player.isGrounded() &&
            player.supportSurfaceId() == 254u && player.position().z <= -19.5f) {
            PAW_EXPECT_TRUE(player.jump());
            PAW_EXPECT_TRUE(player.moveRight()); // controle lateral no ar para faixa 1
        }
        if (!triggeredFastFall && !player.isGrounded() &&
            player.position().z <= -22.5f && player.position().y > config::kTrailerHeight + 0.5f) {
            PAW_EXPECT_TRUE(player.triggerFastFall());
            triggeredFastFall = true;
        }
        const StepResult res = stepPlayerInWorld(player, collision, world, 16.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);
        if (triggeredFastFall && player.isGrounded() &&
            (player.supportSurfaceId() == 256u || player.supportSurfaceId() == 258u)) {
            landedOnTrailerViaFastFall = true;
            PAW_EXPECT_NEAR(player.position().y, config::kTrailerHeight, 0.02);
            break;
        }
    }
    PAW_EXPECT_TRUE(triggeredFastFall);
    PAW_EXPECT_TRUE(landedOnTrailerViaFastFall);
}

// ============================================================================
// 28.4 — Testes de colisoes (frontal, lateral, corpo da rampa, face inferior, swept)
// ============================================================================

PAW_TEST(VerticalCollision_FrontalLateralAndRampSideAreMajorWhileTopSupportIsSafe) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    CollisionSystem collision;

    // 1. Colisao frontal contra caminhao em alta velocidade (16 m/s anti-tunneling)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(301u, 302u, ObstacleVisualStyle::ParkedTruck, 0, -10.0f));
    Player dog;
    dog.resetAs(CharacterType::Dog);
    bool hitFrontal = false;
    for (int step = 0; step < 80; ++step) {
        const StepResult res = stepPlayerInWorld(dog, collision, world, 16.0f);
        if (res.hitObstacle) {
            PAW_EXPECT_TRUE(res.severity == CollisionSeverity::Major);
            PAW_EXPECT_TRUE(res.contactType == ContactType::FrontalCollision);
            hitFrontal = true;
            break;
        }
    }
    PAW_EXPECT_TRUE(hitFrontal);

    // 2. Colisao lateral no chao contra a lateral solida de um caminhao -> Minor + rebote (NAO Game Over imediato)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(303u, 304u, ObstacleVisualStyle::ParkedTruck, 0, -6.0f));
    dog.resetAs(CharacterType::Dog);
    dog.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -9.0f));
    PAW_EXPECT_TRUE(dog.moveRight());
    bool hitLateral = false;
    for (int step = 0; step < 30; ++step) {
        const StepResult res = stepPlayerInWorld(dog, collision, world, 8.0f);
        if (res.hitObstacle) {
            PAW_EXPECT_TRUE(res.severity == CollisionSeverity::Minor);
            PAW_EXPECT_TRUE(res.contactType == ContactType::LateralCollision);
            PAW_EXPECT_TRUE(res.hitLateralBounce);
            hitLateral = true;
        }
    }
    PAW_EXPECT_TRUE(hitLateral);
    PAW_EXPECT_EQ(dog.currentLane(), -1); // empurrado de volta a faixa segura de origem

    // 3. Colisao lateral contra a cunha solida (parte alta > 0.36m) de uma rampa -> RampBodyCollision (Minor + rebote)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualRamp(305u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    dog.resetAs(CharacterType::Dog);
    // Z = -10.0f na rampa [-12, -6] tem altura = (4/6)*2.25 = 1.50m >> 0.36m
    dog.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -9.2f));
    PAW_EXPECT_TRUE(dog.moveRight());
    bool hitRampBody = false;
    for (int step = 0; step < 25; ++step) {
        const StepResult res = stepPlayerInWorld(dog, collision, world, 6.0f);
        if (res.hitObstacle) {
            PAW_EXPECT_TRUE(res.severity == CollisionSeverity::Minor);
            PAW_EXPECT_TRUE(res.contactType == ContactType::RampBodyCollision);
            PAW_EXPECT_TRUE(res.hitLateralBounce);
            hitRampBody = true;
        }
    }
    PAW_EXPECT_TRUE(hitRampBody);
    PAW_EXPECT_EQ(dog.currentLane(), -1);
}

PAW_TEST(VerticalCollision_LateralHitHighObstaclesNotGameOverAndRebounds) {
    // 1. Modo Fuga: bater lateralmente em carro alto (HighBlocking) NAO e Game Over, empurra de volta e aplica tropeco leve
    {
        Game game("build/test_lat_hs.dat", "build/test_lat_rr.dat");
        game.startGameWithSeed(GameMode::Escape, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 18.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            World::createCanonicalObstacle(340u, ObstacleType::HighBlocking, ObstacleVisualStyle::ParkedCar, 0, -10.0f)
        ));

        game.mutablePlayerForTest().setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -9.2f));
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int step = 0; step < 30; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
        }

        PAW_EXPECT_TRUE(game.state() == GameState::Playing); // NAO e Game Over!
        PAW_EXPECT_TRUE(game.gameOverReason() == GameOverReason::None);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_TRUE(game.player().isRecovering());
        PAW_EXPECT_EQ(game.player().currentLane(), -1); // rebateu de volta sem atravessar o carro
    }

    // 2. Modo Fuga: bater lateralmente em caminhao (WalkableVehicle) NAO e Game Over;
    //    bater lateralmente em um SEGUNDO obstaculo alto distinto dentro de 5s -> RepeatedMinorCollision!
    {
        Game game("build/test_lat_hs.dat", "build/test_lat_rr.dat");
        game.startGameWithSeed(GameMode::Escape, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 22.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            341u, 342u, ObstacleVisualStyle::ParkedTruck, 0, -6.0f
        ));
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            343u, 344u, ObstacleVisualStyle::ParkedTruck, 0, -16.0f
        ));

        game.mutablePlayerForTest().setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -8.5f));
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int step = 0; step < 25; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_EQ(game.player().currentLane(), -1);

        // Tentar empurrar novamente contra o MESMO caminhao ainda rebate sem atravessar
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int step = 0; step < 18; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.player().currentLane(), -1);

        // Ao chegar ao lado do SEGUNDO caminhao (dentro da janela de vulnerabilidade de 5s), 2o impacto lateral -> Game Over leve repetido
        while (game.player().position().z > -18.5f && game.state() == GameState::Playing) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int step = 0; step < 25 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.state() == GameState::GameOver);
        PAW_EXPECT_TRUE(game.gameOverReason() == GameOverReason::RepeatedMinorCollision);
    }

    // 3. Modo Resgate (Tutora): bater lateralmente em caminhao/obstaculo alto tambem NAO e Game Over e rebate de volta
    {
        Game game("build/test_lat_hs.dat", "build/test_lat_rr.dat");
        game.startGameWithSeed(GameMode::Rescue, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            345u, 346u, ObstacleVisualStyle::ParkedTruck, 0, -6.0f
        ));
        game.mutablePlayerForTest().setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, -8.5f));
        PAW_EXPECT_TRUE(game.movePlayerRight());
        for (int step = 0; step < 30; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
        }
        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 1);
        PAW_EXPECT_TRUE(game.player().isVulnerable());
        PAW_EXPECT_EQ(game.player().currentLane(), -1);
    }

    std::remove("build/test_lat_hs.dat");
    std::remove("build/test_lat_rr.dat");
}

PAW_TEST(VerticalCollision_LandingFromAirOntoAnyObstacleIsNotGameOver) {
    // 1. Modo Fuga: cair do teto de um caminhao (2.25m) em cima de um carro alto (HighBlocking, 2.05m)
    //    pousa sobre o carro, NAO gera Game Over, e desce naturalmente apos sair dele
    {
        Game game("build/test_top_hs.dat", "build/test_top_rr.dat");
        game.startGameWithSeed(GameMode::Escape, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 22.0f), config::kOwnerInitialSpeed);

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualWalkableVehicle(
            350u, 351u, ObstacleVisualStyle::ParkedTruck, 0, -4.0f
        ));
        // Caminhao termina em -12.2f; carro alto centralizado em -14.8f (zBack ~= -13.28f, max.y = 2.05m)
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            World::createCanonicalObstacle(352u, ObstacleType::HighBlocking, ObstacleVisualStyle::ParkedCar, 0, -14.8f)
        ));

        game.mutablePlayerForTest().setGroundedSupportForTest(
            Vec3(0.0f, config::kTruckHeight, -10.0f), 351u, SurfaceType::FlatPlatform
        );

        bool landedOnParkedCar = false;
        bool returnedToGround = false;
        for (int step = 0; step < 220 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().isGrounded() &&
                game.player().surfaceContact().ownerObstacleId == 352u) {
                landedOnParkedCar = true;
                PAW_EXPECT_NEAR(game.player().position().y, 2.05f, 0.03);
            }
            if (landedOnParkedCar && game.player().isGrounded() &&
                game.player().supportSurfaceType() == SurfaceType::Ground) {
                returnedToGround = true;
                break;
            }
        }

        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(landedOnParkedCar);
        PAW_EXPECT_TRUE(returnedToGround);
    }

    // 2. Modo Fuga: saltar do chao e cair em cima de uma caixa baixa (LowJumpable, 0.68m)
    //    MESMO ja estando vulneravel -> pousa na caixa, zero colisao e NAO e Game Over!
    {
        Game game("build/test_top_hs.dat", "build/test_top_rr.dat");
        game.startGameWithSeed(GameMode::Escape, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 22.0f), config::kOwnerInitialSpeed);
        game.mutablePlayerForTest().applyMinorCollision(); // ja vulneravel (qualquer colisao leve mataria!)

        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            World::createCanonicalObstacle(353u, ObstacleType::LowJumpable, ObstacleVisualStyle::SmallCrate, 0, -4.0f)
        ));

        // Posiciona no ar caindo exatamente sobre a caixa em Z = -3.8
        game.mutablePlayerForTest().setPositionForTest(Vec3(0.0f, 1.20f, -3.5f));
        bool landedOnCrate = false;
        for (int step = 0; step < 90 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().isGrounded() &&
                game.player().surfaceContact().ownerObstacleId == 353u) {
                landedOnCrate = true;
                PAW_EXPECT_NEAR(game.player().position().y, 0.68f, 0.03);
            }
        }

        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(landedOnCrate);
    }

    // 3. Fast-fall do ar em cima de lixeira grande (HighBlocking, 2.00m) -> aterrissa em 2.00m sem Game Over
    {
        Game game("build/test_top_hs.dat", "build/test_top_rr.dat");
        game.startGameWithSeed(GameMode::Escape, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        game.mutableOwnerForTest().setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, 22.0f), config::kOwnerInitialSpeed);
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            World::createCanonicalObstacle(354u, ObstacleType::HighBlocking, ObstacleVisualStyle::LargeTrashBin, 0, -12.0f)
        ));

        game.mutablePlayerForTest().setPositionForTest(Vec3(0.0f, 2.80f, -11.0f));
        PAW_EXPECT_TRUE(game.duckOrFastFallPlayer()); // aciona fast-fall no ar
        bool landedOnBin = false;
        for (int step = 0; step < 80 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().isGrounded() &&
                game.player().surfaceContact().ownerObstacleId == 354u) {
                landedOnBin = true;
                PAW_EXPECT_NEAR(game.player().position().y, 2.00f, 0.03);
                break;
            }
        }
        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(landedOnBin);
    }

    // 4. Modo Resgate (Tutora): cair do ar em cima de NARROW_PASSAGE (2.05m, grave frontalmente) -> pousa sem Game Over!
    {
        Game game("build/test_top_hs.dat", "build/test_top_rr.dat");
        game.startGameWithSeed(GameMode::Rescue, 20261208u);
        game.mutableWorldForTest().clearAllGameplayEntities();
        PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
            World::createCanonicalObstacle(355u, ObstacleType::NarrowPassage, ObstacleVisualStyle::DogGatePassage, 0, -10.0f, GameMode::Rescue)
        ));

        // Tempo para cair 0.50m (2.55 -> 2.05m) sob g=-28 e ~0.189s -> a 8.4m/s percorre ~1.59m (-8.4 -> -9.99m)
        game.mutablePlayerForTest().setPositionForTest(Vec3(0.0f, 2.55f, -8.4f));
        bool landedOnGateTop = false;
        for (int step = 0; step < 80 && game.state() == GameState::Playing; ++step) {
            game.fixedUpdate(config::kFixedTimeStep);
            if (game.player().isGrounded() &&
                game.player().surfaceContact().ownerObstacleId == 355u) {
                landedOnGateTop = true;
                PAW_EXPECT_NEAR(game.player().position().y, config::kNarrowPassageTopY, 0.03);
                break;
            }
        }
        PAW_EXPECT_TRUE(game.state() == GameState::Playing);
        PAW_EXPECT_EQ(game.totalCollisions(), 0);
        PAW_EXPECT_TRUE(landedOnGateTop);
    }

    std::remove("build/test_top_hs.dat");
    std::remove("build/test_top_rr.dat");
}

PAW_TEST(VerticalCollision_UndersideBumpAndPreservedMinorVulnerabilityRules) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();
    CollisionSystem collision;

    // 1. Teste de face inferior (UndersideCollision): estrutura elevada suspensa [1.40m, 2.20m]
    Obstacle elevatedDeck;
    elevatedDeck.id = 320u;
    elevatedDeck.type = ObstacleType::WalkableVehicle;
    elevatedDeck.visualStyle = ObstacleVisualStyle::ConstructionPlatform;
    elevatedDeck.lane = 0;
    elevatedDeck.position = Vec3(0.0f, 0.0f, -10.0f);
    elevatedDeck.bounds = AABB(Vec3(-0.92f, 1.40f, -13.0f), Vec3(0.92f, 2.20f, -7.0f));
    PAW_EXPECT_TRUE(world.addManualObstacle(elevatedDeck));

    Player dog;
    dog.resetAs(CharacterType::Dog);
    dog.setPositionForTest(Vec3(0.0f, 0.0f, -9.0f));
    PAW_EXPECT_TRUE(dog.jump()); // tenta subir para 1.86m, mas topo do cachorro (y + 0.65) bate em 1.40m

    bool bumpedUnderside = false;
    for (int step = 0; step < 30; ++step) {
        const StepResult res = stepPlayerInWorld(dog, collision, world, 4.0f);
        if (res.hitUnderside) {
            bumpedUnderside = true;
            PAW_EXPECT_TRUE(res.contactType == ContactType::UndersideCollision);
            PAW_EXPECT_FALSE(res.hitObstacle); // impacto inferior limita subida sem atravessar
            PAW_EXPECT_TRUE(dog.verticalVelocity() <= 0.0f);
            PAW_EXPECT_TRUE(dog.position().y + dog.currentHeight() <= 1.41f);
            break;
        }
    }
    PAW_EXPECT_TRUE(bumpedUnderside);

    // 2. Preservacao da regra de 2 colisoes leves na janela de 5s -> RepeatedMinorCollision
    Game game("build/test_vert_minor_hs.dat", "build/test_vert_minor_rr.dat");
    game.startGameWithSeed(GameMode::Escape, 20261208u);
    game.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        World::createCanonicalObstacle(330u, ObstacleType::LowJumpable, ObstacleVisualStyle::Cone, 0, -5.0f)
    ));
    PAW_EXPECT_TRUE(game.mutableWorldForTest().addManualObstacle(
        World::createCanonicalObstacle(331u, ObstacleType::LowJumpable, ObstacleVisualStyle::Cone, 0, -10.0f)
    ));

    bool sawVulnerableAfterFirst = false;
    for (int step = 0; step < 180 && game.state() == GameState::Playing; ++step) {
        game.fixedUpdate(config::kFixedTimeStep);
        if (game.player().isVulnerable() && game.totalCollisions() == 1) {
            sawVulnerableAfterFirst = true;
        }
    }
    PAW_EXPECT_TRUE(sawVulnerableAfterFirst);
    PAW_EXPECT_TRUE(game.state() == GameState::GameOver);
    PAW_EXPECT_TRUE(game.gameOverReason() == GameOverReason::RepeatedMinorCollision);

    std::remove("build/test_vert_minor_hs.dat");
    std::remove("build/test_vert_minor_rr.dat");
}

// ============================================================================
// 28.5 — Testes de mudanca lateral em plataformas elevadas
// ============================================================================

PAW_TEST(VerticalLateral_AdjacentSameHeightStepDownEmptyDropAndBlockedStepUp) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    CollisionSystem collision;

    // 1. Transicao lateral suave entre duas vans adjacentes da mesma altura (1.52m) -> sem colisao, permanece em 1.52m
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(401u, 402u, ObstacleVisualStyle::ParkedVan, 0, -5.0f));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(403u, 404u, ObstacleVisualStyle::ParkedVan, 1, -5.0f));

    Player player;
    player.resetAs(CharacterType::Dog);
    player.setGroundedSupportForTest(Vec3(0.0f, config::kVanHeight, -6.0f), 402u, SurfaceType::FlatPlatform);
    PAW_EXPECT_TRUE(player.moveRight());
    for (int step = 0; step < 25; ++step) {
        const StepResult res = stepPlayerInWorld(player, collision, world, 6.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);
    }
    PAW_EXPECT_EQ(player.currentLane(), 1);
    PAW_EXPECT_TRUE(player.isGrounded());
    PAW_EXPECT_EQ(player.supportSurfaceId(), static_cast<std::uint64_t>(404u));
    PAW_EXPECT_NEAR(player.position().y, config::kVanHeight, 0.02);

    // 2. Mudanca lateral para plataforma mais baixa (Truck 2.25m -> Trailer 0.78m) -> cai e aterrissa em 0.78m
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(410u, 411u, ObstacleVisualStyle::ParkedTruck, 0, -4.0f));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(412u, 413u, ObstacleVisualStyle::LoadingTrailer, 1, -6.0f));

    player.resetAs(CharacterType::Dog);
    player.setGroundedSupportForTest(Vec3(0.0f, config::kTruckHeight, -5.5f), 411u, SurfaceType::FlatPlatform);
    PAW_EXPECT_TRUE(player.moveRight());
    bool becameAirborne = false;
    bool landedOnLowerTrailer = false;
    for (int step = 0; step < 60; ++step) {
        const StepResult res = stepPlayerInWorld(player, collision, world, 6.0f);
        PAW_EXPECT_FALSE(res.hitObstacle);
        if (!player.isGrounded()) {
            becameAirborne = true;
        }
        if (becameAirborne && player.isGrounded() && player.supportSurfaceId() == 413u) {
            landedOnLowerTrailer = true;
            PAW_EXPECT_NEAR(player.position().y, config::kTrailerHeight, 0.02);
            break;
        }
    }
    PAW_EXPECT_TRUE(becameAirborne);
    PAW_EXPECT_TRUE(landedOnLowerTrailer);

    // 3. Mudanca lateral para plataforma MAIS ALTA sem salto (Trailer 0.78m -> Truck 2.25m) -> LateralCollision Minor + rebote!
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(420u, 421u, ObstacleVisualStyle::LoadingTrailer, 0, -4.0f));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(422u, 423u, ObstacleVisualStyle::ParkedTruck, 1, -4.0f));

    player.resetAs(CharacterType::Dog);
    player.setGroundedSupportForTest(Vec3(0.0f, config::kTrailerHeight, -6.0f), 421u, SurfaceType::FlatPlatform);
    PAW_EXPECT_TRUE(player.moveRight());
    bool blockedLateralUp = false;
    for (int step = 0; step < 25; ++step) {
        const StepResult res = stepPlayerInWorld(player, collision, world, 4.0f);
        if (res.hitObstacle) {
            PAW_EXPECT_TRUE(res.severity == CollisionSeverity::Minor);
            PAW_EXPECT_TRUE(res.contactType == ContactType::LateralCollision);
            PAW_EXPECT_TRUE(res.hitLateralBounce);
            blockedLateralUp = true;
        }
    }
    PAW_EXPECT_TRUE(blockedLateralUp);
    PAW_EXPECT_EQ(player.currentLane(), 0); // empurrado de volta para o reboque (faixa 0)
    PAW_EXPECT_TRUE(player.position().y < 1.2f); // jamais teleportado para o teto de 2.25m

    // 4. Mudanca lateral de plataforma para faixa vazia -> queda natural ate o chao (Y = 0)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(430u, 431u, ObstacleVisualStyle::ParkedVan, 0, -4.0f));
    player.resetAs(CharacterType::Dog);
    player.setGroundedSupportForTest(Vec3(0.0f, config::kVanHeight, -5.0f), 431u, SurfaceType::FlatPlatform);
    PAW_EXPECT_TRUE(player.moveLeft());
    PAW_EXPECT_FALSE(player.moveLeft()); // preserva limite esquerdo (-1)
    bool droppedToGround = false;
    for (int step = 0; step < 60; ++step) {
        stepPlayerInWorld(player, collision, world, 6.0f);
        if (player.isGrounded() && player.supportSurfaceType() == SurfaceType::Ground) {
            droppedToGround = true;
            PAW_EXPECT_NEAR(player.position().y, 0.0f, 1e-3);
            break;
        }
    }
    PAW_EXPECT_TRUE(droppedToGround);
    PAW_EXPECT_EQ(player.currentLane(), -1);
}

// ============================================================================
// 28.6 — Testes de itens 3D (chao, rampa, teto, ar e isolamento por altura)
// ============================================================================

PAW_TEST(VerticalItems_ThreeDimensionalCollectionAndHeightIsolation) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    CollisionSystem collision;

    // 1. Isolamento vertical: jogador no chao NAO coleta biscoito no teto (2.67m) e vice-versa
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualBiscuit(World::createCanonicalBiscuit(501u, 0, config::kElevatedBiscuitOffsetY, -8.0f)));
    PAW_EXPECT_TRUE(world.addManualBiscuit(World::createCanonicalBiscuit(502u, 0, config::kTruckHeight + config::kElevatedBiscuitOffsetY, -8.0f)));

    Player groundDog;
    groundDog.resetAs(CharacterType::Dog);
    int collectedGround = 0;
    for (int step = 0; step < 90; ++step) {
        const StepResult res = stepPlayerInWorld(groundDog, collision, world, 8.0f);
        collectedGround += res.biscuitsCollected;
    }
    PAW_EXPECT_EQ(collectedGround, 1); // somente o biscoito do chao (#501)

    // Agora testa no teto (2.25m): coleta #502, ignora #503 no chao
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(505u, 506u, ObstacleVisualStyle::ParkedTruck, 0, -4.0f));
    PAW_EXPECT_TRUE(world.addManualBiscuit(World::createCanonicalBiscuit(503u, 0, config::kElevatedBiscuitOffsetY, -8.0f)));
    PAW_EXPECT_TRUE(world.addManualBiscuit(World::createCanonicalBiscuit(504u, 0, config::kTruckHeight + config::kElevatedBiscuitOffsetY, -8.0f)));

    Player roofDog;
    roofDog.resetAs(CharacterType::Dog);
    roofDog.setGroundedSupportForTest(Vec3(0.0f, config::kTruckHeight, -5.0f), 506u, SurfaceType::FlatPlatform);
    int collectedRoof = 0;
    for (int step = 0; step < 50; ++step) {
        const StepResult res = stepPlayerInWorld(roofDog, collision, world, 8.0f);
        collectedRoof += res.biscuitsCollected;
    }
    PAW_EXPECT_EQ(collectedRoof, 1); // somente o biscoito do teto (#504)

    // 2. Coleta real completa no Modo Fuga (chao + rampa + teto + salto aereo) e pontuacao/energia
    Game escapeGame("build/test_vert_items_hs.dat", "build/test_vert_items_rr.dat");
    escapeGame.startGameWithSeed(GameMode::Escape, 20261208u);
    escapeGame.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualRamp(510u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualWalkableVehicle(511u, 512u, ObstacleVisualStyle::ParkedTruck, 0, -12.0f));
    // Chao (-3), rampa (-9 -> h=1.125 + 0.42), teto (-15 -> 2.25 + 0.42), ar sobre o teto (-18.5 -> 2.25 + 1.15)
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualBiscuit(World::createCanonicalBiscuit(520u, 0, 0.42f, -3.0f)));
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualBiscuit(World::createCanonicalBiscuit(521u, 0, 1.125f + 0.42f, -9.0f)));
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualBiscuit(World::createCanonicalBiscuit(522u, 0, config::kTruckHeight + 0.42f, -15.0f)));
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualBiscuit(World::createCanonicalBiscuit(523u, 0, config::kTruckHeight + 1.15f, -18.5f)));

    bool jumpedForAirBiscuit = false;
    for (int step = 0; step < 200 && escapeGame.state() == GameState::Playing; ++step) {
        if (!jumpedForAirBiscuit && escapeGame.player().isGrounded() &&
            escapeGame.player().position().z <= -16.8f) {
            PAW_EXPECT_TRUE(escapeGame.jumpPlayer());
            jumpedForAirBiscuit = true;
        }
        escapeGame.fixedUpdate(config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(escapeGame.biscuitsCollected(), 4);
    PAW_EXPECT_NEAR(escapeGame.player().energy(), 40.0f, 1e-3);

    // 3. Coleta elevada no Modo Resgate incrementa inventario de petiscos
    Game rescueGame("build/test_vert_items_hs.dat", "build/test_vert_items_rr.dat");
    rescueGame.startGameWithSeed(GameMode::Rescue, 20261208u);
    rescueGame.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(rescueGame.mutableWorldForTest().addManualRamp(530u, 0, -6.0f, config::kRampVanLength, 0.0f, config::kVanHeight));
    PAW_EXPECT_TRUE(rescueGame.mutableWorldForTest().addManualWalkableVehicle(531u, 532u, ObstacleVisualStyle::ParkedVan, 0, -11.0f));
    PAW_EXPECT_TRUE(rescueGame.mutableWorldForTest().addManualBiscuit(World::createCanonicalBiscuit(533u, 0, config::kVanHeight + 0.42f, -13.5f)));

    for (int step = 0; step < 150 && rescueGame.state() == GameState::Playing; ++step) {
        rescueGame.fixedUpdate(config::kFixedTimeStep);
    }
    PAW_EXPECT_EQ(rescueGame.treatsCollectedTotal(), 1);
    PAW_EXPECT_EQ(rescueGame.player().treatInventory(), 1);

    std::remove("build/test_vert_items_hs.dat");
    std::remove("build/test_vert_items_rr.dat");
}

// ============================================================================
// 28.7 — Testes da OwnerAI com verticalidade (Modo Fuga)
// ============================================================================

PAW_TEST(VerticalOwnerAI_ClimbsRampAvoidsWallDescendsAndRespectsHeightCapture) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Cenario A: Jogador elevado no caminhao; OwnerAI enxerga rampa, sobe continuamente e desce apos a borda
    PAW_EXPECT_TRUE(world.addManualRamp(601u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(602u, 603u, ObstacleVisualStyle::ParkedTruck, 0, -12.0f));

    Player dog;
    dog.resetAs(CharacterType::Dog);
    dog.setGroundedSupportForTest(Vec3(0.0f, config::kTruckHeight, -16.0f), 603u, SurfaceType::FlatPlatform);

    OwnerAI owner;
    owner.reset(0.0f);
    owner.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -2.0f), 9.0f);

    bool ownerClimbedRamp = false;
    bool ownerReachedTruckRoof = false;
    bool ownerDescendedToGround = false;
    float maxOwnerStepY = 0.0f;

    for (int step = 0; step < 260; ++step) {
        // Mantem o cachorro a frente no alto para incentivar a tutora a subir a rampa
        dog.setPositionForTest(Vec3(0.0f, config::kTruckHeight, owner.position().z - 7.5f));
        const float prevY = owner.position().y;
        owner.update(config::kFixedTimeStep, dog, world, 9.0f);
        const float dy = std::fabs(owner.position().y - prevY);
        if (dy > maxOwnerStepY) {
            maxOwnerStepY = dy;
        }
        if (owner.isGrounded() && owner.supportSurfaceType() == SurfaceType::Ramp) {
            ownerClimbedRamp = true;
        }
        if (owner.isGrounded() && owner.supportSurfaceId() == 603u) {
            ownerReachedTruckRoof = true;
            PAW_EXPECT_NEAR(owner.position().y, config::kTruckHeight, 0.02);
        }
        if (ownerReachedTruckRoof && owner.isGrounded() && owner.supportSurfaceType() == SurfaceType::Ground) {
            ownerDescendedToGround = true;
            break;
        }
    }
    PAW_EXPECT_TRUE(ownerClimbedRamp);
    PAW_EXPECT_TRUE(ownerReachedTruckRoof);
    PAW_EXPECT_TRUE(ownerDescendedToGround);
    PAW_EXPECT_TRUE(maxOwnerStepY < 0.22f); // zero teletransporte vertical

    // Cenario B: Caminhao isolado SEM rampa -> OwnerAI desvia lateralmente (rota alternativa terrestre)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(610u, 611u, ObstacleVisualStyle::ParkedTruck, 0, -14.0f));
    owner.reset(0.0f);
    owner.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -4.0f), 9.0f);
    dog.resetAs(CharacterType::Dog);
    dog.setPositionForTest(Vec3(0.0f, 0.0f, -26.0f));

    for (int step = 0; step < 140; ++step) {
        dog.setPositionForTest(Vec3(0.0f, 0.0f, owner.position().z - 10.0f));
        owner.update(config::kFixedTimeStep, dog, world, 9.0f);
    }
    PAW_EXPECT_EQ(owner.collisionCount(), 0);
    PAW_EXPECT_TRUE(owner.laneChangeCount() >= 1);

    // Cenario C: Sem captura quando ha diferenca de altura (cachorro no teto 2.25m, tutora no chao 0m)
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(620u, 621u, ObstacleVisualStyle::ParkedTruck, 0, -10.0f));
    dog.resetAs(CharacterType::Dog);
    dog.setGroundedSupportForTest(Vec3(0.0f, config::kTruckHeight, -14.0f), 621u, SurfaceType::FlatPlatform);
    owner.reset(0.0f);
    owner.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -13.5f), 9.0f);
    PAW_EXPECT_FALSE(owner.isWithinCaptureEnvelope(dog));

    // Cenario D: Sem captura atraves de um caminhao solido entre tutora e cachorro
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(622u, 623u, ObstacleVisualStyle::ParkedTruck, 0, -10.0f));
    CollisionSystem captureLineCheck;
    PAW_EXPECT_TRUE(captureLineCheck.hasSolidObstacleBetween(
        Vec3(0.0f, 0.0f, -9.2f),
        Vec3(0.0f, 0.0f, -19.0f),
        world
    ));
}

// ============================================================================
// 28.8 — Testes da DogAI com verticalidade (Modo Resgate)
// ============================================================================

PAW_TEST(VerticalDogAI_ClimbsRampAvoidsWallPreservesAttractedAndRespectsHeightCapture) {
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Rescue);
    world.clearAllGameplayEntities();

    // Cenario A: DogAI sobe rampa, corre no teto, recebe atracao de petisco no alto sem cair/teleportar, e desce naturalmente
    PAW_EXPECT_TRUE(world.addManualRamp(701u, 0, -18.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(702u, 703u, ObstacleVisualStyle::ParkedTruck, 0, -24.0f));

    Player ownerPlayer;
    ownerPlayer.resetAs(CharacterType::Owner);
    ownerPlayer.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, 0.0f)); // fora da faixa 0 para nao forcar finta lateral

    DogAI dogAI;
    dogAI.reset(0.0f);
    dogAI.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -15.5f), 8.25f);

    bool dogClimbedRamp = false;
    bool dogOnRoof = false;
    bool attractedOnRoof = false;
    float roofSpeedBeforeAttract = 0.0f;
    float roofSpeedDuringAttract = 999.0f;
    bool dogDescendedToGround = false;

    for (int step = 0; step < 260; ++step) {
        ownerPlayer.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, dogAI.position().z + 12.0f));
        dogAI.update(config::kFixedTimeStep, ownerPlayer, world, 0.0f);

        if (dogAI.isGrounded() && dogAI.supportSurfaceType() == SurfaceType::Ramp) {
            dogClimbedRamp = true;
        }
        if (dogAI.isGrounded() && dogAI.supportSurfaceId() == 703u) {
            dogOnRoof = true;
            PAW_EXPECT_NEAR(dogAI.position().y, config::kTruckHeight, 0.02);
            if (!attractedOnRoof && dogAI.position().z <= -25.5f) {
                roofSpeedBeforeAttract = dogAI.longitudinalSpeed();
                PAW_EXPECT_TRUE(dogAI.applyTreatAttraction(config::kRescueTreatAttractDuration));
                attractedOnRoof = true;
            } else if (attractedOnRoof && dogAI.state() == DogState::Attracted) {
                if (dogAI.longitudinalSpeed() < roofSpeedDuringAttract) {
                    roofSpeedDuringAttract = dogAI.longitudinalSpeed();
                }
            }
        }
        if (dogOnRoof && dogAI.isGrounded() && dogAI.supportSurfaceType() == SurfaceType::Ground) {
            dogDescendedToGround = true;
            break;
        }
    }

    PAW_EXPECT_TRUE(dogClimbedRamp);
    PAW_EXPECT_TRUE(dogOnRoof);
    PAW_EXPECT_TRUE(attractedOnRoof);
    PAW_EXPECT_TRUE(roofSpeedDuringAttract < roofSpeedBeforeAttract * 0.78f); // desaceleracao de -35% preservada no teto
    PAW_EXPECT_TRUE(dogDescendedToGround);

    // Cenario B: DogAI evita caminhao isolado sem rampa
    world.clearAllGameplayEntities();
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(710u, 711u, ObstacleVisualStyle::ParkedTruck, 0, -24.0f));
    dogAI.reset(0.0f);
    dogAI.setPositionAndSpeedForTest(Vec3(0.0f, 0.0f, -15.0f), 8.25f);
    for (int step = 0; step < 140; ++step) {
        ownerPlayer.setPositionForTest(Vec3(config::laneToWorldX(-1), 0.0f, dogAI.position().z + 12.0f));
        dogAI.update(config::kFixedTimeStep, ownerPlayer, world, 0.0f);
    }
    PAW_EXPECT_EQ(dogAI.collisionCount(), 0);
    PAW_EXPECT_TRUE(dogAI.laneChangeCount() >= 1);

    // Cenario C: Captura manual [F] no Modo Resgate exige altura compativel e linha livre de obstaculo
    Game rescueGame("build/test_vert_dogai_hs.dat", "build/test_vert_dogai_rr.dat");
    rescueGame.startGameWithSeed(GameMode::Rescue, 20261208u);
    rescueGame.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(rescueGame.mutableWorldForTest().addManualWalkableVehicle(
        720u, 721u, ObstacleVisualStyle::ParkedTruck, 0, -10.0f
    ));

    // Tutora no chao (Y=0) e cachorro no teto (Y=2.25m) a 1.0m longitudinalmente -> NAO captura!
    rescueGame.mutablePlayerForTest().setPositionForTest(Vec3(0.0f, 0.0f, -12.0f));
    rescueGame.mutableDogAIForTest().setPositionAndSpeedForTest(Vec3(0.0f, config::kTruckHeight, -13.0f), 8.0f);
    PAW_EXPECT_FALSE(rescueGame.canCaptureDogNow());
    PAW_EXPECT_FALSE(rescueGame.attemptManualCapture());

    // Ambos sobre o mesmo teto (Y=2.25m), mesma faixa, 1.0m longitudinalmente -> CAPTURA VALIDA!
    rescueGame.mutablePlayerForTest().setGroundedSupportForTest(
        Vec3(0.0f, config::kTruckHeight, -12.0f), 721u, SurfaceType::FlatPlatform
    );
    PAW_EXPECT_TRUE(rescueGame.canCaptureDogNow());
    PAW_EXPECT_TRUE(rescueGame.attemptManualCapture());
    PAW_EXPECT_TRUE(rescueGame.state() == GameState::Victory);

    std::remove("build/test_vert_dogai_hs.dat");
    std::remove("build/test_vert_dogai_rr.dat");
}

// ============================================================================
// 28.9 — Testes de geracao procedural (Padroes A-F), reciclagem segura e F4
// ============================================================================

PAW_TEST(VerticalProcedural_AllSixPatternsGeneratedWithValidSeamsGapsAndSafeRoute) {
    const std::uint32_t seeds[4] = {20261208u, 1337u, 424242u, 998877u};
    std::set<int> observedPatterns;
    int totalRampsChecked = 0;
    int totalPlatformsChecked = 0;

    const float maxGapAtMinSpeed = SurfaceSystem::computeMaxReachableHorizontalGap(
        config::kPlayerInitialSpeed,
        config::kJumpInitialVelocity,
        config::kGravity,
        0.0f,
        config::kPlayerHalfLength
    );

    for (int sIdx = 0; sIdx < 4; ++sIdx) {
        World world;
        world.init(
            config::kSegmentCount,
            config::kSegmentLength,
            config::kInitialRearSegments,
            config::kRecycleBehindMargin,
            config::kMinForwardRunway,
            seeds[sIdx],
            GameMode::Escape
        );

        int prevCheckedSegId = -1;
        int prevRowSafeLane = 0;
        bool hasPrevRow = false;

        for (int iter = 0; iter < 320; ++iter) {
            const float z = -6.0f * static_cast<float>(iter);
            const float diff = clamp(static_cast<float>(iter) / 140.0f, 0.0f, 1.0f);
            world.update(z, z + 6.5f, diff);

            for (int i = 0; i < world.segmentCount(); ++i) {
                const Segment& seg = world.segmentAtOrder(i);
                if (seg.id <= prevCheckedSegId) {
                    continue;
                }
                prevCheckedSegId = seg.id;

                observedPatterns.insert(static_cast<int>(seg.verticalPattern));

                // Verifica conectividade de faixa segura terrestre (|Delta lane| <= 1)
                if (seg.hasGameplayRows) {
                    for (int r = 0; r < config::kObstacleRowsPerSegment; ++r) {
                        const int lane = seg.rowSafeLanes[static_cast<std::size_t>(r)];
                        PAW_EXPECT_TRUE(lane >= config::kMinLaneIndex && lane <= config::kMaxLaneIndex);
                        if (hasPrevRow) {
                            PAW_EXPECT_TRUE(std::abs(lane - prevRowSafeLane) <= 1);
                        }
                        prevRowSafeLane = lane;
                        hasPrevRow = true;
                    }
                }

                // Verifica todas as superficies geradas no segmento
                for (std::size_t k = 0; k < seg.surfaces.size(); ++k) {
                    const WalkableSurface& surf = seg.surfaces[k];
                    PAW_EXPECT_TRUE(surf.active);
                    PAW_EXPECT_TRUE(surf.zFront < surf.zBack);
                    PAW_EXPECT_TRUE(surf.minX < surf.maxX);
                    if (surf.type == SurfaceType::Ramp) {
                        ++totalRampsChecked;
                        const float slopeDeg = surf.slopeAngleRadians * kRadToDeg;
                        PAW_EXPECT_TRUE(slopeDeg > 0.0f && slopeDeg <= 30.0f);
                    } else if (surf.type == SurfaceType::FlatPlatform) {
                        ++totalPlatformsChecked;
                        PAW_EXPECT_TRUE(surf.endHeight > 0.5f && surf.endHeight <= 2.4f);
                    }
                }

                // Se houver 2 plataformas consecutivas na mesma faixa no segmento, o gap deve respeitar a fisica
                for (std::size_t a = 0; a < seg.surfaces.size(); ++a) {
                    const WalkableSurface& sa = seg.surfaces[a];
                    if (sa.type != SurfaceType::FlatPlatform) {
                        continue;
                    }
                    for (std::size_t b = a + 1; b < seg.surfaces.size(); ++b) {
                        const WalkableSurface& sb = seg.surfaces[b];
                        if (sb.type != SurfaceType::FlatPlatform || sb.lane != sa.lane) {
                            continue;
                        }
                        const float gap = (sa.zFront >= sb.zBack) ? (sa.zFront - sb.zBack) : (sb.zFront - sa.zBack);
                        if (gap > 0.0f) {
                            PAW_EXPECT_TRUE(gap <= maxGapAtMinSpeed);
                        }
                    }
                }
            }
        }
    }

    // Todos os 6 padroes verticais (A-F) devem ter sido exercitados pela geracao procedural
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::IsolatedTruck)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::TruckWithRamp)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::ConsecutiveVehicles)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::AdjacentPlatforms)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::MultiHeightProgression)) > 0);
    PAW_EXPECT_TRUE(observedPatterns.count(static_cast<int>(VerticalPatternType::MixedVertical)) > 0);
    PAW_EXPECT_TRUE(totalRampsChecked >= 30);
    PAW_EXPECT_TRUE(totalPlatformsChecked >= 80);
}

PAW_TEST(VerticalProcedural_SurfaceProtectedRecyclingAndDebugVerticalCourseF4) {
    // 1. Reciclagem protegida por surfaceId ocupado + limites estritos de memoria/entidades
    World world;
    world.init(10, 18.0f, 2, 8.0f, 72.0f, 20261208u, GameMode::Escape);
    world.clearAllGameplayEntities();

    // Insere plataforma no segmento mais atrasado (order 0)
    const Segment& rearSeg = world.segmentAtOrder(0);
    const float platformZBack = rearSeg.zBack - 2.0f;
    PAW_EXPECT_TRUE(world.addManualWalkableVehicle(801u, 802u, ObstacleVisualStyle::ParkedTruck, 0, platformZBack));
    PAW_EXPECT_TRUE(SurfaceSystem::findSurfaceById(world, 802u) != nullptr);

    // Mesmo com entidades passando alem do limite do segmento traseiro, enquanto 802u estiver ocupado NAO recicla
    const int recycledWhileOccupied = world.update(rearSeg.zFront - 25.0f, rearSeg.zFront - 18.0f, 0.5f, 802u, 0u);
    PAW_EXPECT_EQ(recycledWhileOccupied, 0);
    PAW_EXPECT_TRUE(SurfaceSystem::findSurfaceById(world, 802u) != nullptr);

    // Ao liberar a superficie (surfaceId = 0), a reciclagem ocorre normalmente
    const int recycledAfterRelease = world.update(rearSeg.zFront - 25.0f, rearSeg.zFront - 18.0f, 0.5f, 0u, 0u);
    PAW_EXPECT_TRUE(recycledAfterRelease >= 1);

    // 2. Percurso deterministico de depuracao vertical (Secao 30 / tecla F4)
    Game game("build/test_vert_f4_hs.dat", "build/test_vert_f4_rr.dat");
    game.startGameWithSeed(GameMode::Escape, 20261208u);
    PAW_EXPECT_FALSE(game.isVerticalDebugCourseEnabled());
    game.toggleVerticalDebugCourse();
    PAW_EXPECT_TRUE(game.isVerticalDebugCourseEnabled());

    // Percorre o percurso inteiro pela faixa terrestre livre (-1) garantindo ausencia de bloqueio no chao
    PAW_EXPECT_TRUE(game.movePlayerLeft());
    int maxPlatformsSeen = 0;
    int maxRampsSeen = 0;
    bool sawDebugPattern = false;
    for (int step = 0; step < 1200 && game.state() == GameState::Playing; ++step) {
        game.fixedUpdate(config::kFixedTimeStep);
        const DebugHudSnapshot snap = game.hudSnapshot();
        if (snap.activePlatforms > maxPlatformsSeen) {
            maxPlatformsSeen = snap.activePlatforms;
        }
        if (snap.activeRamps > maxRampsSeen) {
            maxRampsSeen = snap.activeRamps;
        }
        if (snap.activeVerticalPattern == VerticalPatternType::DebugVerticalCourse) {
            sawDebugPattern = true;
        }
        // Limite rigido de entidades recicladas no pool
        PAW_EXPECT_TRUE(snap.activePlatforms + snap.activeRamps <= config::kSegmentCount * config::kMaxSurfacesPerSegment);
    }
    PAW_EXPECT_TRUE(game.state() == GameState::Playing);
    PAW_EXPECT_TRUE(sawDebugPattern);
    PAW_EXPECT_TRUE(maxPlatformsSeen >= 4);
    PAW_EXPECT_TRUE(maxRampsSeen >= 2);

    // Desativar F4 volta ao modo procedural normal
    game.toggleVerticalDebugCourse();
    PAW_EXPECT_FALSE(game.isVerticalDebugCourseEnabled());

    std::remove("build/test_vert_f4_hs.dat");
    std::remove("build/test_vert_f4_rr.dat");
}

// ============================================================================
// 28.10 — Testes de integracao multimodal, pausa/reset, FPS e camera vertical
// ============================================================================

PAW_TEST(VerticalIntegration_EscapeRescuePauseResetFpsEquivalenceAndCamera) {
    // 1. Modo Fuga: subir rampa real -> Modo Travessura no teto -> pausa sem drift -> reset no meio do salto
    Game escapeGame("build/test_vert_int_hs.dat", "build/test_vert_int_rr.dat");
    escapeGame.startGameWithSeed(GameMode::Escape, 20261208u);
    escapeGame.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualRamp(901u, 0, -6.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualWalkableVehicle(902u, 903u, ObstacleVisualStyle::ParkedTruck, 0, -12.0f));
    escapeGame.mutablePlayerForTest().addEnergy(100.0f);

    bool activatedMischiefOnRoof = false;
    Vec3 camPosGround = escapeGame.camera().position();
    Vec3 camPosRoof = camPosGround;

    for (int step = 0; step < 180 && escapeGame.state() == GameState::Playing; ++step) {
        escapeGame.fixedUpdate(config::kFixedTimeStep);
        if (!activatedMischiefOnRoof && escapeGame.player().isGrounded() &&
            escapeGame.player().supportSurfaceId() == 903u) {
            PAW_EXPECT_TRUE(escapeGame.activateMischiefMode());
            activatedMischiefOnRoof = true;
            camPosRoof = escapeGame.camera().position();

            // Pausa sobre a plataforma: avancar frames nao deve alterar posicao nem estado vertical
            escapeGame.togglePause();
            PAW_EXPECT_TRUE(escapeGame.state() == GameState::Paused);
            const Vec3 pausedPos = escapeGame.player().position();
            escapeGame.advanceFrame(0.05f);
            escapeGame.advanceFrame(0.05f);
            PAW_EXPECT_NEAR(escapeGame.player().position().y, pausedPos.y, 1e-4);
            PAW_EXPECT_NEAR(escapeGame.player().position().z, pausedPos.z, 1e-4);
            escapeGame.togglePause();
            PAW_EXPECT_TRUE(escapeGame.state() == GameState::Playing);
        }
    }
    PAW_EXPECT_TRUE(activatedMischiefOnRoof);
    // Camera deve acompanhar suavemente a elevacao no caminhao (sem ficar presa no chao)
    PAW_EXPECT_TRUE(camPosRoof.y > camPosGround.y + 0.60f);

    // Testa todos os 3 modos de camera sobre o teto
    for (int m = 0; m < 3; ++m) {
        escapeGame.cycleCameraMode();
        escapeGame.fixedUpdate(config::kFixedTimeStep);
        PAW_EXPECT_TRUE(escapeGame.camera().position().y > 2.2f);
    }

    // Reset no meio do salto deve restaurar Y = 0 e SurfaceType::Ground
    PAW_EXPECT_TRUE(escapeGame.jumpPlayer());
    escapeGame.fixedUpdate(config::kFixedTimeStep);
    escapeGame.fixedUpdate(config::kFixedTimeStep);
    escapeGame.reset();
    PAW_EXPECT_TRUE(escapeGame.state() == GameState::Playing);
    PAW_EXPECT_TRUE(escapeGame.player().isGrounded());
    PAW_EXPECT_NEAR(escapeGame.player().position().y, 0.0f, 1e-4);
    PAW_EXPECT_EQ(escapeGame.player().supportSurfaceId(), static_cast<std::uint64_t>(0u));
    PAW_EXPECT_TRUE(escapeGame.player().supportSurfaceType() == SurfaceType::Ground);

    // 2. Equivalencia 30 / 60 / 120 FPS subindo a mesma rampa para o teto do caminhao
    const float frameDeltas[3] = {1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 120.0f};
    const int frameCounts[3] = {45, 90, 180}; // exatamente 1.50s em cada taxa
    float finalY[3] = {0.0f, 0.0f, 0.0f};
    float finalZ[3] = {0.0f, 0.0f, 0.0f};

    for (int idx = 0; idx < 3; ++idx) {
        Game g("build/test_vert_fps_hs.dat", "build/test_vert_fps_rr.dat");
        g.startGameWithSeed(GameMode::Escape, 20261208u);
        g.mutableWorldForTest().clearAllGameplayEntities();
        PAW_EXPECT_TRUE(g.mutableWorldForTest().addManualRamp(910u, 0, -5.0f, config::kRampTruckLength, 0.0f, config::kTruckHeight));
        PAW_EXPECT_TRUE(g.mutableWorldForTest().addManualWalkableVehicle(911u, 912u, ObstacleVisualStyle::ParkedTruck, 0, -11.0f));
        for (int f = 0; f < frameCounts[idx]; ++f) {
            g.advanceFrame(frameDeltas[idx]);
        }
        finalY[idx] = g.player().position().y;
        finalZ[idx] = g.player().position().z;
    }
    PAW_EXPECT_NEAR(finalY[0], finalY[1], 0.03);
    PAW_EXPECT_NEAR(finalY[1], finalY[2], 0.03);
    PAW_EXPECT_NEAR(finalZ[0], finalZ[1], 0.05);
    PAW_EXPECT_NEAR(finalZ[1], finalZ[2], 0.05);
    PAW_EXPECT_NEAR(finalY[1], config::kTruckHeight, 0.03);

    // 3. Troca limpa de modo (Escape -> Rescue) e oferta de petisco + vitoria sobre plataforma elevada
    escapeGame.startGameWithSeed(GameMode::Rescue, 20261208u);
    PAW_EXPECT_TRUE(escapeGame.gameMode() == GameMode::Rescue);
    PAW_EXPECT_NEAR(escapeGame.player().position().y, 0.0f, 1e-4);

    escapeGame.mutableWorldForTest().clearAllGameplayEntities();
    PAW_EXPECT_TRUE(escapeGame.mutableWorldForTest().addManualWalkableVehicle(
        920u, 921u, ObstacleVisualStyle::ParkedTruck, 0, -10.0f
    ));
    escapeGame.mutablePlayerForTest().addTreat();
    escapeGame.mutablePlayerForTest().setGroundedSupportForTest(
        Vec3(0.0f, config::kTruckHeight, -12.0f), 921u, SurfaceType::FlatPlatform
    );
    escapeGame.mutableDogAIForTest().setPositionAndSpeedForTest(
        Vec3(0.0f, config::kTruckHeight, -16.0f), 8.25f
    );
    PAW_EXPECT_TRUE(escapeGame.offerTreat());
    PAW_EXPECT_TRUE(escapeGame.dogAI().isAttracted());

    // Avanca 6 passos reais sobre o caminhao (matchElapsedTime = 0.10s > 0.05s) e conclui captura manual -> Victory
    for (int step = 0; step < 6; ++step) {
        escapeGame.fixedUpdate(config::kFixedTimeStep);
    }
    escapeGame.mutableDogAIForTest().setPositionAndSpeedForTest(
        Vec3(0.0f, config::kTruckHeight, escapeGame.player().position().z - 1.1f), 6.0f
    );
    PAW_EXPECT_TRUE(escapeGame.attemptManualCapture());
    PAW_EXPECT_TRUE(escapeGame.state() == GameState::Victory);
    PAW_EXPECT_TRUE(escapeGame.hasRescueRecord());

    std::remove("build/test_vert_int_hs.dat");
    std::remove("build/test_vert_int_rr.dat");
    std::remove("build/test_vert_fps_hs.dat");
    std::remove("build/test_vert_fps_rr.dat");
}
