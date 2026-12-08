#include "core/Game.h"

#include <cmath>
#include <cstdio>

namespace paw {

namespace {

std::string resolveRescueRecordPath(
    const std::string& highScorePath,
    const std::string& rescueRecordPath
) {
    if (!rescueRecordPath.empty()) {
        return rescueRecordPath;
    }
    // Se testes passarem highScorePath vazio (""), mantem sem I/O em disco tambem no Modo Resgate
    if (highScorePath.empty()) {
        return "";
    }
    return config::kRescueRecordFilePath;
}

float smoothstepCutscene(float t) {
    const float u = clamp(t, 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

// Calcula os tempos da coreografia de 3 etapas da tutora pegando o cachorro no Game Over:
// [0..tRun] corrida ate o cachorro -> [tRun..tScoop] abaixa e envolve -> [tScoop..tLift] ergue no colo -> balanco carinhoso
void computePickupTimings(float startDistZ, float& outRunEnd, float& outScoopEnd, float& outLiftEnd) {
    outRunEnd = (startDistZ <= 1.25f) ? 0.35f : 0.65f;
    outScoopEnd = outRunEnd + 0.48f;
    outLiftEnd = outScoopEnd + 0.62f;
}

// Aplica a coreografia visual da tutora pegando o cachorro no colo ao DogRenderState
// (usada tanto no Game Over do Modo Fuga quanto na Vitoria do Modo Resgate, sem alterar posicoes logicas).
void applyPickupCutsceneToDog(
    const Vec3& dogPos,
    float baseY,
    float baseTailPhase,
    const Vec3& ownerPos,
    float animTime,
    bool collisionImpact,
    DogRenderState& st
) {
    const float recoilOffsetZ = collisionImpact ? 0.30f : 0.0f;
    const float settledDogZ = dogPos.z + recoilOffsetZ;
    const float startOwnerZ = clamp(ownerPos.z, settledDogZ + 0.78f, settledDogZ + 3.40f);
    const float stopOwnerZ = settledDogZ + 0.56f;
    float tRun = 0.65f;
    float tScoop = 1.13f;
    float tLift = 1.75f;
    computePickupTimings(startOwnerZ - stopOwnerZ, tRun, tScoop, tLift);

    st.ducking = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.vulnerable = false;
    st.mischiefActive = false;
    st.attracted = false;
    st.escaping = false;
    st.leanDegrees = 0.0f;
    st.slopeDegrees = 0.0f;
    st.supportShadowY = baseY;
    st.dizzyActive = false;
    st.dizzyPhase = 0.0f;
    st.stunnedRollDegrees = 0.0f;

    const float settleU = smoothstepCutscene(animTime / 0.32f);
    const float groundY = lerp(dogPos.y, baseY, settleU);

    if (animTime < tScoop) {
        const float bumpHopY = collisionImpact ? (0.16f * std::sin(settleU * kPi)) : 0.0f;
        const float curZ = lerp(dogPos.z, settledDogZ, settleU);
        st.position = Vec3(dogPos.x, groundY + bumpHopY, curZ);
        st.grounded = (animTime >= 0.30f);
        st.caught = !collisionImpact;
        st.heldByOwner = false;
        st.animPhase = 0.0f;
        st.tailPhase = baseTailPhase + animTime * (collisionImpact ? 5.0f : 14.0f);
        if (collisionImpact) {
            const float wobbleFade = 1.0f - smoothstepCutscene((animTime - tRun) / 0.42f);
            st.dizzyActive = (animTime >= 0.14f);
            st.dizzyPhase = animTime * 5.2f;
            st.stunnedRollDegrees = 10.0f * std::sin(animTime * 16.0f) * wobbleFade;
        }
    } else {
        const float liftU = smoothstepCutscene((animTime - tScoop) / (tLift - tScoop));
        const float holdTime = (animTime > tLift) ? (animTime - tLift) : 0.0f;
        const float swayX = 0.035f * std::sin(holdTime * 3.0f) * liftU;
        const float bobHoldY = 0.025f * std::sin(holdTime * 6.0f) * liftU;
        const float heldY = baseY + 0.88f + bobHoldY;
        const float heldZ = stopOwnerZ - 0.36f;

        st.position = Vec3(
            dogPos.x + swayX,
            lerp(baseY, heldY, liftU),
            lerp(settledDogZ, heldZ, liftU)
        );
        st.grounded = false;
        st.caught = true;
        st.heldByOwner = true;
        st.heldYawDegrees = 82.0f * liftU;
        st.heldRollDegrees = 6.0f * std::sin(holdTime * 3.0f) * liftU;
        st.animPhase = animTime * 11.0f;
        st.tailPhase = baseTailPhase + animTime * 20.0f;
    }
}

void applyPickupCutsceneToOwner(
    const Vec3& dogPos,
    float baseY,
    const Vec3& ownerPos,
    float baseOwnerAnimPhase,
    float animTime,
    bool collisionImpact,
    OwnerRenderState& st
) {
    const float recoilOffsetZ = collisionImpact ? 0.30f : 0.0f;
    const float settledDogZ = dogPos.z + recoilOffsetZ;
    const float startOwnerZ = clamp(ownerPos.z, settledDogZ + 0.78f, settledDogZ + 3.40f);
    const float startOwnerX = ownerPos.x;
    const float stopOwnerZ = settledDogZ + 0.56f;
    float tRun = 0.65f;
    float tScoop = 1.13f;
    float tLift = 1.75f;
    computePickupTimings(startOwnerZ - stopOwnerZ, tRun, tScoop, tLift);

    st.grounded = true;
    st.sliding = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.vulnerable = false;
    st.celebrating = false;
    st.defeatAnimActive = false;
    st.dizzyActive = false;
    st.slopeDegrees = 0.0f;
    st.supportShadowY = baseY;
    st.pickupAnimActive = true;

    if (animTime < tRun) {
        const float runU = smoothstepCutscene(animTime / tRun);
        st.position = Vec3(
            lerp(startOwnerX, dogPos.x, runU),
            baseY,
            lerp(startOwnerZ, stopOwnerZ, runU)
        );
        st.animPhase = baseOwnerAnimPhase + animTime * 12.5f;
        st.approaching = true;
        st.capturing = false;
        st.pickupCrouchY = 0.0f;
        st.pickupBendDegrees = lerp(-14.0f, -22.0f, runU);
        st.pickupArmPitch = lerp(18.0f, 32.0f, runU);
        st.pickupArmHug = 0.0f;
        st.pickupSwayDegrees = 0.0f;
    } else if (animTime < tScoop) {
        const float scoopU = smoothstepCutscene((animTime - tRun) / (tScoop - tRun));
        st.position = Vec3(dogPos.x, baseY, stopOwnerZ);
        st.animPhase = 0.0f;
        st.approaching = false;
        st.capturing = true;
        st.pickupCrouchY = lerp(0.0f, 0.22f, scoopU);
        st.pickupBendDegrees = lerp(-22.0f, -48.0f, scoopU);
        st.pickupArmPitch = lerp(32.0f, 38.0f, scoopU);
        st.pickupArmHug = lerp(0.0f, 12.0f, scoopU);
        st.pickupSwayDegrees = 0.0f;
    } else if (animTime < tLift) {
        const float liftU = smoothstepCutscene((animTime - tScoop) / (tLift - tScoop));
        st.position = Vec3(dogPos.x, baseY, stopOwnerZ);
        st.animPhase = 0.0f;
        st.approaching = false;
        st.capturing = true;
        st.pickupCrouchY = lerp(0.22f, 0.0f, liftU);
        st.pickupBendDegrees = lerp(-48.0f, -6.0f, liftU);
        st.pickupArmPitch = lerp(38.0f, 84.0f, liftU);
        st.pickupArmHug = lerp(12.0f, 16.0f, liftU);
        st.pickupSwayDegrees = 0.0f;
    } else {
        const float holdTime = animTime - tLift;
        st.position = Vec3(dogPos.x, baseY, stopOwnerZ);
        st.animPhase = 0.0f;
        st.approaching = false;
        st.capturing = true;
        st.pickupCrouchY = 0.0f;
        st.pickupBendDegrees = -6.0f + 2.5f * std::sin(holdTime * 3.0f);
        st.pickupArmPitch = 84.0f + 3.0f * std::sin(holdTime * 6.0f);
        st.pickupArmHug = 16.0f;
        st.pickupSwayDegrees = 4.5f * std::sin(holdTime * 3.0f);
    }
}

// Coreografia de Game Over no Modo Resgate para a Tutora (colisao -> tombo sentado tonto com estrelas;
// DogEscaped -> frenagem ofegante, gesto frustrado e desanimo olhando o cachorro fugir).
void applyRescueDefeatCutsceneToOwner(
    const Vec3& ownerPos,
    float baseY,
    GameOverReason reason,
    float animTime,
    OwnerRenderState& st
) {
    st.grounded = true;
    st.sliding = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.vulnerable = false;
    st.approaching = false;
    st.capturing = false;
    st.celebrating = false;
    st.pickupAnimActive = false;
    st.slopeDegrees = 0.0f;
    st.supportShadowY = baseY;
    st.animPhase = 0.0f;
    st.leanDegrees = 0.0f;
    st.defeatAnimActive = true;

    if (reason == GameOverReason::DogEscaped) {
        st.defeatSeated = false;
        st.defeatSitBlend = 0.0f;
        st.dizzyActive = false;
        st.dizzyPhase = 0.0f;

        const float brakeU = smoothstepCutscene(animTime / 0.45f);
        st.position = Vec3(ownerPos.x, lerp(ownerPos.y, baseY, brakeU), ownerPos.z - 0.35f * brakeU);

        if (animTime < 0.45f) {
            st.pickupCrouchY = 0.12f * brakeU;
            st.defeatBendDegrees = lerp(-10.0f, -34.0f, brakeU);
            st.defeatArmPitch = lerp(18.0f, 34.0f, brakeU);
            st.defeatArmSpread = lerp(0.0f, 10.0f, brakeU);
            st.defeatElbowFlex = lerp(12.0f, 20.0f, brakeU);
            st.defeatHeadYaw = 0.0f;
            st.defeatHeadPitch = lerp(0.0f, 12.0f, brakeU);
        } else if (animTime < 1.05f) {
            // Ergue os bracos em frustracao comica ("ah nao, escapou!")
            const float u = smoothstepCutscene((animTime - 0.45f) / 0.60f);
            st.pickupCrouchY = lerp(0.12f, 0.0f, u);
            st.defeatBendDegrees = lerp(-34.0f, -6.0f, u);
            st.defeatArmPitch = lerp(34.0f, 134.0f, u);
            st.defeatArmSpread = lerp(10.0f, -26.0f, u);
            st.defeatElbowFlex = lerp(20.0f, 16.0f, u);
            st.defeatHeadYaw = 10.0f * std::sin(u * kPi * 2.0f);
            st.defeatHeadPitch = lerp(12.0f, -4.0f, u);
        } else {
            // Abaixa os ombros ofegante balancando a cabeca
            const float u = smoothstepCutscene((animTime - 1.05f) / 0.45f);
            const float hold = animTime - 1.05f;
            st.pickupCrouchY = lerp(0.0f, 0.08f, u);
            st.defeatBendDegrees = lerp(-6.0f, -24.0f, u) + 3.2f * std::sin(hold * 4.4f);
            st.defeatArmPitch = lerp(134.0f, 20.0f, u) + 2.5f * std::sin(hold * 4.4f);
            st.defeatArmSpread = lerp(-26.0f, 12.0f, u);
            st.defeatElbowFlex = lerp(16.0f, 24.0f, u);
            st.defeatHeadYaw = 14.0f * std::sin(hold * 2.6f);
            st.defeatHeadPitch = lerp(-4.0f, 10.0f, u);
        }
        return;
    }

    // Colisao grave ou 2o tropeco leve: impacto com recuo seguro (+Z) -> tombo sentado -> tontura com estrelas
    st.defeatSeated = true;
    st.pickupCrouchY = 0.0f;

    if (animTime < 0.36f) {
        const float u = smoothstepCutscene(animTime / 0.36f);
        const float hopY = 0.22f * std::sin(u * kPi);
        st.position = Vec3(ownerPos.x, lerp(ownerPos.y, baseY, u) + hopY, ownerPos.z + 0.58f * u);
        st.grounded = (animTime >= 0.32f);
        st.defeatSitBlend = 0.45f * u;
        st.defeatBendDegrees = lerp(-12.0f, 34.0f, u);
        st.defeatArmPitch = lerp(20.0f, 118.0f, u);
        st.defeatArmSpread = lerp(8.0f, -26.0f, u);
        st.defeatElbowFlex = lerp(12.0f, 34.0f, u);
        st.defeatHeadYaw = 0.0f;
        st.defeatHeadPitch = lerp(0.0f, 14.0f, u);
        st.dizzyActive = (animTime >= 0.24f);
        st.dizzyPhase = animTime * 4.6f;
    } else if (animTime < 0.72f) {
        const float u = smoothstepCutscene((animTime - 0.36f) / 0.36f);
        const float plopBounceY = 0.045f * std::sin(u * kPi);
        st.position = Vec3(ownerPos.x, baseY + plopBounceY, ownerPos.z + 0.58f + 0.16f * u);
        st.defeatSitBlend = lerp(0.45f, 1.0f, u);
        st.defeatBendDegrees = lerp(34.0f, -10.0f, u);
        st.defeatArmPitch = lerp(118.0f, 126.0f, u);
        st.defeatArmSpread = lerp(-26.0f, 18.0f, u);
        st.defeatElbowFlex = lerp(34.0f, 80.0f, u);
        st.defeatHeadYaw = 0.0f;
        st.defeatHeadPitch = lerp(14.0f, -14.0f, u);
        st.dizzyActive = true;
        st.dizzyPhase = animTime * 4.6f;
    } else {
        const float hold = animTime - 0.72f;
        st.position = Vec3(ownerPos.x, baseY, ownerPos.z + 0.74f);
        st.defeatSitBlend = 1.0f;
        st.defeatBendDegrees = -10.0f + 3.8f * std::sin(hold * 2.8f);
        st.defeatArmPitch = 126.0f + 3.5f * std::sin(hold * 2.8f);
        st.defeatArmSpread = 18.0f;
        st.defeatElbowFlex = 80.0f;
        st.defeatHeadYaw = 18.0f * std::sin(hold * 3.4f);
        st.defeatHeadPitch = -14.0f + 4.0f * std::cos(hold * 2.8f);
        st.dizzyActive = true;
        st.dizzyPhase = animTime * 4.6f;
    }
}

// Durante o Game Over do Modo Resgate, o Poodle segue saltitando feliz fugindo pela rua (-Z)
void applyRescueDefeatEscapeToDog(
    const Vec3& dogPos,
    float baseY,
    float baseAnimPhase,
    float baseTailPhase,
    float animTime,
    DogRenderState& st
) {
    const float runTime = clamp(animTime, 0.0f, 4.5f);
    const float hop = 0.22f * std::fabs(std::sin(animTime * 7.2f));
    st.position = Vec3(dogPos.x, baseY + hop, dogPos.z - 4.6f * runTime);
    st.supportShadowY = baseY;
    st.grounded = (hop < 0.04f);
    st.verticalVelocity = 1.5f * std::cos(animTime * 7.2f);
    st.ducking = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.attracted = false;
    st.escaping = true;
    st.caught = false;
    st.heldByOwner = false;
    st.dizzyActive = false;
    st.animPhase = baseAnimPhase + animTime * 14.0f;
    st.tailPhase = baseTailPhase + animTime * 24.0f;
}

Vec3 rotateVecXDeg(const Vec3& v, float degrees) {
    const float rad = degrees * (kPi / 180.0f);
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    return Vec3(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
}

Vec3 rotateVecZDeg(const Vec3& v, float degrees) {
    const float rad = degrees * (kPi / 180.0f);
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    return Vec3(v.x * c - v.y * s, v.x * s + v.y * c, v.z);
}

Vec3 computeOwnerRightHandWorld(const OwnerRenderState& st) {
    // Espelha exatamente a hierarquia de glTranslatef/glRotatef em Renderer::drawOwnerProxy (side = +1)
    Vec3 p(0.0f, -0.26f, 0.0f);
    p = rotateVecXDeg(p, st.introRightElbowFlex);
    p.y -= 0.24f;
    p = rotateVecXDeg(p, st.introRightArmPitch);
    p = rotateVecZDeg(p, st.introRightArmSpread);
    p = p + Vec3(0.31f, 1.32f - 0.78f, 0.0f);
    p = rotateVecXDeg(p, st.introBendDegrees);
    const float bobY = 0.05f * std::fabs(std::sin(st.animPhase));
    p.y += 0.78f + bobY;
    return st.position + p;
}

void applyIntroCutsceneToDog(
    GameMode mode,
    const Vec3& targetDogPos,
    float animTime,
    DogRenderState& st
) {
    const float introOriginZ = (mode == GameMode::Escape) ? 6.0f : 0.0f;
    const float t = clamp(animTime, 0.0f, config::kIntroCutsceneDuration);
    const float t1 = config::kIntroPhase1WalkEnd;
    const float t2a = 1.42f;
    const float t2b = config::kIntroPhase2BreakEnd;
    const float t3 = config::kIntroCutsceneDuration;
    const float endZ2b = (mode == GameMode::Escape) ? (introOriginZ - 1.60f) : (introOriginZ - 3.50f);

    st.supportShadowY = 0.0f;
    st.slopeDegrees = 0.0f;
    st.verticalVelocity = 0.0f;
    st.leanDegrees = 0.0f;
    st.ducking = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.penaltyTimer = 0.0f;
    st.vulnerable = false;
    st.vulnerabilityTimer = 0.0f;
    st.recoveryFeedbackTimer = 0.0f;
    st.mischiefActive = false;
    st.attracted = false;
    st.attractedTimer = 0.0f;
    st.escaping = false;
    st.caught = false;
    st.heldByOwner = false;
    st.heldYawDegrees = 0.0f;
    st.heldRollDegrees = 0.0f;
    st.dizzyActive = false;
    st.dizzyPhase = 0.0f;
    st.stunnedRollDegrees = 0.0f;
    st.boostedJump = false;
    st.timeSinceLaunch = 0.0f;
    st.landingImpactTimer = 0.0f;
    st.introPitchDegrees = 0.0f;
    st.leashVisible = false;

    if (t < t1) {
        const float u = clamp(t / t1, 0.0f, 1.0f);
        st.position = Vec3(
            lerp(0.85f, 0.70f, u),
            0.0f,
            lerp(introOriginZ + 3.05f, introOriginZ + 1.65f, u)
        );
        st.grounded = true;
        st.animPhase = t * 8.0f;
        st.tailPhase = t * 10.0f;
        st.leashVisible = true;
    } else if (t < t2a) {
        const float dt = t - t1;
        const float u = smoothstepCutscene(dt / (t2a - t1));
        const float hopY = 0.26f * std::sin(u * kPi);
        st.position = Vec3(
            lerp(0.70f, 0.25f, u),
            hopY,
            lerp(introOriginZ + 1.65f, introOriginZ + 0.35f, u)
        );
        st.grounded = (hopY < 0.03f);
        st.introPitchDegrees = -14.0f * std::sin(u * kPi);
        st.animPhase = 8.0f + dt * 14.0f;
        st.tailPhase = 10.0f + dt * 18.0f;
        st.leashVisible = true;
    } else if (t < t2b) {
        const float dt = t - t2a;
        const float u = smoothstepCutscene(dt / (t2b - t2a));
        const float leapY = 0.42f * std::sin(u * kPi);
        st.position = Vec3(
            lerp(0.25f, 0.05f, u),
            leapY,
            lerp(introOriginZ + 0.35f, endZ2b, u)
        );
        st.grounded = (leapY < 0.03f);
        st.escaping = true;
        st.introPitchDegrees = -10.0f * std::sin(u * kPi);
        st.animPhase = 13.88f + dt * 18.0f;
        st.tailPhase = 17.56f + dt * 24.0f;
        st.leashVisible = false;
    } else {
        const float dt = t - t2b;
        const float u = smoothstepCutscene(dt / (t3 - t2b));
        st.position = lerp(Vec3(0.05f, 0.0f, endZ2b), targetDogPos, u);
        st.grounded = true;
        st.escaping = (mode == GameMode::Rescue);
        st.introPitchDegrees = 0.0f;
        st.animPhase = 22.52f + dt * 18.0f;
        st.tailPhase = 29.08f + dt * 18.0f;
        st.leashVisible = false;
    }

    st.leashCollarWorld = Vec3(
        st.position.x,
        st.position.y + 0.40f * st.modelScale.y,
        st.position.z - 0.34f * st.modelScale.z
    );
}

void applyIntroCutsceneToOwner(
    GameMode mode,
    const Vec3& targetOwnerPos,
    float animTime,
    OwnerRenderState& st
) {
    const float introOriginZ = (mode == GameMode::Escape) ? 6.0f : 0.0f;
    const float t = clamp(animTime, 0.0f, config::kIntroCutsceneDuration);
    const float t1 = config::kIntroPhase1WalkEnd;
    const float t2a = 1.42f;
    const float t2b = config::kIntroPhase2BreakEnd;
    const float t3 = config::kIntroCutsceneDuration;

    st.supportShadowY = 0.0f;
    st.slopeDegrees = 0.0f;
    st.verticalVelocity = 0.0f;
    st.leanDegrees = 0.0f;
    st.grounded = true;
    st.sliding = false;
    st.slideBlend = 0.0f;
    st.slideElapsed = 0.0f;
    st.recovering = false;
    st.recoverTimer = 0.0f;
    st.vulnerable = false;
    st.vulnerabilityTimer = 0.0f;
    st.recoveryFeedbackTimer = 0.0f;
    st.approaching = false;
    st.capturing = false;
    st.celebrating = false;
    st.pickupAnimActive = false;
    st.defeatAnimActive = false;
    st.dizzyActive = false;
    st.boostedJump = false;
    st.timeSinceLaunch = 0.0f;
    st.landingImpactTimer = 0.0f;
    st.introWalkAnimActive = false;
    st.leashVisible = false;

    if (t < t1) {
        const float u = clamp(t / t1, 0.0f, 1.0f);
        st.position = Vec3(
            lerp(0.45f, 0.35f, u),
            0.0f,
            lerp(introOriginZ + 4.20f, introOriginZ + 2.80f, u)
        );
        st.animPhase = t * 5.2f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = -3.0f;
        st.introRightArmPitch = 34.0f + 4.0f * std::sin(t * 5.2f);
        st.introRightArmSpread = 6.0f;
        st.introRightElbowFlex = 24.0f;
        st.introLeftArmPitch = -14.0f * std::sin(t * 5.2f);
        st.introLeftArmSpread = 4.0f;
        st.introLeftElbowFlex = 14.0f;
        st.introHeadYaw = -10.0f;
        st.introHeadPitch = 6.0f;
        st.leashVisible = true;
    } else if (t < t2a) {
        const float dt = t - t1;
        const float u = smoothstepCutscene(dt / (t2a - t1));
        st.position = Vec3(
            lerp(0.35f, 0.28f, u),
            0.0f,
            lerp(introOriginZ + 2.80f, introOriginZ + 2.40f, u)
        );
        st.animPhase = 5.2f + dt * 6.0f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = lerp(-3.0f, 16.0f, u);
        st.introRightArmPitch = lerp(34.0f, 76.0f, u);
        st.introRightArmSpread = lerp(6.0f, -4.0f, u);
        st.introRightElbowFlex = lerp(24.0f, 8.0f, u);
        st.introLeftArmPitch = lerp(0.0f, 48.0f, u);
        st.introLeftArmSpread = lerp(4.0f, -22.0f, u);
        st.introLeftElbowFlex = 20.0f;
        st.introHeadYaw = lerp(-10.0f, 0.0f, u);
        st.introHeadPitch = lerp(6.0f, -4.0f, u);
        st.leashVisible = true;
    } else if (t < t2b) {
        const float dt = t - t2a;
        const float u = smoothstepCutscene(dt / (t2b - t2a));
        st.position = Vec3(
            lerp(0.28f, 0.15f, u),
            0.0f,
            lerp(introOriginZ + 2.40f, introOriginZ + 2.65f, u)
        );
        st.animPhase = 7.72f + dt * 4.0f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = lerp(20.0f, -12.0f, u);
        st.introRightArmPitch = lerp(112.0f, 52.0f, u);
        st.introRightArmSpread = lerp(22.0f, 8.0f, u);
        st.introRightElbowFlex = lerp(16.0f, 22.0f, u);
        st.introLeftArmPitch = lerp(104.0f, 38.0f, u);
        st.introLeftArmSpread = lerp(-24.0f, -8.0f, u);
        st.introLeftElbowFlex = lerp(16.0f, 22.0f, u);
        st.introHeadYaw = 0.0f;
        st.introHeadPitch = lerp(-8.0f, 4.0f, u);
        st.leashVisible = false;
    } else {
        const float dt = t - t2b;
        const float u = smoothstepCutscene(dt / (t3 - t2b));
        st.position = lerp(Vec3(0.15f, 0.0f, introOriginZ + 2.65f), targetOwnerPos, u);
        st.animPhase = 9.64f + dt * 12.5f;
        st.introWalkAnimActive = false;
        st.approaching = (mode == GameMode::Escape);
        st.leashVisible = false;
    }

    st.leashHandWorld = computeOwnerRightHandWorld(st);
}

} // namespace

Game::Game(const std::string& highScorePath, const std::string& rescueRecordPath)
    : gameMode_(GameMode::Escape),
      state_(GameState::Menu),
      gameOverReason_(GameOverReason::None),
      isNewRecord_(false),
      highScoreAtRunStart_(0),
      hadRescueRecordAtRunStart_(false),
      rescueBestTimeAtRunStart_(0.0f),
      menuScreen_(MenuScreen::Main),
      menuSelectedOption_(0),
      lastMainSecondaryOption_(1),
      modeSelectedOption_(0),
      dogCatalog_(DogCatalog::createDefault()),
      selectedDogBreed_(dogCatalog_.defaultBreed()),
      ownerCatalog_(OwnerCatalog::createDefault()),
      selectedOwnerAvatar_(ownerCatalog_.defaultAvatar()),
      characterSelectFocus_(0),
      timestep_(config::kFixedTimeStep, config::kMaxFrameDelta, config::kMaxSubStepsPerFrame),
      player_(),
      owner_(),
      dogAI_(),
      world_(),
      collision_(),
      lastCollisionResult_(),
      camera_(),
      highScore_(highScorePath),
      rescueRecord_(resolveRescueRecordPath(highScorePath, rescueRecordPath)),
      renderOptions_(),
      worldSeed_(config::kDefaultWorldSeed),
      distanceTraveled_(0.0f),
      matchElapsedTime_(0.0f),
      biscuitsCollected_(0),
      treatsCollectedTotal_(0),
      treatsUsedTotal_(0),
      totalCollisions_(0),
      biscuitAnimTime_(0.0f),
      gameOverAnimTime_(0.0f),
      introAnimTime_(0.0f),
      smoothedFps_(60.0f),
      rescueFeedbackTimer_(0.0f),
      rescueFeedbackMessage_() {}

void Game::init(std::uint32_t seed) {
    highScore_.load();
    rescueRecord_.load();
    worldSeed_ = seed;
    gameMode_ = GameMode::Escape;
    menuScreen_ = MenuScreen::Main;
    menuSelectedOption_ = 0;
    lastMainSecondaryOption_ = 1;
    modeSelectedOption_ = 0;
    selectedDogBreed_ = dogCatalog_.defaultBreed();
    selectedOwnerAvatar_ = ownerCatalog_.defaultAvatar();
    characterSelectFocus_ = 0;
    camera_.setMode(CameraMode::ThirdPerson);
    resetMatchEntities(worldSeed_);
    state_ = GameState::Menu;
}

void Game::setGameMode(GameMode mode) {
    gameMode_ = mode;
    modeSelectedOption_ = (mode == GameMode::Rescue) ? 1 : 0;
    resetMatchEntities(worldSeed_);
}

void Game::startGame() {
    startGameWithSeed(gameMode_, worldSeed_);
}

void Game::startGame(GameMode mode) {
    startGameWithSeed(mode, worldSeed_);
}

void Game::startGameWithSeed(std::uint32_t seed) {
    startGameWithSeed(gameMode_, seed);
}

void Game::startGameWithSeed(GameMode mode, std::uint32_t seed) {
    saveDirtyRecords();
    gameMode_ = mode;
    modeSelectedOption_ = (mode == GameMode::Rescue) ? 1 : 0;
    worldSeed_ = seed;
    menuScreen_ = MenuScreen::Main;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    resetMatchEntities(worldSeed_);
    state_ = GameState::Playing;
}

void Game::startGameWithIntro() {
    startGameWithSeedAndIntro(gameMode_, worldSeed_);
}

void Game::startGameWithIntro(GameMode mode) {
    startGameWithSeedAndIntro(mode, worldSeed_);
}

void Game::startGameWithSeedAndIntro(GameMode mode, std::uint32_t seed) {
    saveDirtyRecords();
    gameMode_ = mode;
    modeSelectedOption_ = (mode == GameMode::Rescue) ? 1 : 0;
    worldSeed_ = seed;
    menuScreen_ = MenuScreen::Main;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    resetMatchEntities(worldSeed_);
    introAnimTime_ = 0.0f;
    state_ = GameState::IntroCutscene;
}

void Game::skipIntroCutscene() {
    if (state_ != GameState::IntroCutscene) {
        return;
    }
    introAnimTime_ = config::kIntroCutsceneDuration;
    state_ = GameState::Playing;
    timestep_.resetAccumulator();
}

void Game::reset() {
    resetWithSeed(worldSeed_);
}

void Game::resetWithSeed(std::uint32_t seed) {
    startGameWithSeed(gameMode_, seed);
}

void Game::returnToMenu() {
    saveDirtyRecords();
    menuScreen_ = MenuScreen::Main;
    menuSelectedOption_ = 0;
    lastMainSecondaryOption_ = 1;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    resetMatchEntities(worldSeed_);
    state_ = GameState::Menu;
}

void Game::shutdown() {
    saveDirtyRecords();
}

void Game::menuMoveSelection(int delta) {
    if (state_ != GameState::Menu) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        int next = (menuSelectedOption_ + delta) % 4;
        if (next < 0) {
            next += 4;
        }
        menuSelectedOption_ = next;
    } else if (menuScreen_ == MenuScreen::ModeSelect) {
        int next = (modeSelectedOption_ + delta) % 2;
        if (next < 0) {
            next += 2;
        }
        modeSelectedOption_ = next;
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        cycleSelectedDog(delta);
    }
}

void Game::menuMoveVertical(int delta) {
    if (state_ != GameState::Menu || delta == 0) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        if (delta < 0) {
            if (menuSelectedOption_ >= 1 && menuSelectedOption_ <= 3) {
                lastMainSecondaryOption_ = menuSelectedOption_;
            }
            menuSelectedOption_ = 0;
        } else if (menuSelectedOption_ == 0) {
            menuSelectedOption_ = clamp(lastMainSecondaryOption_, 1, 3);
        }
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        characterSelectFocus_ = (characterSelectFocus_ == 0) ? 1 : 0;
    }
}

void Game::menuMoveHorizontal(int delta) {
    if (state_ != GameState::Menu || delta == 0) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        if (menuSelectedOption_ >= 1 && menuSelectedOption_ <= 3) {
            int idx = (menuSelectedOption_ - 1 + delta) % 3;
            if (idx < 0) {
                idx += 3;
            }
            menuSelectedOption_ = idx + 1;
            lastMainSecondaryOption_ = menuSelectedOption_;
        }
    } else if (menuScreen_ == MenuScreen::ModeSelect) {
        int next = (modeSelectedOption_ + delta) % 2;
        if (next < 0) {
            next += 2;
        }
        modeSelectedOption_ = next;
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        if (characterSelectFocus_ == 1) {
            cycleSelectedOwner(delta);
        } else {
            cycleSelectedDog(delta);
        }
    }
}

bool Game::setMenuSelectedOption(int option) {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::Main) {
        return false;
    }
    if (option < 0 || option >= 4 || menuSelectedOption_ == option) {
        return false;
    }
    menuSelectedOption_ = option;
    if (option >= 1 && option <= 3) {
        lastMainSecondaryOption_ = option;
    }
    return true;
}

bool Game::setModeSelectedOption(int option) {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::ModeSelect) {
        return false;
    }
    if (option < 0 || option >= 2 || modeSelectedOption_ == option) {
        return false;
    }
    modeSelectedOption_ = option;
    return true;
}

void Game::openMenuScreen(MenuScreen screen) {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = screen;
}

void Game::confirmModeSelection() {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::ModeSelect) {
        return;
    }
    const GameMode chosen = (modeSelectedOption_ == 1)
        ? GameMode::Rescue
        : GameMode::Escape;
    setGameMode(chosen);
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    menuScreen_ = MenuScreen::DogSelect;
}

void Game::confirmDogSelection(bool playIntro) {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::DogSelect) {
        return;
    }
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    if (playIntro) {
        startGameWithIntro(gameMode_);
    } else {
        startGame(gameMode_);
    }
}

void Game::menuGoBack() {
    if (state_ != GameState::Menu) {
        return;
    }
    if (menuScreen_ == MenuScreen::DogSelect) {
        menuScreen_ = MenuScreen::ModeSelect;
    } else {
        menuScreen_ = MenuScreen::Main;
    }
}

void Game::toggleMenuInstructions() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = (menuScreen_ == MenuScreen::Instructions)
        ? MenuScreen::Main
        : MenuScreen::Instructions;
}

void Game::closeSubMenu() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = MenuScreen::Main;
}

DogBreed Game::selectedDogBreed() const {
    return selectedDogAppearance().breed;
}

const DogAppearance& Game::selectedDogAppearance() const {
    return dogCatalog_.resolveOrDefault(selectedDogBreed_);
}

bool Game::selectDogBreed(DogBreed breed) {
    if (dogCatalog_.isSelectable(breed)) {
        selectedDogBreed_ = breed;
        return true;
    }
    selectedDogBreed_ = dogCatalog_.defaultBreed();
    return false;
}

DogBreed Game::cycleSelectedDog(int delta) {
    selectedDogBreed_ = dogCatalog_.cycleSelectable(selectedDogBreed_, delta);
    return selectedDogBreed_;
}

OwnerAvatar Game::selectedOwnerAvatar() const {
    return selectedOwnerAppearance().avatar;
}

const OwnerAppearance& Game::selectedOwnerAppearance() const {
    return ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_);
}

bool Game::selectOwnerAvatar(OwnerAvatar avatar) {
    if (ownerCatalog_.isSelectable(avatar)) {
        selectedOwnerAvatar_ = avatar;
        return true;
    }
    selectedOwnerAvatar_ = ownerCatalog_.defaultAvatar();
    return false;
}

OwnerAvatar Game::cycleSelectedOwner(int delta) {
    selectedOwnerAvatar_ = ownerCatalog_.cycleSelectable(selectedOwnerAvatar_, delta);
    return selectedOwnerAvatar_;
}

bool Game::setCharacterSelectFocus(int focus) {
    if (focus != 0 && focus != 1) {
        return false;
    }
    characterSelectFocus_ = focus;
    return true;
}

int Game::advanceFrame(float rawFrameDt) {
    if (isFiniteFloat(rawFrameDt) && rawFrameDt > 1e-4f) {
        const float instantFps = clamp(1.0f / rawFrameDt, 1.0f, 1000.0f);
        smoothedFps_ = lerp(smoothedFps_, instantFps, 0.12f);
    }

    // Em Menu, IntroCutscene, Paused, GameOver e Victory nenhum passo de simulacao de gameplay avanca.
    // Durante a cutscene de abertura (IntroCutscene) ou de fim de partida, avanca apenas o relogio visual.
    if (state_ != GameState::Playing) {
        timestep_.resetAccumulator();
        if (state_ == GameState::IntroCutscene) {
            if (isFiniteFloat(rawFrameDt) && rawFrameDt > 0.0f) {
                const float clampedDt = clamp(rawFrameDt, 0.0f, config::kMaxFrameDelta);
                introAnimTime_ += clampedDt;
                biscuitAnimTime_ += clampedDt;
            }
            if (introAnimTime_ >= config::kIntroCutsceneDuration) {
                introAnimTime_ = config::kIntroCutsceneDuration;
                state_ = GameState::Playing;
                timestep_.resetAccumulator();
            }
        } else if (isEndCutsceneActive() &&
                   isFiniteFloat(rawFrameDt) && rawFrameDt > 0.0f) {
            const float clampedDt = clamp(rawFrameDt, 0.0f, config::kMaxFrameDelta);
            gameOverAnimTime_ += clampedDt;
        }
        return 0;
    }

    const int steps = timestep_.consumeSteps(rawFrameDt);
    for (int i = 0; i < steps; ++i) {
        if (state_ != GameState::Playing) {
            break;
        }
        fixedUpdate(timestep_.fixedDt());
    }
    return steps;
}

void Game::fixedUpdate(float dt) {
    if (state_ != GameState::Playing || !isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    biscuitAnimTime_ += dt;
    matchElapsedTime_ += dt;
    world_.updateTrampolineAnimations(dt);

    if (rescueFeedbackTimer_ > 0.0f) {
        rescueFeedbackTimer_ -= dt;
        if (rescueFeedbackTimer_ <= 0.0f) {
            rescueFeedbackTimer_ = 0.0f;
            rescueFeedbackMessage_.clear();
        }
    }

    if (gameMode_ == GameMode::Rescue) {
        fixedUpdateRescue(dt);
    } else {
        fixedUpdateEscape(dt);
    }
}

void Game::fixedUpdateEscape(float dt) {
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();

    // 1. Guarda AABB anterior e avalia obstrucao de teto antes de atualizar o cachorro
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, sustentacao vertical (rampas/plataformas) e timers do Player
    player_.update(dt, targetBaseSpeed, preCeilingBlocked, world_);

    // 2b. Verifica contato fisico valido com trampolins (ativacao automatica -> salto impulsionado)
    TrampolineLaunchEvent trampEv;
    if (CollisionSystem::evaluateTrampolineContact(
            player_.previousPosition(),
            player_.position(),
            player_.verticalVelocity(),
            player_.profile().halfWidth,
            player_.profile().halfLength,
            player_.currentHeight(),
            TrampolineEntitySlot::Player,
            world_,
            trampEv)) {
        player_.applyTrampolineLaunch(trampEv.trampolineId, trampEv.launchSurfaceY, trampEv.boostVelocity);
    }

    // 3. Acumula distancia efetivamente percorrida
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }

    // 4. Avalia colisoes 3D (swept AABB deduplicadas por ID, distinguindo sustentacao/aterrissagem de paredes)
    collision_.evaluatePlayerStep(
        prevPlayerBounds,
        player_.bounds(),
        player_.standingBounds(),
        world_,
        lastCollisionResult_,
        CharacterType::Dog,
        player_.profile().duckHeight,
        player_.surfaceContact()
    );
    if (lastCollisionResult_.hitUnderside) {
        player_.applyUndersideBump(lastCollisionResult_.undersideCeilingY);
    }
    if (lastCollisionResult_.hitLateralBounce) {
        player_.applyLateralBounce(
            lastCollisionResult_.lateralBounceLane,
            lastCollisionResult_.lateralBounceDirection,
            lastCollisionResult_.lateralBounceWallX
        );
    }

    // 5. Resolucao deterministica de gravidade (Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            const CollisionSeverity sev = lastCollisionResult_.enteredObstacles[i].severity;
            if (sev == CollisionSeverity::Major) {
                ++majorHits;
            } else if (sev == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        totalCollisions_ += static_cast<int>(lastCollisionResult_.enteredObstacles.size());

        if (majorHits > 0) {
            highScore_.updateBestInMemory(score());
            if (score() > highScoreAtRunStart_ && score() > 0) {
                isNewRecord_ = true;
            }
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            const bool alreadyVulnerable = player_.isVulnerable();
            player_.applyMinorCollision();
            if (alreadyVulnerable || minorHits >= 2) {
                highScore_.updateBestInMemory(score());
                if (score() > highScoreAtRunStart_ && score() > 0) {
                    isNewRecord_ = true;
                }
                triggerGameOver(GameOverReason::RepeatedMinorCollision);
                return;
            }
        }
    }

    // 6. Coleta de biscoitos (pontuacao + energia do Modo Travessura)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        biscuitsCollected_ += lastCollisionResult_.biscuitsCollected;
        player_.addEnergy(
            static_cast<float>(lastCollisionResult_.biscuitsCollected) * config::kEnergyPerBiscuit
        );
    }

    const int currentScore = score();
    if (highScore_.updateBestInMemory(currentScore)) {
        if (currentScore > highScoreAtRunStart_ && currentScore > 0) {
            isNewRecord_ = true;
        }
    }

    // 7. Atualiza OwnerAI autonoma (FSM 5 estados)
    const bool captured = owner_.update(dt, player_, world_, targetBaseSpeed);
    if (captured) {
        triggerGameOver(GameOverReason::OwnerCapture);
        return;
    }

    // 8. Recicla segmentos considerando ambas as entidades e suas superficies de apoio
    world_.update(
        player_.position().z,
        owner_.position().z,
        diff,
        player_.supportSurfaceId(),
        owner_.supportSurfaceId()
    );

    // 9. Atualiza camera principal (suavizacao de sustentacao + recuo de enquadramento
    //    para exibir a tutora na tela quando ela se aproxima apos colisao leve)
    const float currentChase = chaseDistance();
    float pursuitTension = 0.0f;
    if (player_.isVulnerable() && !player_.isMischiefActive()) {
        pursuitTension = 1.0f;
    } else if (currentChase < 4.6f) {
        pursuitTension = clamp((4.6f - currentChase) / 1.8f, 0.0f, 1.0f);
    }
    const float speedFovFactor = player_.isMischiefActive() ? 1.0f : 0.0f;
    if (!lastCollisionResult_.enteredObstacles.empty() || lastCollisionResult_.hitLateralBounce) {
        bool isMajorHit = false;
        for (std::size_t ci = 0; ci < lastCollisionResult_.enteredObstacles.size(); ++ci) {
            if (lastCollisionResult_.enteredObstacles[ci].severity == CollisionSeverity::Major) {
                isMajorHit = true;
                break;
            }
        }
        camera_.triggerShake(isMajorHit ? 0.11f : 0.07f, 0.22f);
    }
    camera_.update(dt, player_.position(), player_.supportHeight(), pursuitTension, player_.isBoostedJumping(), speedFovFactor);
}

void Game::fixedUpdateRescue(float dt) {
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();

    // 1. Guarda AABB anterior e avalia obstrucao de teto para altura humana deslizando (0.92m)
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, salto, deslizamento, sustentacao vertical e timers da Tutora
    player_.update(dt, targetBaseSpeed, preCeilingBlocked, world_);

    // 2b. Verifica contato fisico valido da Tutora com trampolins (ativacao automatica)
    TrampolineLaunchEvent trampEv;
    if (CollisionSystem::evaluateTrampolineContact(
            player_.previousPosition(),
            player_.position(),
            player_.verticalVelocity(),
            player_.profile().halfWidth,
            player_.profile().halfLength,
            player_.currentHeight(),
            TrampolineEntitySlot::Player,
            world_,
            trampEv)) {
        player_.applyTrampolineLaunch(trampEv.trampolineId, trampEv.launchSurfaceY, trampEv.boostVelocity);
    }

    // 3. Acumula distancia percorrida pela tutora
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }

    // 4. Avalia colisoes 3D com classificacao especifica da Tutora (NARROW_PASSAGE = Major!)
    collision_.evaluatePlayerStep(
        prevPlayerBounds,
        player_.bounds(),
        player_.standingBounds(),
        world_,
        lastCollisionResult_,
        CharacterType::Owner,
        player_.profile().duckHeight,
        player_.surfaceContact()
    );
    if (lastCollisionResult_.hitUnderside) {
        player_.applyUndersideBump(lastCollisionResult_.undersideCeilingY);
    }
    if (lastCollisionResult_.hitLateralBounce) {
        player_.applyLateralBounce(
            lastCollisionResult_.lateralBounceLane,
            lastCollisionResult_.lateralBounceDirection,
            lastCollisionResult_.lateralBounceWallX
        );
    }

    // 5. Resolucao deterministica de gravidade (Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            const CollisionSeverity sev = lastCollisionResult_.enteredObstacles[i].severity;
            if (sev == CollisionSeverity::Major) {
                ++majorHits;
            } else if (sev == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        totalCollisions_ += static_cast<int>(lastCollisionResult_.enteredObstacles.size());

        if (majorHits > 0) {
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            const bool alreadyVulnerable = player_.isVulnerable();
            player_.applyMinorCollision();
            if (alreadyVulnerable || minorHits >= 2) {
                triggerGameOver(GameOverReason::RepeatedMinorCollision);
                return;
            }
        }
    }

    // 6. Coleta de petiscos armazenaveis (inventario ate kRescueMaxTreats = 5;
    //    quando cheio, o item ainda e recolhido e contabilizado em treatsCollectedTotal_
    //    sem ultrapassar o limite do inventario)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        biscuitsCollected_ += lastCollisionResult_.biscuitsCollected;
        treatsCollectedTotal_ += lastCollisionResult_.biscuitsCollected;
        bool addedAny = false;
        for (int i = 0; i < lastCollisionResult_.biscuitsCollected; ++i) {
            if (player_.addTreat()) {
                addedAny = true;
            }
        }
        char msg[96];
        if (addedAny) {
            std::snprintf(
                msg, sizeof(msg),
                "Petisco coletado! (%d/%d)",
                player_.treatInventory(),
                config::kRescueMaxTreats
            );
        } else {
            std::snprintf(
                msg, sizeof(msg),
                "Inventario de petiscos cheio (%d/%d)!",
                player_.treatInventory(),
                config::kRescueMaxTreats
            );
        }
        setRescueFeedback(msg);
    }

    // 7. Atualiza DogAI autonoma (FSM 5 estados: RUNNING, AVOIDING, ESCAPING, ATTRACTED, CAUGHT)
    dogAI_.update(dt, player_, world_, diff);

    // 8. Verifica derrota por fuga excessiva do cachorro (> 40m)
    const float currentGap = chaseDistance();
    if (currentGap > config::kRescueMaxEscapeDistance) {
        triggerGameOver(GameOverReason::DogEscaped);
        return;
    }

    // 9. Recicla segmentos considerando ambas as entidades e suas superficies de apoio
    world_.update(
        player_.position().z,
        dogAI_.position().z,
        diff,
        player_.supportSurfaceId(),
        dogAI_.supportSurfaceId()
    );

    // 10. Atualiza camera vinculada a tutora (suavizacao de altura de sustentacao + saltos impulsionados)
    const float rescueFovFactor = 0.0f;
    if (!lastCollisionResult_.enteredObstacles.empty() || lastCollisionResult_.hitLateralBounce) {
        bool isMajorHit = false;
        for (std::size_t ci = 0; ci < lastCollisionResult_.enteredObstacles.size(); ++ci) {
            if (lastCollisionResult_.enteredObstacles[ci].severity == CollisionSeverity::Major) {
                isMajorHit = true;
                break;
            }
        }
        camera_.triggerShake(isMajorHit ? 0.11f : 0.07f, 0.22f);
    }
    camera_.update(dt, player_.position(), player_.supportHeight(), 0.0f, player_.isBoostedJumping(), rescueFovFactor);
}

bool Game::movePlayerLeft() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.moveLeft();
}

bool Game::movePlayerRight() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.moveRight();
}

bool Game::jumpPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    return player_.jump();
}

bool Game::duckOrFastFallPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    if (player_.isGrounded()) {
        return player_.startDuck();
    }
    return player_.triggerFastFall();
}

bool Game::activateMischiefMode() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Escape) {
        return false;
    }
    return player_.activateMischiefMode();
}

bool Game::offerTreat() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    if (player_.treatInventory() <= 0) {
        setRescueFeedback("Sem petiscos! Colete ossinhos na pista.");
        return false;
    }

    if (player_.treatCooldownRemaining() > 0.0f) {
        char msg[96];
        std::snprintf(
            msg, sizeof(msg),
            "Petiscos em recarga (%.1fs)!",
            static_cast<double>(player_.treatCooldownRemaining())
        );
        setRescueFeedback(msg);
        return false;
    }

    if (dogAI_.isAttracted()) {
        setRescueFeedback("O cachorro ja esta atraido por um petisco!");
        return false;
    }

    if (!isDogWithinTreatRange()) {
        setRescueFeedback("Cachorro fora do alcance (max 20m)! Petisco mantido.");
        return false;
    }

    // Consome o petisco somente quando todos os requisitos sao validos
    if (!player_.consumeTreat()) {
        return false;
    }

    if (!dogAI_.applyTreatAttraction(config::kRescueTreatAttractDuration)) {
        return false;
    }

    ++treatsUsedTotal_;
    setRescueFeedback("Petisco oferecido! Cachorro atraido (-35% vel por 2s)!");
    return true;
}

bool Game::attemptManualCapture() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    // Estado fisico de tropeco/recuperacao impede acao de captura
    if (player_.isRecovering()) {
        setRescueFeedback("Recuperando do tropeco! Aguarde para capturar.");
        return false;
    }

    player_.triggerCaptureAnim();

    bool blockedByObstacle = false;
    if (canCaptureDogNow(&blockedByObstacle)) {
        dogAI_.markCaught();
        triggerVictory();
        return true;
    }

    if (blockedByObstacle) {
        setRescueFeedback("Obstaculo bloqueando o alcance da captura!");
    } else {
        setRescueFeedback("Aproxime-se na mesma faixa para capturar [F]!");
    }
    return false;
}

void Game::setState(GameState state) {
    if (state_ != state) {
        state_ = state;
        timestep_.resetAccumulator();
    }
}

void Game::togglePause() {
    if (state_ == GameState::Playing) {
        state_ = GameState::Paused;
        timestep_.resetAccumulator();
    } else if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
        timestep_.resetAccumulator();
    }
}

CameraMode Game::cycleCameraMode() {
    const CameraMode next = camera_.cycleMode();
    if (state_ != GameState::Playing) {
        camera_.snapToTarget(player_.position(), player_.supportHeight());
    }
    return next;
}

void Game::setCameraMode(CameraMode mode) {
    camera_.setMode(mode);
    if (state_ != GameState::Playing) {
        camera_.snapToTarget(player_.position(), player_.supportHeight());
    }
}

void Game::toggleLighting() {
    renderOptions_.lightingEnabled = !renderOptions_.lightingEnabled;
}

void Game::toggleShadingMode() {
    renderOptions_.smoothShading = !renderOptions_.smoothShading;
}

void Game::toggleDebugOverlay() {
    renderOptions_.debugOverlay = !renderOptions_.debugOverlay;
}

void Game::toggleVerticalDebugCourse() {
    setVerticalDebugCourseEnabled(!world_.verticalDebugCourseEnabled());
}

void Game::setVerticalDebugCourseEnabled(bool enabled) {
    world_.setVerticalDebugCourseEnabled(enabled);
    if (state_ == GameState::Playing || state_ == GameState::Paused) {
        reset();
    } else {
        resetMatchEntities(worldSeed_);
    }
}

void Game::toggleTrampolineDebugCourse() {
    setTrampolineDebugCourseEnabled(!world_.trampolineDebugCourseEnabled());
}

void Game::setTrampolineDebugCourseEnabled(bool enabled) {
    world_.setTrampolineDebugCourseEnabled(enabled);
    if (state_ == GameState::Playing || state_ == GameState::Paused) {
        reset();
    } else {
        resetMatchEntities(worldSeed_);
    }
}

void Game::onViewportResized(int width, int height) {
    if (width > 0 && height > 0) {
        camera_.setAspect(static_cast<float>(width) / static_cast<float>(height));
    }
}

void Game::onWindowMinimized() {
    timestep_.resetAccumulator();
}

CharacterType Game::controlledCharacter() const {
    return (gameMode_ == GameMode::Rescue)
        ? CharacterType::Owner
        : CharacterType::Dog;
}

ProxyEntityState Game::ownerProxy() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.proxySnapshot();
    }
    return owner_.proxySnapshot();
}

float Game::chaseDistance() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.position().z - dogAI_.position().z;
    }
    return owner_.position().z - player_.position().z;
}

float Game::lateralDistance() const {
    if (gameMode_ == GameMode::Rescue) {
        return std::fabs(player_.position().x - dogAI_.position().x);
    }
    return std::fabs(owner_.position().x - player_.position().x);
}

bool Game::isDogWithinTreatRange() const {
    if (gameMode_ != GameMode::Rescue) {
        return false;
    }
    const float dz = player_.position().z - dogAI_.position().z;
    return dz >= 0.0f && dz <= config::kRescueTreatRange;
}

bool Game::canCaptureDogNow(bool* outBlockedByObstacle) const {
    if (outBlockedByObstacle != nullptr) {
        *outBlockedByObstacle = false;
    }
    if (gameMode_ != GameMode::Rescue || state_ != GameState::Playing) {
        return false;
    }
    if (player_.isRecovering() || dogAI_.state() == DogState::Caught) {
        return false;
    }

    const Vec3& ownerPos = player_.position();
    const Vec3& dogPos = dogAI_.position();

    const float dz = ownerPos.z - dogPos.z;
    if (dz < config::kRescueCaptureRearLimit || dz > config::kRescueCaptureDistance) {
        return false;
    }

    const float dx = std::fabs(ownerPos.x - dogPos.x);
    if (dx > config::kRescueCaptureLateralTolerance) {
        return false;
    }

    const float dy = std::fabs(ownerPos.y - dogPos.y);
    if (dy > config::kRescueCaptureHeightTolerance) {
        return false;
    }

    // Impede captura atraves de obstaculos solidos (incluindo carros, cercas e portoes)
    if (collision_.hasSolidObstacleBetween(ownerPos, dogPos, world_)) {
        if (outBlockedByObstacle != nullptr) {
            *outBlockedByObstacle = true;
        }
        return false;
    }

    return true;
}

int Game::score() const {
    const int distancePts = static_cast<int>(std::floor(distanceTraveled_));
    const int total = distancePts + biscuitsCollected_ * config::kBiscuitScorePoints;
    return (total > 0) ? total : 0;
}

float Game::difficultyFactor() const {
    if (config::kMaxDifficultyDistance <= kEpsilon) {
        return 0.0f;
    }
    return clamp(distanceTraveled_ / config::kMaxDifficultyDistance, 0.0f, 1.0f);
}

float Game::progressiveBaseSpeed() const {
    if (gameMode_ == GameMode::Rescue) {
        return lerp(config::kRescueOwnerInitialSpeed, config::kRescueOwnerMaxBaseSpeed, difficultyFactor());
    }
    return lerp(config::kPlayerInitialSpeed, config::kPlayerMaxBaseSpeed, difficultyFactor());
}

IntroStimulusRenderState Game::introStimulusRenderState() const {
    IntroStimulusRenderState st;
    if (state_ != GameState::IntroCutscene || introAnimTime_ < 0.65f || introAnimTime_ > 2.45f) {
        return st;
    }

    const float introOriginZ = (gameMode_ == GameMode::Escape) ? 6.0f : 0.0f;
    st.visible = true;
    st.wingPhase = introAnimTime_ * 26.0f;

    if (introAnimTime_ < 1.15f) {
        const float segDur = 0.50f;
        const float u = clamp((introAnimTime_ - 0.65f) / segDur, 0.0f, 1.0f);
        st.position = Vec3(
            lerp(-2.20f, 0.40f, u),
            lerp(1.55f, 1.25f, u) + 0.08f * std::sin(u * kPi * 2.0f),
            lerp(introOriginZ + 0.60f, introOriginZ - 0.35f, u)
        );
        const float vx = (0.40f - (-2.20f)) / segDur;
        const float vz = (-0.35f - 0.60f) / segDur;
        st.yawDegrees = std::atan2(-vx, -vz) * (180.0f / kPi);
    } else {
        const float segDur = 1.30f;
        const float u = clamp((introAnimTime_ - 1.15f) / segDur, 0.0f, 1.0f);
        const float zProgress = 0.55f * u + 0.45f * u * u;
        st.position = Vec3(
            lerp(0.40f, -0.45f, u) + 0.45f * std::sin(u * kPi * 2.0f),
            lerp(1.25f, 1.85f, u) + 0.14f * std::sin(u * kPi * 3.0f),
            lerp(introOriginZ - 0.35f, introOriginZ - 14.50f, zProgress)
        );
        const float vx = ((-0.45f - 0.40f) + 0.45f * 2.0f * kPi * std::cos(u * kPi * 2.0f)) / segDur;
        const float vz = ((-14.50f - (-0.35f)) * (0.55f + 0.90f * u)) / segDur;
        st.yawDegrees = std::atan2(-vx, -vz) * (180.0f / kPi);
    }
    return st;
}

DogRenderState Game::dogRenderState() const {
    const DogAppearance& appearance = selectedDogAppearance();
    DogRenderState st;
    st.breed = appearance.breed;
    st.primaryColor = appearance.primaryColor;
    st.secondaryColor = appearance.secondaryColor;
    st.accentColor = appearance.accentColor;
    st.collarColor = appearance.collarColor;
    st.modelScale = appearance.modelScale;
    st.modelRotationDeg = appearance.modelRotationDeg;

    if (gameMode_ == GameMode::Escape) {
        st.position = player_.position();
        st.supportShadowY = player_.supportHeight();
        st.slopeDegrees = player_.isGrounded() ? player_.supportSlopeDegrees() : 0.0f;
        st.verticalVelocity = player_.verticalVelocity();
        st.leanDegrees = player_.leanDegrees();
        st.animPhase = player_.animPhase();
        st.tailPhase = player_.tailPhase();
        st.grounded = player_.isGrounded();
        st.ducking = player_.isDucking();
        st.slideBlend = player_.slideBlend();
        st.slideElapsed = player_.slideElapsed();
        st.recovering = player_.isRecovering();
        st.penaltyTimer = player_.penaltyTimeRemaining();
        st.vulnerable = player_.isVulnerable();
        st.vulnerabilityTimer = player_.vulnerabilityTimeRemaining();
        st.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();
        st.mischiefActive = player_.isMischiefActive();
        st.boostedJump = player_.isBoostedJumping();
        st.timeSinceLaunch = player_.timeSinceLaunch();
        st.landingImpactTimer = player_.landingImpactTimer();

        if (state_ == GameState::IntroCutscene) {
            applyIntroCutsceneToDog(gameMode_, player_.position(), introAnimTime_, st);
        } else if (state_ == GameState::GameOver) {
            const bool collided =
                (gameOverReason_ == GameOverReason::MajorCollision ||
                 gameOverReason_ == GameOverReason::RepeatedMinorCollision);
            applyPickupCutsceneToDog(
                player_.position(),
                player_.supportHeight(),
                player_.tailPhase(),
                owner_.position(),
                gameOverAnimTime_,
                collided,
                st
            );
        }
    } else {
        st.position = dogAI_.position();
        st.supportShadowY = dogAI_.supportHeight();
        st.slopeDegrees = dogAI_.isGrounded() ? dogAI_.supportSlopeDegrees() : 0.0f;
        st.verticalVelocity = dogAI_.verticalVelocity();
        st.leanDegrees = dogAI_.leanDegrees();
        st.animPhase = dogAI_.animPhase();
        st.tailPhase = dogAI_.tailPhase();
        st.grounded = dogAI_.isGrounded();
        st.ducking = false;
        st.recovering = dogAI_.isRecoveringFromCollision();
        st.penaltyTimer = dogAI_.collisionRecoverTimeRemaining();
        st.attracted = dogAI_.isAttracted();
        st.attractedTimer = dogAI_.attractedTimeRemaining();
        st.escaping = (dogAI_.state() == DogState::Escaping);
        st.caught = (dogAI_.state() == DogState::Caught);
        st.boostedJump = dogAI_.isBoostedJumping();

        if (state_ == GameState::IntroCutscene) {
            applyIntroCutsceneToDog(gameMode_, dogAI_.position(), introAnimTime_, st);
        } else if (state_ == GameState::Victory) {
            applyPickupCutsceneToDog(
                dogAI_.position(),
                dogAI_.supportHeight(),
                dogAI_.tailPhase(),
                player_.position(),
                gameOverAnimTime_,
                false,
                st
            );
        } else if (state_ == GameState::GameOver) {
            applyRescueDefeatEscapeToDog(
                dogAI_.position(),
                dogAI_.supportHeight(),
                dogAI_.animPhase(),
                dogAI_.tailPhase(),
                gameOverAnimTime_,
                st
            );
        }
    }
    return st;
}

OwnerRenderState Game::ownerRenderState() const {
    OwnerRenderState st;
    const OwnerAppearance& ownerApp = selectedOwnerAppearance();
    st.avatar = ownerApp.avatar;
    st.hairStyle = ownerApp.hairStyle;
    st.skinColor = ownerApp.skinColor;
    st.hairColor = ownerApp.hairColor;
    st.topColor = ownerApp.topColor;
    st.pantsColor = ownerApp.pantsColor;
    st.shoeColor = ownerApp.shoeColor;

    if (gameMode_ == GameMode::Escape) {
        st.position = owner_.position();
        st.supportShadowY = owner_.supportHeight();
        st.slopeDegrees = owner_.isGrounded() ? owner_.supportSlopeDegrees() : 0.0f;
        st.verticalVelocity = owner_.verticalVelocity();
        st.leanDegrees = owner_.leanDegrees();
        st.animPhase = owner_.animPhase();
        st.grounded = owner_.isGrounded();
        st.sliding = false;
        st.recovering = (owner_.state() == OwnerState::Recover);
        st.recoverTimer = owner_.recoverTimeRemaining();
        st.approaching = (owner_.state() == OwnerState::Approach);
        st.capturing = (owner_.state() == OwnerState::Capture);
        st.boostedJump = owner_.isBoostedJumping();

        if (state_ == GameState::IntroCutscene) {
            applyIntroCutsceneToOwner(gameMode_, owner_.position(), introAnimTime_, st);
        } else if (state_ == GameState::GameOver) {
            const bool collided =
                (gameOverReason_ == GameOverReason::MajorCollision ||
                 gameOverReason_ == GameOverReason::RepeatedMinorCollision);
            applyPickupCutsceneToOwner(
                player_.position(),
                player_.supportHeight(),
                owner_.position(),
                owner_.animPhase(),
                gameOverAnimTime_,
                collided,
                st
            );
        }
    } else {
        st.position = player_.position();
        st.supportShadowY = player_.supportHeight();
        st.slopeDegrees = player_.isGrounded() ? player_.supportSlopeDegrees() : 0.0f;
        st.verticalVelocity = player_.verticalVelocity();
        st.leanDegrees = player_.leanDegrees();
        st.animPhase = player_.animPhase();
        st.grounded = player_.isGrounded();
        st.sliding = player_.isDucking();
        st.slideBlend = player_.slideBlend();
        st.slideElapsed = player_.slideElapsed();
        st.recovering = player_.isRecovering();
        st.recoverTimer = player_.penaltyTimeRemaining();
        st.vulnerable = player_.isVulnerable();
        st.vulnerabilityTimer = player_.vulnerabilityTimeRemaining();
        st.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();
        st.capturing = player_.isCaptureAnimActive() || (state_ == GameState::Victory);
        st.celebrating = (state_ == GameState::Victory);
        st.boostedJump = player_.isBoostedJumping();
        st.timeSinceLaunch = player_.timeSinceLaunch();
        st.landingImpactTimer = player_.landingImpactTimer();

        if (state_ == GameState::IntroCutscene) {
            applyIntroCutsceneToOwner(gameMode_, player_.position(), introAnimTime_, st);
        } else if (state_ == GameState::Victory) {
            applyPickupCutsceneToOwner(
                dogAI_.position(),
                dogAI_.supportHeight(),
                player_.position(),
                player_.animPhase(),
                gameOverAnimTime_,
                false,
                st
            );
        } else if (state_ == GameState::GameOver) {
            applyRescueDefeatCutsceneToOwner(
                player_.position(),
                player_.supportHeight(),
                gameOverReason_,
                gameOverAnimTime_,
                st
            );
        }
    }
    return st;
}

AABB Game::dogBounds() const {
    if (gameMode_ == GameMode::Rescue) {
        return dogAI_.bounds();
    }
    return player_.bounds();
}

AABB Game::ownerBounds() const {
    if (gameMode_ == GameMode::Rescue) {
        return player_.bounds();
    }
    return owner_.bounds();
}

DebugHudSnapshot Game::hudSnapshot() const {
    DebugHudSnapshot snap;
    snap.gameMode = gameMode_;
    snap.controlledCharacter = controlledCharacter();
    snap.gameState = state_;
    snap.gameOverReason = gameOverReason_;
    snap.isNewRecord = isNewRecord_;
    snap.gameOverAnimTime = gameOverAnimTime_;
    snap.gameOverCaptureCutsceneActive = isEndCutsceneActive();
    snap.introAnimTime = introAnimTime_;
    snap.introCutsceneActive = isIntroCutsceneActive();
    snap.menuScreen = menuScreen_;
    snap.showMenuInstructions = (menuScreen_ == MenuScreen::Instructions);
    snap.menuSelectedOption = menuSelectedOption_;
    snap.modeSelectedOption = modeSelectedOption_;

    const DogAppearance& dogApp = selectedDogAppearance();
    snap.selectedDogBreed = dogApp.breed;
    const int selIdx = dogCatalog_.selectableIndexOf(dogApp.breed);
    snap.selectedDogIndex = (selIdx >= 0) ? selIdx : 0;
    const std::size_t selCount = dogCatalog_.selectableCount();
    snap.selectableDogCount = (selCount > 0) ? static_cast<int>(selCount) : 1;
    std::snprintf(snap.selectedDogName, sizeof(snap.selectedDogName), "%s", dogApp.displayName.c_str());
    std::snprintf(snap.selectedDogBreedName, sizeof(snap.selectedDogBreedName), "%s", dogApp.breedName.c_str());
    std::snprintf(snap.selectedDogDescription, sizeof(snap.selectedDogDescription), "%s", dogApp.description.c_str());
    std::snprintf(snap.selectedDogModelPath, sizeof(snap.selectedDogModelPath), "%s", dogApp.modelPath.c_str());

    const OwnerAppearance& ownerApp = selectedOwnerAppearance();
    snap.selectedOwnerAvatar = ownerApp.avatar;
    const int ownerSelIdx = ownerCatalog_.selectableIndexOf(ownerApp.avatar);
    snap.selectedOwnerIndex = (ownerSelIdx >= 0) ? ownerSelIdx : 0;
    const std::size_t ownerSelCount = ownerCatalog_.selectableCount();
    snap.selectableOwnerCount = (ownerSelCount > 0) ? static_cast<int>(ownerSelCount) : 1;
    std::snprintf(snap.selectedOwnerName, sizeof(snap.selectedOwnerName), "%s", ownerApp.displayName.c_str());
    std::snprintf(snap.selectedOwnerStyle, sizeof(snap.selectedOwnerStyle), "%s", ownerApp.styleTag.c_str());
    std::snprintf(snap.selectedOwnerDescription, sizeof(snap.selectedOwnerDescription), "%s", ownerApp.description.c_str());
    snap.characterSelectFocus = characterSelectFocus_;

    snap.renderOptions = renderOptions_;
    snap.cameraMode = camera_.mode();
    snap.fps = smoothedFps_;

    snap.playerPosition = player_.position();
    snap.playerSpeed = player_.longitudinalSpeed();
    snap.playerVerticalVelocity = player_.verticalVelocity();
    snap.playerLane = player_.currentLane();
    snap.playerTargetLane = player_.targetLane();
    snap.playerGrounded = player_.isGrounded();
    snap.playerDucking = player_.isDucking();
    snap.playerRecovering = player_.isRecovering();
    snap.penaltyTimeRemaining = player_.penaltyTimeRemaining();
    snap.playerVulnerable = player_.isVulnerable();
    snap.vulnerabilityTimeRemaining = player_.vulnerabilityTimeRemaining();
    snap.recoveryFeedbackTimer = player_.recoveryFeedbackTimer();

    const std::uint64_t rawSupportId = player_.supportSurfaceId();
    snap.playerSurfaceId = SurfaceSystem::isObstacleTopSurfaceId(rawSupportId)
        ? SurfaceSystem::extractObstacleIdFromTopSurface(rawSupportId)
        : rawSupportId;
    snap.playerSurfaceType = player_.supportSurfaceType();
    snap.playerSupportHeight = player_.supportHeight();
    snap.playerRampSlopeDegrees = player_.supportSlopeDegrees();
    snap.playerLastContact = (lastCollisionResult_.lastContactType != ContactType::None)
        ? lastCollisionResult_.lastContactType
        : player_.lastVerticalContact();
    snap.playerJumpOrigin = player_.jumpOrigin();
    snap.playerLaunchHeight = player_.launchHeight();
    snap.playerPredictedApexY = player_.predictedApexY();
    snap.playerAppliedBoostImpulse = player_.appliedBoostImpulse();
    snap.playerTimeSinceLaunch = player_.timeSinceLaunch();
    snap.playerLastTrampolineId = player_.lastTrampolineId();

    // Distancia ate o proximo HighWall a frente do jogador (para telemetria F3)
    snap.hasNearestWall = false;
    snap.nearestWallDistance = 0.0f;
    const float pFrontZ = player_.position().z - player_.profile().halfLength;
    float bestWallDist = 1e9f;
    const std::vector<Segment>& segs = world_.segments();
    for (std::size_t s = 0; s < segs.size(); ++s) {
        const std::vector<Obstacle>& obsList = segs[s].obstacles;
        for (std::size_t o = 0; o < obsList.size(); ++o) {
            if (obsList[o].type != ObstacleType::HighWall) {
                continue;
            }
            const float dist = pFrontZ - obsList[o].bounds.max.z;
            if (dist >= -1.0f && dist < bestWallDist) {
                bestWallDist = (dist > 0.0f) ? dist : 0.0f;
                snap.hasNearestWall = true;
                snap.nearestWallDistance = bestWallDist;
            }
        }
    }

    if (gameMode_ == GameMode::Rescue) {
        snap.aiHeight = dogAI_.position().y;
        snap.aiVerticalVelocity = dogAI_.verticalVelocity();
        snap.aiGrounded = dogAI_.isGrounded();
        snap.aiSurfaceType = dogAI_.supportSurfaceType();
    } else {
        snap.aiHeight = owner_.position().y;
        snap.aiVerticalVelocity = owner_.verticalVelocity();
        snap.aiGrounded = owner_.isGrounded();
        snap.aiSurfaceType = owner_.supportSurfaceType();
    }
    snap.verticalSeparation = std::fabs(player_.position().y - snap.aiHeight);

    snap.ownerPosition = owner_.position();
    snap.ownerSpeed = owner_.longitudinalSpeed();
    snap.ownerLane = owner_.currentLane();
    snap.ownerTargetLane = owner_.targetLane();
    snap.ownerState = owner_.state();
    snap.ownerRecoverTimer = owner_.recoverTimeRemaining();
    snap.ownerHasDetectedObstacle = owner_.hasDetectedObstacle();
    snap.ownerDetectedObstacleType = owner_.detectedObstacleType();
    snap.ownerDetectedObstacleDistance = owner_.detectedObstacleDistance();

    snap.dogAiPosition = dogAI_.position();
    snap.dogAiSpeed = dogAI_.longitudinalSpeed();
    snap.dogAiLane = dogAI_.currentLane();
    snap.dogAiTargetLane = dogAI_.targetLane();
    snap.dogAiState = dogAI_.state();
    snap.dogAiEscapeTimer = dogAI_.escapeTimeRemaining();
    snap.dogAiEscapeCooldown = dogAI_.escapeCooldownRemaining();
    snap.dogAiAttractedTimer = dogAI_.attractedTimeRemaining();
    snap.dogAiRecoverTimer = dogAI_.collisionRecoverTimeRemaining();
    snap.dogAiHasDetectedObstacle = dogAI_.hasDetectedObstacle();
    snap.dogAiDetectedObstacleType = dogAI_.detectedObstacleType();
    snap.dogAiDetectedObstacleDistance = dogAI_.detectedObstacleDistance();

    snap.chaseDistance = chaseDistance();
    snap.lateralDistance = lateralDistance();
    snap.ownerDangerClose = (gameMode_ == GameMode::Escape) &&
        (snap.chaseDistance <= config::kDangerChaseDistance);

    snap.distanceTraveled = distanceTraveled_;
    snap.biscuitsCollected = biscuitsCollected_;
    snap.score = score();
    snap.highScore = highScore_.bestScore();
    snap.energy = player_.energy();
    snap.maxEnergy = config::kEnergyMax;
    snap.mischiefReady = player_.isMischiefReady();
    snap.mischiefActive = player_.isMischiefActive();
    snap.mischiefTimeRemaining = player_.mischiefTimeRemaining();
    snap.difficultyFactor = difficultyFactor();

    snap.matchElapsedTime = matchElapsedTime_;
    snap.treatInventory = player_.treatInventory();
    snap.treatMaxInventory = config::kRescueMaxTreats;
    snap.treatsCollectedTotal = treatsCollectedTotal_;
    snap.treatsUsedTotal = treatsUsedTotal_;
    snap.treatCooldownRemaining = player_.treatCooldownRemaining();
    snap.dogWithinTreatRange = isDogWithinTreatRange();
    snap.dogAttracted = dogAI_.isAttracted();

    bool blockedByObs = false;
    snap.canCaptureDog = canCaptureDogNow(&blockedByObs);
    snap.captureBlockedByObstacle = blockedByObs;
    snap.dogEscapeDanger = (gameMode_ == GameMode::Rescue) &&
        (snap.chaseDistance >= config::kRescueEscapeDangerDistance);
    snap.maxEscapeDistance = config::kRescueMaxEscapeDistance;
    snap.hasRescueRecord = rescueRecord_.hasRecord();
    snap.rescueBestTime = rescueRecord_.bestTimeSeconds();
    snap.rescueFeedbackTimer = rescueFeedbackTimer_;
    std::snprintf(
        snap.rescueFeedbackMessage,
        sizeof(snap.rescueFeedbackMessage),
        "%s",
        rescueFeedbackMessage_.c_str()
    );

    snap.activeSegments = world_.segmentCount();
    snap.recycledSegments = world_.recycledCount();
    snap.activeObstacles = world_.activeObstacleCount();
    snap.activeBiscuits = world_.totalUncollectedBiscuitCount();
    snap.activePlatforms = world_.activePlatformCount();
    snap.activeRamps = world_.activeRampCount();
    snap.activeTrampolines = world_.activeTrampolineCount();
    snap.activeHighWalls = world_.activeHighWallCount();
    snap.activeVerticalPattern = world_.activeVerticalPatternAtZ(player_.position().z);
    snap.verticalDebugCourseEnabled = world_.verticalDebugCourseEnabled();
    snap.trampolineDebugCourseEnabled = world_.trampolineDebugCourseEnabled();
    snap.totalCollisions = totalCollisions_;
    snap.ownerOutsideActiveWorld = world_.ownerOutsideActiveWorld();
    return snap;
}

void Game::resetMatchEntities(std::uint32_t seed) {
    timestep_.resetAll();
    collision_.reset();
    lastCollisionResult_.clear();

    gameOverReason_ = GameOverReason::None;
    isNewRecord_ = false;
    highScoreAtRunStart_ = highScore_.bestScore();
    hadRescueRecordAtRunStart_ = rescueRecord_.hasRecord();
    rescueBestTimeAtRunStart_ = rescueRecord_.bestTimeSeconds();

    distanceTraveled_ = 0.0f;
    matchElapsedTime_ = 0.0f;
    biscuitsCollected_ = 0;
    treatsCollectedTotal_ = 0;
    treatsUsedTotal_ = 0;
    totalCollisions_ = 0;
    biscuitAnimTime_ = 0.0f;
    gameOverAnimTime_ = 0.0f;
    introAnimTime_ = 0.0f;
    rescueFeedbackTimer_ = 0.0f;
    rescueFeedbackMessage_.clear();

    if (gameMode_ == GameMode::Rescue) {
        player_.resetAs(CharacterType::Owner);
        dogAI_.reset(player_.position().z);
        owner_.reset(0.0f);
    } else {
        player_.resetAs(CharacterType::Dog);
        owner_.reset(player_.position().z);
        dogAI_.reset(0.0f);
    }

    world_.init(
        config::kSegmentCount,
        config::kSegmentLength,
        config::kInitialRearSegments,
        config::kRecycleBehindMargin,
        config::kMinForwardRunway,
        seed,
        gameMode_
    );

    camera_.setGameMode(gameMode_);
    camera_.reset(player_.position());
}

void Game::triggerGameOver(GameOverReason reason) {
    state_ = GameState::GameOver;
    gameOverReason_ = reason;
    gameOverAnimTime_ = 0.0f;
    timestep_.resetAccumulator();

    // No Modo Fuga, salva novo recorde de pontuacao; no Modo Resgate, derrotas NUNCA atualizam o melhor tempo
    if (gameMode_ == GameMode::Escape) {
        const int finalScore = score();
        if (highScore_.updateBestInMemory(finalScore)) {
            if (finalScore > highScoreAtRunStart_ && finalScore > 0) {
                isNewRecord_ = true;
            }
        }
    }
    saveDirtyRecords();
}

void Game::triggerVictory() {
    if (state_ == GameState::Victory) {
        return;
    }
    state_ = GameState::Victory;
    gameOverReason_ = GameOverReason::None;
    gameOverAnimTime_ = 0.0f;
    timestep_.resetAccumulator();

    if (gameMode_ == GameMode::Rescue) {
        if (rescueRecord_.updateBestTimeInMemory(matchElapsedTime_)) {
            if (!hadRescueRecordAtRunStart_ || matchElapsedTime_ < rescueBestTimeAtRunStart_) {
                isNewRecord_ = true;
            }
        }
    }
    saveDirtyRecords();
}

void Game::setRescueFeedback(const char* text) {
    if (text == nullptr) {
        rescueFeedbackMessage_.clear();
        rescueFeedbackTimer_ = 0.0f;
        return;
    }
    rescueFeedbackMessage_ = text;
    rescueFeedbackTimer_ = config::kRescueFeedbackDuration;
}

void Game::saveDirtyRecords() {
    if (highScore_.isDirty()) {
        highScore_.save();
    }
    if (rescueRecord_.isDirty()) {
        rescueRecord_.save();
    }
}

} // namespace paw
