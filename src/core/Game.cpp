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

std::string resolveAchievementsPath(
    const std::string& highScorePath,
    const std::string& achievementsPath
) {
    if (!achievementsPath.empty()) {
        return achievementsPath;
    }
    if (highScorePath.empty()) {
        return "";
    }
    return config::kAchievementsFilePath;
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
    const float t2a = config::kIntroPhase2AttentionEnd;
    const float t2b = config::kIntroPhase2BreakEnd;
    const float t3 = config::kIntroCutsceneDuration;
    const float endZ2b = (mode == GameMode::Escape) ? (introOriginZ - 1.60f) : (introOriginZ - 3.50f);

    st.supportShadowY = 0.0f;
    st.slopeDegrees = 0.0f;
    st.verticalVelocity = 0.0f;
    st.leanDegrees = 0.0f;
    st.yawDegrees = 0.0f;
    st.headYawDegrees = 0.0f;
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
    st.superJumpActive = false;
    st.superJumpTimer = 0.0f;
    st.introPitchDegrees = 0.0f;
    st.leashVisible = false;

    if (t < t1) {
        // Etapa 1: passeio tranquilo na guia ao lado da tutora
        const float u = clamp(t / t1, 0.0f, 1.0f);
        st.position = Vec3(
            lerp(0.85f, 0.68f, u),
            0.0f,
            lerp(introOriginZ + 3.05f, introOriginZ + 1.65f, u)
        );
        st.grounded = true;
        st.animPhase = t * 7.2f;
        st.tailPhase = t * 10.0f;
        st.leashVisible = true;
    } else if (t < t2a) {
        // Etapa 2: borboleta pousa/voa perto do focinho e chama a atencao do cachorro (guia estica)
        const float dt = t - t1;
        const float u = smoothstepCutscene(dt / (t2a - t1));
        const float hopY = 0.24f * std::fabs(std::sin(u * kPi * 2.0f));
        st.position = Vec3(
            lerp(0.68f, 0.34f, u),
            hopY,
            lerp(introOriginZ + 1.65f, introOriginZ + 0.85f, u)
        );
        st.grounded = (hopY < 0.03f);
        st.introPitchDegrees = -14.0f * std::sin(u * kPi);
        st.headYawDegrees = 14.0f * std::sin(u * kPi * 2.0f);
        st.animPhase = t1 * 7.2f + dt * 11.0f;
        st.tailPhase = t1 * 10.0f + dt * 20.0f;
        st.leashVisible = true;
    } else if (t < t2b) {
        // Etapa 3: cachorro se solta da guia e salta atras da borboleta
        const float dt = t - t2a;
        const float u = smoothstepCutscene(dt / (t2b - t2a));
        const float leapY = 0.44f * std::sin(u * kPi);
        st.position = Vec3(
            lerp(0.34f, 0.05f, u),
            leapY,
            lerp(introOriginZ + 0.85f, endZ2b, u)
        );
        st.grounded = (leapY < 0.03f);
        st.escaping = true;
        st.introPitchDegrees = -10.0f * std::sin(u * kPi);
        st.animPhase = 25.0f + dt * 15.0f;
        st.tailPhase = 41.0f + dt * 22.0f;
        st.leashVisible = false;
    } else {
        // Etapa 4: transicao continua ate a posicao exata de inicio da corrida
        const float dt = t - t2b;
        const float u = smoothstepCutscene(dt / (t3 - t2b));
        st.position = lerp(Vec3(0.05f, 0.0f, endZ2b), targetDogPos, u);
        st.grounded = true;
        st.escaping = (mode == GameMode::Rescue);
        st.introPitchDegrees = 0.0f;
        st.animPhase = 42.0f + dt * 16.0f;
        st.tailPhase = 66.0f + dt * 18.0f;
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
    const float t2a = config::kIntroPhase2AttentionEnd;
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
        st.animPhase = t * 5.0f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = -3.0f;
        st.introRightArmPitch = 34.0f + 4.0f * std::sin(t * 5.0f);
        st.introRightArmSpread = 6.0f;
        st.introRightElbowFlex = 24.0f;
        st.introLeftArmPitch = -14.0f * std::sin(t * 5.0f);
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
        st.animPhase = t1 * 5.0f + dt * 5.5f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = lerp(-3.0f, 16.0f, u);
        st.introRightArmPitch = lerp(34.0f, 76.0f, u);
        st.introRightArmSpread = lerp(6.0f, -4.0f, u);
        st.introRightElbowFlex = lerp(24.0f, 8.0f, u);
        st.introLeftArmPitch = lerp(0.0f, 48.0f, u);
        st.introLeftArmSpread = lerp(4.0f, -22.0f, u);
        st.introLeftElbowFlex = 20.0f;
        st.introHeadYaw = lerp(-10.0f, 4.0f, u);
        st.introHeadPitch = lerp(6.0f, -4.0f, u);
        st.leashVisible = true;
    } else if (t < t2b) {
        // Tutora reage com surpresa e ergue os bracos chamando o cachorro
        const float dt = t - t2a;
        const float u = smoothstepCutscene(dt / (t2b - t2a));
        st.position = Vec3(
            lerp(0.28f, 0.15f, u),
            0.0f,
            lerp(introOriginZ + 2.40f, introOriginZ + 2.65f, u)
        );
        st.animPhase = 14.8f + dt * 4.0f;
        st.introWalkAnimActive = true;
        st.introBendDegrees = lerp(20.0f, -12.0f, u);
        st.introRightArmPitch = lerp(116.0f, 52.0f, u);
        st.introRightArmSpread = lerp(24.0f, 8.0f, u);
        st.introRightElbowFlex = lerp(16.0f, 22.0f, u);
        st.introLeftArmPitch = lerp(108.0f, 38.0f, u);
        st.introLeftArmSpread = lerp(-24.0f, -8.0f, u);
        st.introLeftElbowFlex = lerp(16.0f, 22.0f, u);
        st.introHeadYaw = 8.0f * std::sin(u * kPi);
        st.introHeadPitch = lerp(-8.0f, 4.0f, u);
        st.leashVisible = false;
    } else {
        const float dt = t - t2b;
        const float u = smoothstepCutscene(dt / (t3 - t2b));
        st.position = lerp(Vec3(0.15f, 0.0f, introOriginZ + 2.65f), targetOwnerPos, u);
        st.animPhase = 19.4f + dt * 12.0f;
        st.introWalkAnimActive = false;
        st.approaching = (mode == GameMode::Escape);
        st.leashVisible = false;
    }

    st.leashHandWorld = computeOwnerRightHandWorld(st);
}

} // namespace

Game::Game(
    const std::string& highScorePath,
    const std::string& rescueRecordPath,
    const std::string& achievementsPath
)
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
      instructionsTab_(0),
      characterSelectFromMain_(false),
      exitConfirmationOpen_(false),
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
      combo_(),
      eventLog_(),
      soundEvents_(),
      particles_(),
      progression_(resolveAchievementsPath(highScorePath, achievementsPath)),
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
      favoriteToysUsedTotal_(0),
      dogCallsTotal_(0),
      powerUpsCollectedTotal_(0),
      destroyedObjectsTotal_(0),
      nextMilestoneMeters_(50),
      totalCollisions_(0),
      biscuitAnimTime_(0.0f),
      gameOverAnimTime_(0.0f),
      introAnimTime_(0.0f),
      introAttentionBarkTriggered_(false),
      introChaseBarkTriggered_(false),
      audioVolume_(0.80f),
      audioMuted_(false),
      smoothedFps_(60.0f),
      rescueFeedbackTimer_(0.0f),
      rescueFeedbackMessage_(),
      onboardingActive_(false),
      tutorialReplayRequested_(false),
      onboardingStep_(OnboardingStep::None),
      onboardingSpeedScale_(1.0f),
      onboardingRampTimer_(0.0f),
      onboardingStepTimer_(0.0f),
      laneBeforeRecentSwitch_(0),
      recentLaneSwitchZ_(0.0f),
      hasRecentLaneSwitch_(false),
      wasSuperJumpAir_(false),
      lastGroundedElevatedSurfaceId_(0u),
      activeWorldEvent_(WorldEventType::None),
      worldEventTimer_(0.0f),
      worldEventBannerTimer_(0.0f),
      shieldSmokeTimer_(0.0f),
      nextWorldEventDistance_(config::kWorldEventIntervalDistance),
      worldEventCycleCount_(0) {
    worldEventBannerText_[0] = '\0';
}

void Game::init(std::uint32_t seed) {
    highScore_.load();
    rescueRecord_.load();
    progression_.load();
    worldSeed_ = seed;
    gameMode_ = GameMode::Escape;
    menuScreen_ = MenuScreen::Main;
    menuSelectedOption_ = 0;
    lastMainSecondaryOption_ = 1;
    modeSelectedOption_ = 0;
    instructionsTab_ = 0;
    exitConfirmationOpen_ = false;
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
    startGameWithSeed(gameMode_, worldSeed_ * 1664525u + 1013904223u);
}

void Game::startGame(GameMode mode) {
    startGameWithSeed(mode, worldSeed_ * 1664525u + 1013904223u);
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
    soundEvents_.push(SoundId::RunStart);
}

void Game::startGameWithIntro() {
    startGameWithSeedAndIntro(gameMode_, worldSeed_ * 1664525u + 1013904223u);
}

void Game::startGameWithIntro(GameMode mode) {
    startGameWithSeedAndIntro(mode, worldSeed_ * 1664525u + 1013904223u);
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
    introAttentionBarkTriggered_ = false;
    introChaseBarkTriggered_ = false;
    state_ = GameState::IntroCutscene;
    soundEvents_.push(SoundId::RunStart);
}

void Game::skipIntroCutscene() {
    if (state_ != GameState::IntroCutscene) {
        return;
    }
    introAnimTime_ = config::kIntroCutsceneDuration;
    introAttentionBarkTriggered_ = true;
    introChaseBarkTriggered_ = true;
    state_ = GameState::Playing;
    timestep_.resetAccumulator();
}

void Game::reset() {
    resetWithSeed(worldSeed_ * 1664525u + 1013904223u);
}

void Game::resetWithSeed(std::uint32_t seed) {
    startGameWithSeed(gameMode_, seed);
}

void Game::returnToMenu() {
    const bool wasInMenu = (state_ == GameState::Menu);
    saveDirtyRecords();
    menuScreen_ = MenuScreen::Main;
    exitConfirmationOpen_ = false;
    menuSelectedOption_ = 0;
    lastMainSecondaryOption_ = 1;
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    resetMatchEntities(worldSeed_);
    state_ = GameState::Menu;
    if (!wasInMenu) {
        soundEvents_.push(SoundId::UiBack);
    }
}

void Game::shutdown() {
    saveDirtyRecords();
}

void Game::menuMoveSelection(int delta) {
    if (state_ != GameState::Menu || delta == 0) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        int next = (menuSelectedOption_ + delta) % config::kMainMenuOptionCount;
        if (next < 0) {
            next += config::kMainMenuOptionCount;
        }
        if (menuSelectedOption_ != next) {
            menuSelectedOption_ = next;
            soundEvents_.push(SoundId::UiNavigate);
        }
    } else if (menuScreen_ == MenuScreen::ModeSelect) {
        int next = (modeSelectedOption_ + delta) % 2;
        if (next < 0) {
            next += 2;
        }
        if (modeSelectedOption_ != next) {
            modeSelectedOption_ = next;
            soundEvents_.push(SoundId::UiNavigate);
        }
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        cycleSelectedDog(delta);
    } else if (menuScreen_ == MenuScreen::Instructions) {
        int next = (instructionsTab_ + delta) % 3;
        if (next < 0) {
            next += 3;
        }
        if (instructionsTab_ != next) {
            instructionsTab_ = next;
            soundEvents_.push(SoundId::UiNavigate);
        }
    }
}

void Game::menuMoveVertical(int delta) {
    if (state_ != GameState::Menu || delta == 0) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        const int before = menuSelectedOption_;
        if (delta < 0) {
            if (menuSelectedOption_ >= 1 && menuSelectedOption_ < config::kMainMenuOptionCount) {
                lastMainSecondaryOption_ = menuSelectedOption_;
            }
            menuSelectedOption_ = 0;
        } else if (menuSelectedOption_ == 0) {
            menuSelectedOption_ = clamp(lastMainSecondaryOption_, 1, config::kMainMenuOptionCount - 1);
        }
        if (menuSelectedOption_ != before) {
            soundEvents_.push(SoundId::UiNavigate);
        }
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        characterSelectFocus_ = (characterSelectFocus_ == 0) ? 1 : 0;
        soundEvents_.push(SoundId::UiNavigate);
    }
}

void Game::menuMoveHorizontal(int delta) {
    if (state_ != GameState::Menu || delta == 0) {
        return;
    }
    if (menuScreen_ == MenuScreen::Main) {
        if (menuSelectedOption_ >= 1 && menuSelectedOption_ < config::kMainMenuOptionCount) {
            const int secCount = config::kMainMenuOptionCount - 1;
            int idx = (menuSelectedOption_ - 1 + delta) % secCount;
            if (idx < 0) {
                idx += secCount;
            }
            const int next = idx + 1;
            if (menuSelectedOption_ != next) {
                menuSelectedOption_ = next;
                lastMainSecondaryOption_ = menuSelectedOption_;
                soundEvents_.push(SoundId::UiNavigate);
            }
        }
    } else if (menuScreen_ == MenuScreen::ModeSelect) {
        int next = (modeSelectedOption_ + delta) % 2;
        if (next < 0) {
            next += 2;
        }
        if (modeSelectedOption_ != next) {
            modeSelectedOption_ = next;
            soundEvents_.push(SoundId::UiNavigate);
        }
    } else if (menuScreen_ == MenuScreen::DogSelect) {
        if (characterSelectFocus_ == 1) {
            cycleSelectedOwner(delta);
        } else {
            cycleSelectedDog(delta);
        }
    } else if (menuScreen_ == MenuScreen::Instructions) {
        int next = (instructionsTab_ + delta) % 3;
        if (next < 0) {
            next += 3;
        }
        if (instructionsTab_ != next) {
            instructionsTab_ = next;
            soundEvents_.push(SoundId::UiNavigate);
        }
    }
}

bool Game::setMenuSelectedOption(int option) {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::Main) {
        return false;
    }
    if (option < 0 || option >= config::kMainMenuOptionCount || menuSelectedOption_ == option) {
        return false;
    }
    menuSelectedOption_ = option;
    if (option >= 1 && option < config::kMainMenuOptionCount) {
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
    const bool changed = (menuScreen_ != screen);
    menuScreen_ = screen;
    characterSelectFromMain_ = (screen == MenuScreen::CharacterSelect);
    exitConfirmationOpen_ = false;
    if (changed) {
        soundEvents_.push(SoundId::UiConfirm);
    }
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
    soundEvents_.push(SoundId::UiConfirm);
}

void Game::startSelectedMode() {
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
    startGameWithIntro(chosen);
}

void Game::confirmDogSelection(bool playIntro) {
    if (state_ != GameState::Menu || menuScreen_ != MenuScreen::DogSelect) {
        return;
    }
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    if (characterSelectFromMain_) {
        characterSelectFromMain_ = false;
        menuScreen_ = MenuScreen::Main;
        return;
    }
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
    if (exitConfirmationOpen_) {
        cancelExitConfirmation();
        return;
    }
    const MenuScreen prevScreen = menuScreen_;
    if (menuScreen_ == MenuScreen::DogSelect) {
        menuScreen_ = characterSelectFromMain_ ? MenuScreen::Main : MenuScreen::ModeSelect;
        characterSelectFromMain_ = false;
    } else {
        menuScreen_ = MenuScreen::Main;
    }
    if (menuScreen_ != prevScreen) {
        soundEvents_.push(SoundId::UiBack);
    }
}

void Game::requestExitConfirmation() {
    if (state_ == GameState::Menu && menuScreen_ == MenuScreen::Main) {
        if (!exitConfirmationOpen_) {
            soundEvents_.push(SoundId::UiConfirm);
        }
        exitConfirmationOpen_ = true;
    }
}

void Game::cancelExitConfirmation() {
    if (exitConfirmationOpen_) {
        soundEvents_.push(SoundId::UiBack);
    }
    exitConfirmationOpen_ = false;
}

bool Game::confirmExitConfirmation() {
    if (!exitConfirmationOpen_) {
        return false;
    }
    exitConfirmationOpen_ = false;
    return true;
}

void Game::toggleMenuInstructions() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = (menuScreen_ == MenuScreen::Instructions)
        ? MenuScreen::Main
        : MenuScreen::Instructions;
    soundEvents_.push(SoundId::UiConfirm);
}

void Game::closeSubMenu() {
    if (state_ != GameState::Menu) {
        return;
    }
    menuScreen_ = MenuScreen::Main;
    exitConfirmationOpen_ = false;
}

bool Game::setInstructionsTab(int tab) {
    if (tab < 0 || tab >= 3) {
        return false;
    }
    if (instructionsTab_ != tab) {
        instructionsTab_ = tab;
        soundEvents_.push(SoundId::UiNavigate);
    }
    return true;
}

void Game::setQuickPlayModeAndOpenSelect(GameMode mode) {
    if (state_ != GameState::Menu) {
        return;
    }
    setGameMode(mode);
    selectedDogBreed_ = dogCatalog_.resolveOrDefault(selectedDogBreed_).breed;
    selectedOwnerAvatar_ = ownerCatalog_.resolveOrDefault(selectedOwnerAvatar_).avatar;
    characterSelectFocus_ = 0;
    menuScreen_ = MenuScreen::DogSelect;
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
    const DogBreed prev = selectedDogBreed_;
    selectedDogBreed_ = dogCatalog_.cycleSelectable(selectedDogBreed_, delta);
    soundEvents_.push(SoundId::UiNavigate);
    if (selectedDogBreed_ != prev) {
        soundEvents_.push(SoundId::DogBark);
    }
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
    soundEvents_.push(SoundId::UiNavigate);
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
        if (state_ == GameState::Menu &&
            isFiniteFloat(rawFrameDt) && rawFrameDt > 0.0f) {
            biscuitAnimTime_ += clamp(rawFrameDt, 0.0f, config::kMaxFrameDelta);
        } else if (state_ == GameState::IntroCutscene) {
            if (isFiniteFloat(rawFrameDt) && rawFrameDt > 0.0f) {
                const float clampedDt = clamp(rawFrameDt, 0.0f, config::kMaxFrameDelta);
                introAnimTime_ += clampedDt;
                biscuitAnimTime_ += clampedDt;
            }
            if (!introAttentionBarkTriggered_ && introAnimTime_ >= config::kIntroPhase1WalkEnd) {
                introAttentionBarkTriggered_ = true;
                soundEvents_.push(SoundId::DogBark);
            }
            if (!introChaseBarkTriggered_ && introAnimTime_ >= config::kIntroPhase2AttentionEnd) {
                introChaseBarkTriggered_ = true;
                soundEvents_.push(SoundId::DogBark);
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
            shieldSmokeTimer_ = std::max(0.0f, shieldSmokeTimer_ - clampedDt);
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

// APRESENTACAO - Coordenador das regras, sem chamadas OpenGL.
// Somente Playing avanca a partida: pausa/menu nao consomem os temporizadores
// da corrida. A atualizacao comum acontece antes de delegar ao modo escolhido.
void Game::fixedUpdate(float dt) {
    if (state_ != GameState::Playing || !isFiniteFloat(dt) || dt <= 0.0f) {
        return;
    }

    eventLog_.beginFrame();
    biscuitAnimTime_ += dt;
    matchElapsedTime_ += dt;
    world_.updateTrampolineAnimations(dt);
    world_.updateDynamicProps(dt);
    particles_.update(dt);
    progression_.updateToastTimer(dt);
    updateOnboarding(dt);
    updateWorldEvents(dt);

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

void Game::updateOnboarding(float dt) {
    if (!onboardingActive_) {
        onboardingSpeedScale_ = 1.0f;
        return;
    }

    if (onboardingStep_ != OnboardingStep::Completed && onboardingStep_ != OnboardingStep::None) {
        onboardingSpeedScale_ = config::kOnboardingSlowSpeedFactor;
        onboardingStepTimer_ += dt;
        return;
    }

    if (onboardingStep_ == OnboardingStep::Completed) {
        onboardingRampTimer_ += dt;
        const float u = clamp(onboardingRampTimer_ / config::kOnboardingRampDuration, 0.0f, 1.0f);
        onboardingSpeedScale_ = lerp(config::kOnboardingSlowSpeedFactor, 1.0f, u);
        if (u >= 1.0f) {
            onboardingActive_ = false;
            onboardingSpeedScale_ = 1.0f;
        }
    }
}

void Game::advanceOnboardingOnAction(OnboardingStep requiredStep) {
    if (!onboardingActive_ || onboardingStep_ != requiredStep) {
        return;
    }
    onboardingStepTimer_ = 0.0f;
    if (requiredStep == OnboardingStep::MoveLanes) {
        onboardingStep_ = OnboardingStep::Jump;
    } else if (requiredStep == OnboardingStep::Jump) {
        onboardingStep_ = OnboardingStep::DuckOrSlide;
    } else if (requiredStep == OnboardingStep::DuckOrSlide) {
        onboardingStep_ = OnboardingStep::ModeAbility;
    } else if (requiredStep == OnboardingStep::ModeAbility) {
        onboardingStep_ = OnboardingStep::Completed;
        onboardingRampTimer_ = 0.0f;
        progression_.markOnboardingCompleted(gameMode_);
    }
}

void Game::enableOnboardingForRun(bool forceRestart) {
    onboardingActive_ = true;
    onboardingStep_ = OnboardingStep::MoveLanes;
    onboardingSpeedScale_ = config::kOnboardingSlowSpeedFactor;
    onboardingRampTimer_ = 0.0f;
    onboardingStepTimer_ = 0.0f;
    if (forceRestart && state_ == GameState::Menu) {
        startGameWithIntro(gameMode_);
    }
}

void Game::requestTutorialReplay() {
    tutorialReplayRequested_ = true;
    progression_.resetOnboardingCompleted();
}

void Game::skipOnboarding() {
    if (!onboardingActive_) {
        return;
    }
    onboardingActive_ = false;
    onboardingStep_ = OnboardingStep::Completed;
    onboardingSpeedScale_ = 1.0f;
    progression_.markOnboardingCompleted(gameMode_);
}

void Game::updateWorldEvents(float dt) {
    if (worldEventBannerTimer_ > 0.0f) {
        worldEventBannerTimer_ -= dt;
        if (worldEventBannerTimer_ <= 0.0f) {
            worldEventBannerTimer_ = 0.0f;
            worldEventBannerText_[0] = '\0';
        }
    }

    if (activeWorldEvent_ != WorldEventType::None) {
        worldEventTimer_ -= dt;
        if (worldEventTimer_ <= 0.0f) {
            worldEventTimer_ = 0.0f;
            activeWorldEvent_ = WorldEventType::None;
            world_.setActiveWorldEvent(WorldEventType::None);
        }
        return;
    }

    if (distanceTraveled_ >= nextWorldEventDistance_) {
        nextWorldEventDistance_ += config::kWorldEventIntervalDistance;
        ++worldEventCycleCount_;
        activeWorldEvent_ = ((worldEventCycleCount_ % 2) == 1)
            ? WorldEventType::CookieFestival
            : WorldEventType::MovingDay;
        worldEventTimer_ = config::kWorldEventDuration;
        world_.setActiveWorldEvent(activeWorldEvent_);
        worldEventBannerTimer_ = 2.6f;
        std::snprintf(
            worldEventBannerText_, sizeof(worldEventBannerText_),
            "%s",
            (activeWorldEvent_ == WorldEventType::CookieFestival)
                ? ""
                : "DIA DE MUDANCA NA VIZINHANCA!"
        );
    }
}

// APRESENTACAO - Superfaro: atracao visivel em tres dimensoes.
// O vetor do biscoito ao centro da hitbox orienta o movimento em X, Y e Z.
// Limitamos o passo para nao ultrapassar o destino e rejeitamos caminhos bloqueados.
// Aqui apenas movemos o item; CollisionSystem confirma o contato, marca collected
// e permite que Game contabilize uma unica coleta. Renderer oculta apenas coletados.
void Game::updateSuperScentPull(float dt) {
    const bool scentActive = player_.isSuperScentActive() && gameMode_ == GameMode::Escape;
    const Vec3 dogCenter = player_.bounds().center();
    const float radiusSq = config::kSuperScentRadius * config::kSuperScentRadius;
    std::vector<Segment>& segments = world_.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        const bool nearby = seg.zBack >= dogCenter.z - 8.0f && seg.zFront <= dogCenter.z + 8.0f;
        for (std::size_t b = 0; b < seg.biscuits.size(); ++b) {
            Biscuit& biscuit = seg.biscuits[b];
            biscuit.beingPulled = false;
            if (!scentActive || !nearby || biscuit.collected) {
                continue;
            }
            const Vec3 diff = dogCenter - biscuit.position;
            const float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
            if (distSq > radiusSq || distSq <= 1e-6f) {
                continue;
            }
            // Restricao obrigatoria: nunca puxa biscoitos atraves de muros solidos ou caminhoes
            if (collision_.hasSolidObstacleBetween(dogCenter, biscuit.position, world_)) {
                biscuit.beingPulled = false;
                continue;
            }
            biscuit.beingPulled = true;
            const float dist = std::sqrt(distSq);
            const float pullSpeed = config::kSuperScentPullSpeed + player_.longitudinalSpeed();
            const float step = pullSpeed * dt;
            if (step >= dist) {
                biscuit.position = dogCenter;
            } else {
                biscuit.position.x += (diff.x / dist) * step;
                biscuit.position.y += (diff.y / dist) * step;
                biscuit.position.z += (diff.z / dist) * step;
            }
            const float horizontalR = config::kBiscuitHalfSize + config::kBiscuitPickupMargin;
            biscuit.bounds = AABB::fromCenterExtents(biscuit.position, Vec3(horizontalR, 0.18f, horizontalR));
        }
    }
}

void Game::updateObstacleClearancesAndCombo(
    const Vec3& prevPos,
    const Vec3& currPos,
    bool wasGrounded,
    std::uint64_t prevSurfaceId,
    SurfaceType /*prevSurfaceType*/
) {
    const bool currGrounded = player_.isGrounded();
    const std::uint64_t currSurfaceId = player_.supportSurfaceId();
    const SurfaceType currSurfaceType = player_.supportSurfaceType();

    if (currGrounded) {
        if (currSurfaceType == SurfaceType::Ramp && currSurfaceId != prevSurfaceId) {
            eventLog_.emit(GameplayEventType::RampEntered, currSurfaceId);
        } else if (currSurfaceType == SurfaceType::FlatPlatform) {
            if (currSurfaceId != prevSurfaceId) {
                eventLog_.emit(GameplayEventType::PlatformEntered, currSurfaceId);
            }
            if (!wasGrounded && lastGroundedElevatedSurfaceId_ != 0u &&
                lastGroundedElevatedSurfaceId_ != currSurfaceId) {
                eventLog_.emit(GameplayEventType::PlatformJumpCompleted, currSurfaceId);
                if (gameMode_ == GameMode::Escape) {
                    combo_.registerValidAction();
                }
            }
            lastGroundedElevatedSurfaceId_ = currSurfaceId;
        } else if (currSurfaceType == SurfaceType::Ground) {
            lastGroundedElevatedSurfaceId_ = 0u;
        }
    }

    if (hasRecentLaneSwitch_ && (recentLaneSwitchZ_ - currPos.z) > 14.0f) {
        hasRecentLaneSwitch_ = false;
    }

    const float prevBackZ = prevPos.z + player_.profile().halfLength;
    const float currBackZ = currPos.z + player_.profile().halfLength;
    const float minZ = currPos.z - player_.profile().halfLength - 4.0f;
    const float maxZ = prevBackZ + 6.0f;
    std::vector<Segment>& segments = world_.mutableSegments();
    for (std::size_t s = 0; s < segments.size(); ++s) {
        Segment& seg = segments[s];
        if (seg.zBack < minZ || seg.zFront > maxZ) {
            continue;
        }
        for (std::size_t i = 0; i < seg.obstacles.size(); ++i) {
            Obstacle& obs = seg.obstacles[i];
            if (obs.clearedTriggered || obs.destroyed || obs.hitTriggered) {
                continue;
            }
            const bool justPassed =
                (prevBackZ >= obs.bounds.min.z) &&
                (currBackZ < obs.bounds.min.z);
            if (!justPassed) {
                continue;
            }

            const bool sameLane = (obs.lane == player_.currentLane());
            bool cleared = false;
            GameplayEventType evType = GameplayEventType::ObstacleCleared;

            if (sameLane) {
                if (obs.type == ObstacleType::NarrowPassage && gameMode_ == GameMode::Escape) {
                    cleared = true;
                    evType = GameplayEventType::NarrowPassageCleared;
                } else if (obs.type == ObstacleType::HighWall &&
                           (!currGrounded || !wasGrounded || wasSuperJumpAir_ || currPos.y > 0.25f)) {
                    cleared = true;
                    evType = GameplayEventType::WallCleared;
                } else if (obs.type == ObstacleType::LowJumpable &&
                           (!currGrounded || !wasGrounded || currPos.y > 0.05f)) {
                    cleared = true;
                } else if (obs.type == ObstacleType::OverheadDuckable &&
                           (player_.isDucking() || player_.slideBlend() > 0.10f)) {
                    cleared = true;
                }
            } else if (hasRecentLaneSwitch_ && obs.lane == laneBeforeRecentSwitch_) {
                const float switchDist = recentLaneSwitchZ_ - obs.bounds.max.z;
                if (switchDist >= 0.4f && switchDist <= 12.0f) {
                    cleared = true;
                }
            }

            if (cleared) {
                obs.clearedTriggered = true;
                eventLog_.emit(evType, obs.id, obs.lane);
                if (gameMode_ == GameMode::Escape) {
                    combo_.registerValidAction();
                }
            }
        }

        // Poças de lama e bolas saltadas/desviadas
        for (std::size_t d = 0; d < seg.dynamicProps.size(); ++d) {
            DynamicProp& prop = seg.dynamicProps[d];
            if (prop.clearedTriggered || prop.destroyed || prop.hitTriggered) {
                continue;
            }
            const bool justPassedProp =
                (prevBackZ >= prop.bounds.min.z) &&
                (currBackZ < prop.bounds.min.z);
            if (prop.type == DynamicPropType::MudPuddle &&
                justPassedProp) {
                const bool jumpedSameLane =
                    (prop.lane == player_.currentLane()) &&
                    (!currGrounded || !wasGrounded || currPos.y > prop.bounds.max.y);
                const bool dodgedFromLane =
                    (hasRecentLaneSwitch_ && prop.lane == laneBeforeRecentSwitch_ &&
                     (recentLaneSwitchZ_ - prop.bounds.max.z) >= 0.4f &&
                     (recentLaneSwitchZ_ - prop.bounds.max.z) <= 12.0f);
                if (jumpedSameLane || dodgedFromLane) {
                    prop.clearedTriggered = true;
                    eventLog_.emit(GameplayEventType::ObstacleCleared, prop.id, prop.lane);
                    if (gameMode_ == GameMode::Escape) {
                        combo_.registerValidAction();
                    }
                }
            }
        }
    }
}

RunProgressSummary Game::buildRunProgressSummary(bool runEnded, bool wonRescue) const {
    RunProgressSummary s;
    s.totalBiscuitsRun = biscuitsCollected_;
    s.distanceMetersRun = static_cast<int>(std::floor(distanceTraveled_));
    s.maxComboMultiplierRun = combo_.maxMultiplier();
    s.destroyedObjectsRun = destroyedObjectsTotal_;
    s.powerUpsCollectedRun = powerUpsCollectedTotal_;
    s.treatsUsedRun = treatsUsedTotal_;
    s.dogCallsRun = dogCallsTotal_;
    s.favoriteToysUsedRun = favoriteToysUsedTotal_;
    s.elapsedSeconds = matchElapsedTime_;
    s.wonRescue = wonRescue;
    s.runEnded = runEnded;
    return s;
}

void Game::syncProgressionFrame() {
    const int prevUnlocked = progression_.unlockedAchievementCount();
    const int prevMissions = progression_.completedMissionsInRun();
    const RunProgressSummary summary = buildRunProgressSummary(false, false);
    progression_.processEvents(eventLog_.frameEvents(), summary);
    if (progression_.unlockedAchievementCount() > prevUnlocked ||
        progression_.completedMissionsInRun() > prevMissions) {
        soundEvents_.push(SoundId::AchievementUnlock);
    }
}

// APRESENTACAO - Modo Fuga: o jogador controla o cachorro.
// Este passo combina movimento, trampolim, atracao/coleta, resolucao de impactos
// e perseguicao da tutora. Os resultados alimentam pontuacao, efeitos e derrota.
// A malha desenhada nao decide colisoes: a regra usa volumes e estados fisicos.
void Game::fixedUpdateEscape(float dt) {
    shieldSmokeTimer_ = std::max(0.0f, shieldSmokeTimer_ - dt);
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();
    const bool onboardingProtection = onboardingActive_ &&
        onboardingStep_ != OnboardingStep::Completed && onboardingStep_ != OnboardingStep::None;
    const bool hadCollarBefore = player_.isProtectiveCollarActive();
    const bool hadBootsBefore = player_.isSuperJumpActive();
    const bool hadScentBefore = player_.isSuperScentActive();
    const bool prevGrounded = player_.isGrounded();
    const std::uint64_t prevSurfaceId = player_.supportSurfaceId();
    const SurfaceType prevSurfaceType = player_.supportSurfaceType();
    if (!prevGrounded && player_.jumpOrigin() == JumpOrigin::SuperJump) {
        wasSuperJumpAir_ = true;
    } else if (prevGrounded) {
        wasSuperJumpAir_ = false;
    }

    combo_.update(dt);

    // 1. Guarda AABB anterior e avalia obstrucao de teto antes de atualizar o cachorro
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, sustentacao vertical (rampas/plataformas) e timers do Player
    player_.update(dt, targetBaseSpeed, preCeilingBlocked, world_, onboardingSpeedScale_);

    if (hadCollarBefore && !player_.isProtectiveCollarActive()) {
        eventLog_.emit(GameplayEventType::PowerUpExpired, 0u, static_cast<int>(PowerUpType::ProtectiveCollar));
    }
    if (hadBootsBefore && !player_.isSuperJumpActive()) {
        eventLog_.emit(GameplayEventType::PowerUpExpired, 0u, static_cast<int>(PowerUpType::SuperJumpBoots));
    }
    if (hadScentBefore && !player_.isSuperScentActive()) {
        eventLog_.emit(GameplayEventType::PowerUpExpired, 0u, static_cast<int>(PowerUpType::SuperScent));
    }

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
        eventLog_.emit(GameplayEventType::TrampolineActivated, trampEv.trampolineId);
        soundEvents_.push(SoundId::Trampoline);
        combo_.registerValidAction();
    }

    // 2c. Superfaro: atrai biscoitos proximos com linha livre antes da coleta
    updateSuperScentPull(dt);

    // 3. Acumula distancia efetivamente percorrida e marcos
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }
    while (static_cast<int>(std::floor(distanceTraveled_)) >= nextMilestoneMeters_) {
        eventLog_.emit(GameplayEventType::DistanceMilestone, 0u, nextMilestoneMeters_);
        nextMilestoneMeters_ += 50;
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
    if (lastCollisionResult_.hitLateralBounce && !player_.isMischiefActive() &&
        !player_.isProtectiveCollarActive() && !onboardingProtection) {
        player_.applyLateralBounce(
            lastCollisionResult_.lateralBounceLane,
            lastCollisionResult_.lateralBounceDirection,
            lastCollisionResult_.lateralBounceWallX
        );
    }

    // 4b. Efeitos ambientais leves (lama, aspersor, folhas)
    if (lastCollisionResult_.hitMudPuddle) {
        particles_.spawnMudSplash(lastCollisionResult_.mudPuddlePos);
        bool destroyedByMischief = false;
        if (player_.isMischiefActive()) {
            std::vector<Segment>& segments = world_.mutableSegments();
            for (std::size_t s = 0; s < segments.size(); ++s) {
                for (std::size_t d = 0; d < segments[s].dynamicProps.size(); ++d) {
                    DynamicProp& prop = segments[s].dynamicProps[d];
                    if (prop.type == DynamicPropType::MudPuddle && !prop.destroyed &&
                        std::fabs(prop.position.x - lastCollisionResult_.mudPuddlePos.x) < 0.001f &&
                        std::fabs(prop.position.z - lastCollisionResult_.mudPuddlePos.z) < 0.001f) {
                        prop.destroyed = true;
                        prop.activeHazard = false;
                        ++destroyedObjectsTotal_;
                        combo_.registerValidAction();
                        combo_.addBonusScore(config::kLeafPileDestroyBonus * combo_.multiplier());
                        eventLog_.emit(GameplayEventType::ObjectDestroyed, prop.id);
                        soundEvents_.push(SoundId::ObstacleDestroy);
                        destroyedByMischief = true;
                    }
                }
            }
        }
        if (!destroyedByMischief) {
            player_.applyMudSlow(config::kMudSlowDuration);
        }
    }
    if (lastCollisionResult_.hitWaterSprinkler) {
        particles_.spawnWaterSpray(lastCollisionResult_.waterSprinklerPos);
        bool destroyedByMischief = false;
        if (player_.isMischiefActive()) {
            std::vector<Segment>& segments = world_.mutableSegments();
            for (std::size_t s = 0; s < segments.size(); ++s) {
                for (std::size_t d = 0; d < segments[s].dynamicProps.size(); ++d) {
                    DynamicProp& prop = segments[s].dynamicProps[d];
                    if (prop.type == DynamicPropType::WaterSprinkler && !prop.destroyed &&
                        std::fabs(prop.position.x - lastCollisionResult_.waterSprinklerPos.x) < 0.001f &&
                        std::fabs(prop.position.z - lastCollisionResult_.waterSprinklerPos.z) < 0.001f) {
                        prop.destroyed = true;
                        prop.activeHazard = false;
                        ++destroyedObjectsTotal_;
                        combo_.registerValidAction();
                        combo_.addBonusScore(config::kLeafPileDestroyBonus * combo_.multiplier());
                        eventLog_.emit(GameplayEventType::ObjectDestroyed, prop.id);
                        soundEvents_.push(SoundId::ObstacleDestroy);
                        destroyedByMischief = true;
                    }
                }
            }
        }
        if (!destroyedByMischief) {
            player_.applySprinklerSlow(config::kSprinklerSlowDuration);
        }
    }
    if (lastCollisionResult_.leafPilesScattered > 0) {
        particles_.spawnLeafScatter(lastCollisionResult_.lastLeafPilePos);
        if (lastCollisionResult_.leafHiddenBiscuits > 0) {
            biscuitsCollected_ += lastCollisionResult_.leafHiddenBiscuits;
            player_.addEnergy(static_cast<float>(lastCollisionResult_.leafHiddenBiscuits) * config::kEnergyPerBiscuit);
            for (int b = 0; b < lastCollisionResult_.leafHiddenBiscuits; ++b) {
                eventLog_.emit(GameplayEventType::CookieCollected);
            }
            soundEvents_.push(SoundId::CookieCollect);
        }
        if (player_.isMischiefActive()) {
            ++destroyedObjectsTotal_;
            combo_.registerValidAction();
            combo_.addBonusScore(config::kLeafPileDestroyBonus * combo_.multiplier());
            eventLog_.emit(GameplayEventType::ObjectDestroyed);
            soundEvents_.push(SoundId::ObstacleDestroy);
        }
    }

    // 4c. Coleta de Power-ups (Coleira Protetora, Botinhas Superpulo, Superfaro)
    for (std::size_t p = 0; p < lastCollisionResult_.collectedPowerUps.size(); ++p) {
        const CollectedPowerUpEvent& pev = lastCollisionResult_.collectedPowerUps[p];
        if (pev.type == PowerUpType::FavoriteToy) {
            continue;
        }
        ++powerUpsCollectedTotal_;
        player_.activatePowerUp(pev.type);
        eventLog_.emit(GameplayEventType::PowerUpCollected, pev.id, static_cast<int>(pev.type));
        eventLog_.emit(GameplayEventType::PowerUpActivated, pev.id, static_cast<int>(pev.type));
        soundEvents_.push(pev.type == PowerUpType::ProtectiveCollar
            ? SoundId::ShieldCollect : SoundId::PowerUpCollect);
    }

    // 5. Resolucao de colisoes (destrutivel em Travessura > Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            const ObstacleCollisionEvent& cev = lastCollisionResult_.enteredObstacles[i];

            if (world_.isSuppressingObstacles()) {
                continue;
            }

            if (onboardingProtection) {
                continue;
            }

            // Modo Travessura destroi qualquer obstaculo que registre contato no Modo Fuga.
            if (player_.isMischiefActive()) {
                std::vector<Segment>& segs = world_.mutableSegments();
                std::uint64_t destroyedObstacleId = 0u;
                for (std::size_t s = 0; s < segs.size(); ++s) {
                    if (cev.fromDynamicProp) {
                        for (std::size_t d = 0; d < segs[s].dynamicProps.size(); ++d) {
                            if (segs[s].dynamicProps[d].id == cev.obstacleId) {
                                segs[s].dynamicProps[d].destroyed = true;
                                segs[s].dynamicProps[d].activeHazard = false;
                            }
                        }
                    } else {
                        for (std::size_t o = 0; o < segs[s].obstacles.size(); ++o) {
                            if (segs[s].obstacles[o].id == cev.obstacleId) {
                                segs[s].obstacles[o].destroyed = true;
                                segs[s].obstacles[o].destroyAnimTimer = 0.01f;
                                destroyedObstacleId = segs[s].obstacles[o].id;
                            }
                        }
                    }
                    for (std::size_t f = 0; f < segs[s].surfaces.size(); ++f) {
                        WalkableSurface& surface = segs[s].surfaces[f];
                        if (surface.id == cev.obstacleId ||
                            (destroyedObstacleId != 0u && surface.ownerObstacleId == destroyedObstacleId)) {
                            surface.active = false;
                        }
                    }
                }
                const Vec3 center = cev.obstacleBounds.center();
                const float objectWidth = cev.obstacleBounds.max.x - cev.obstacleBounds.min.x;
                const float objectHeight = cev.obstacleBounds.max.y - cev.obstacleBounds.min.y;
                const float objectDepth = cev.obstacleBounds.max.z - cev.obstacleBounds.min.z;
                const float largestDimension = std::max(objectWidth, std::max(objectHeight, objectDepth));
                const float objectScale = clamp(largestDimension / 0.60f, 1.0f, 4.0f);
                const Vec3 debrisColor = (cev.visualStyle == ObstacleVisualStyle::InteractiveTrashBin)
                    ? Vec3(0.34f, 0.66f, 0.52f)
                    : ((cev.type == ObstacleType::WalkableVehicle || cev.type == ObstacleType::HighWall)
                        ? Vec3(0.52f, 0.58f, 0.62f)
                        : Vec3(0.80f, 0.62f, 0.36f));
                const int baseBonus = (cev.visualStyle == ObstacleVisualStyle::InteractiveTrashBin)
                    ? config::kTrashBinDestroyBonus
                    : config::kCardboardDestroyBonus;
                particles_.spawnObjectDestructionBurst(center, objectScale, debrisColor);
                combo_.addBonusScore(static_cast<int>(baseBonus * objectScale) * combo_.multiplier());
                if (cev.hasHiddenBiscuit) {
                    ++biscuitsCollected_;
                    eventLog_.emit(GameplayEventType::CookieCollected, cev.obstacleId);
                    soundEvents_.push(SoundId::CookieCollect);
                }
                ++destroyedObjectsTotal_;
                combo_.registerValidAction();
                eventLog_.emit(GameplayEventType::ObjectDestroyed, cev.obstacleId);
                soundEvents_.push(SoundId::ObstacleDestroy);
                continue;
            }

            eventLog_.emit(GameplayEventType::ObstacleCollision, cev.obstacleId, static_cast<int>(cev.severity));
            if (cev.severity == CollisionSeverity::Major) {
                ++majorHits;
            } else if (cev.severity == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        if (majorHits > 0 || minorHits > 0) {
            totalCollisions_ += (majorHits + minorHits);
            combo_.breakCombo();
        }

        bool collarPreventedMajorHit = false;
        // APRESENTACAO - A coleira absorve um impacto grave e e consumida.
        // A reposicao segura e os efeitos visuais comunicam a protecao; colisoes leves
        // continuam seguindo sua propria regra de vulnerabilidade.
        if (majorHits > 0 && player_.isProtectiveCollarActive() &&
            player_.consumeProtectiveCollar()) {
            float fallbackSafeZ = player_.position().z;
            for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
                const ObstacleCollisionEvent& collision =
                    lastCollisionResult_.enteredObstacles[i];
                if (collision.severity == CollisionSeverity::Major) {
                    fallbackSafeZ = std::max(
                        fallbackSafeZ,
                        collision.obstacleBounds.max.z +
                            player_.profile().halfLength + 0.05f);
                }
            }
            player_.applyProtectedShieldDisplacement(
                player_.currentLane(), 0, 0.0f, fallbackSafeZ);
            world_.clearAllObstaclesAndHazards();
            shieldSmokeTimer_ = config::kShieldSmokeScreenDuration;
            collarPreventedMajorHit = true;
            soundEvents_.push(SoundId::ShieldBreak);
        }

        if (majorHits > 0 && !collarPreventedMajorHit) {
            soundEvents_.push(SoundId::ObstacleHit);
            highScore_.updateBestInMemory(score());
            if (score() > highScoreAtRunStart_ && score() > 0) {
                isNewRecord_ = true;
            }
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            soundEvents_.push(SoundId::ObstacleHit);
            // APRESENTACAO - Uma colisao leve reduz a velocidade e abre uma janela
            // de vulnerabilidade. Outro impacto leve nessa janela encerra a partida;
            // por isso guardamos o estado anterior antes de aplicar a nova penalidade.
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

    // 6. Coleta de biscoitos (pontuacao + multiplicador de combo + energia do Modo Travessura)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        const int count = lastCollisionResult_.biscuitsCollected;
        biscuitsCollected_ += count;
        if (combo_.multiplier() > 1) {
            combo_.addBonusScore(count * (combo_.multiplier() - 1) * config::kBiscuitScorePoints);
        }
        player_.addEnergy(static_cast<float>(count) * config::kEnergyPerBiscuit);
        for (int b = 0; b < count; ++b) {
            eventLog_.emit(GameplayEventType::CookieCollected);
        }
        soundEvents_.push(SoundId::CookieCollect);
    }

    // 6b. Registra superacao de obstaculos e superfices para eventos e combos
    updateObstacleClearancesAndCombo(
        player_.previousPosition(),
        player_.position(),
        prevGrounded,
        prevSurfaceId,
        prevSurfaceType
    );
    syncProgressionFrame();

    const int currentScore = score();
    if (highScore_.updateBestInMemory(currentScore)) {
        if (currentScore > highScoreAtRunStart_ && currentScore > 0) {
            isNewRecord_ = true;
        }
    }

    // 7. Atualiza OwnerAI autonoma (FSM 5 estados, suavizada durante onboarding ativo)
    const bool softOnboarding = onboardingActive_ && (onboardingStep_ != OnboardingStep::Completed);
    const bool captured = owner_.update(dt, player_, world_, targetBaseSpeed, softOnboarding);
    if (captured && !softOnboarding) {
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

    // 9. Atualiza camera principal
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

// APRESENTACAO - Modo Resgate: os papeis de controle se invertem.
// A tutora passa a ser Player e o cachorro usa DogAI. A captura e manual;
// o objetivo e aproximar-se usando os recursos e concluir no menor tempo.
// Os perfis fisicos diferentes explicam por que a tutora nao passa em certos vaos.
void Game::fixedUpdateRescue(float dt) {
    const float diff = difficultyFactor();
    const float targetBaseSpeed = progressiveBaseSpeed();
    const bool onboardingProtection = onboardingActive_ &&
        onboardingStep_ != OnboardingStep::Completed && onboardingStep_ != OnboardingStep::None;
    const bool prevGrounded = player_.isGrounded();
    const std::uint64_t prevSurfaceId = player_.supportSurfaceId();
    const SurfaceType prevSurfaceType = player_.supportSurfaceType();

    // 1. Guarda AABB anterior e avalia obstrucao de teto para altura humana deslizando (0.92m)
    const AABB prevPlayerBounds = player_.bounds();
    const bool preCeilingBlocked = collision_.isCeilingBlocked(
        player_.standingBounds(),
        world_,
        player_.profile().duckHeight
    );

    // 2. Atualiza fisica, movimentacao, salto, deslizamento, sustentacao vertical e timers da Tutora
    player_.update(dt, targetBaseSpeed, preCeilingBlocked, world_, onboardingSpeedScale_);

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
        eventLog_.emit(GameplayEventType::TrampolineActivated, trampEv.trampolineId);
        soundEvents_.push(SoundId::Trampoline);
    }

    // 3. Acumula distancia percorrida pela tutora e marcos
    const float forwardStep = player_.previousPosition().z - player_.position().z;
    if (forwardStep > 0.0f) {
        distanceTraveled_ += forwardStep;
    }
    while (static_cast<int>(std::floor(distanceTraveled_)) >= nextMilestoneMeters_) {
        eventLog_.emit(GameplayEventType::DistanceMilestone, 0u, nextMilestoneMeters_);
        nextMilestoneMeters_ += 50;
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
    if (lastCollisionResult_.hitLateralBounce && !onboardingProtection) {
        player_.applyLateralBounce(
            lastCollisionResult_.lateralBounceLane,
            lastCollisionResult_.lateralBounceDirection,
            lastCollisionResult_.lateralBounceWallX
        );
    }

    // 4b. Efeitos ambientais leves (lama, aspersor, folhas)
    if (lastCollisionResult_.hitMudPuddle) {
        player_.applyMudSlow(config::kMudSlowDuration);
        particles_.spawnMudSplash(lastCollisionResult_.mudPuddlePos);
    }
    if (lastCollisionResult_.hitWaterSprinkler) {
        player_.applySprinklerSlow(config::kSprinklerSlowDuration);
        particles_.spawnWaterSpray(lastCollisionResult_.waterSprinklerPos);
    }
    if (lastCollisionResult_.leafPilesScattered > 0) {
        particles_.spawnLeafScatter(lastCollisionResult_.lastLeafPilePos);
    }

    // 4c. Coleta de Brinquedo Favorito no Modo Resgate
    for (std::size_t p = 0; p < lastCollisionResult_.collectedPowerUps.size(); ++p) {
        const CollectedPowerUpEvent& pev = lastCollisionResult_.collectedPowerUps[p];
        if (pev.type == PowerUpType::FavoriteToy) {
            ++powerUpsCollectedTotal_;
            player_.addFavoriteToy();
            eventLog_.emit(GameplayEventType::PowerUpCollected, pev.id, static_cast<int>(pev.type));
            soundEvents_.push(SoundId::PowerUpCollect);
            char msg[96];
            std::snprintf(
                msg, sizeof(msg),
                "Brinquedo Favorito coletado! [T] (%d/%d)",
                player_.favoriteToyInventory(),
                config::kRescueMaxFavoriteToys
            );
            setRescueFeedback(msg);
        }
    }

    // 5. Resolucao deterministica de gravidade (Major > RepeatedMinor > SingleMinor)
    if (!lastCollisionResult_.enteredObstacles.empty()) {
        int majorHits = 0;
        int minorHits = 0;
        for (std::size_t i = 0; i < lastCollisionResult_.enteredObstacles.size(); ++i) {
            if (onboardingProtection) {
                continue;
            }
            const CollisionSeverity sev = lastCollisionResult_.enteredObstacles[i].severity;
            eventLog_.emit(
                GameplayEventType::ObstacleCollision,
                lastCollisionResult_.enteredObstacles[i].obstacleId,
                static_cast<int>(sev)
            );
            if (sev == CollisionSeverity::Major) {
                ++majorHits;
            } else if (sev == CollisionSeverity::Minor) {
                ++minorHits;
            }
        }

        totalCollisions_ += static_cast<int>(lastCollisionResult_.enteredObstacles.size());

        if (majorHits > 0) {
            soundEvents_.push(SoundId::ObstacleHit);
            triggerGameOver(GameOverReason::MajorCollision);
            return;
        }

        if (minorHits > 0) {
            soundEvents_.push(SoundId::ObstacleHit);
            // APRESENTACAO - Uma colisao leve reduz a velocidade e abre uma janela
            // de vulnerabilidade. Outro impacto leve nessa janela encerra a partida;
            // por isso guardamos o estado anterior antes de aplicar a nova penalidade.
            const bool alreadyVulnerable = player_.isVulnerable();
            player_.applyMinorCollision();
            if (alreadyVulnerable || minorHits >= 2) {
                triggerGameOver(GameOverReason::RepeatedMinorCollision);
                return;
            }
        }
    }

    // 6. Coleta de petiscos armazenaveis (inventario ate kRescueMaxTreats = 5)
    if (lastCollisionResult_.biscuitsCollected > 0) {
        biscuitsCollected_ += lastCollisionResult_.biscuitsCollected;
        treatsCollectedTotal_ += lastCollisionResult_.biscuitsCollected;
        for (int b = 0; b < lastCollisionResult_.biscuitsCollected; ++b) {
            eventLog_.emit(GameplayEventType::CookieCollected);
        }
        soundEvents_.push(SoundId::CookieCollect);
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

    updateObstacleClearancesAndCombo(
        player_.previousPosition(),
        player_.position(),
        prevGrounded,
        prevSurfaceId,
        prevSurfaceType
    );
    syncProgressionFrame();

    // 7. Atualiza DogAI autonoma (FSM 5 estados, suavizada durante onboarding ativo)
    const bool softOnboarding = onboardingActive_ && (onboardingStep_ != OnboardingStep::Completed);
    dogAI_.update(dt, player_, world_, diff, onboardingSpeedScale_, softOnboarding);

    // 8. Verifica derrota por fuga excessiva do cachorro (> 40m)
    const float currentGap = chaseDistance();
    if (!softOnboarding && currentGap > config::kRescueMaxEscapeDistance) {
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
    const int beforeLane = player_.targetLane();
    const bool moved = player_.moveLeft();
    if (moved) {
        laneBeforeRecentSwitch_ = beforeLane;
        recentLaneSwitchZ_ = player_.position().z;
        hasRecentLaneSwitch_ = true;
        advanceOnboardingOnAction(OnboardingStep::MoveLanes);
        soundEvents_.push(SoundId::LaneSwitch);
    }
    return moved;
}

bool Game::movePlayerRight() {
    if (state_ != GameState::Playing) {
        return false;
    }
    const int beforeLane = player_.targetLane();
    const bool moved = player_.moveRight();
    if (moved) {
        laneBeforeRecentSwitch_ = beforeLane;
        recentLaneSwitchZ_ = player_.position().z;
        hasRecentLaneSwitch_ = true;
        advanceOnboardingOnAction(OnboardingStep::MoveLanes);
        soundEvents_.push(SoundId::LaneSwitch);
    }
    return moved;
}

bool Game::jumpPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    const bool jumped = player_.jump();
    if (jumped) {
        if (player_.jumpOrigin() == JumpOrigin::SuperJump) {
            particles_.spawnBootieJumpSparkles(player_.position());
            soundEvents_.push(SoundId::SuperJump);
        } else {
            soundEvents_.push(SoundId::Jump);
        }
        advanceOnboardingOnAction(OnboardingStep::Jump);
    }
    return jumped;
}

bool Game::duckOrFastFallPlayer() {
    if (state_ != GameState::Playing) {
        return false;
    }
    const bool acted = player_.isGrounded() ? player_.startDuck() : player_.triggerFastFall();
    if (acted) {
        soundEvents_.push(SoundId::DuckSlide);
        advanceOnboardingOnAction(OnboardingStep::DuckOrSlide);
    }
    return acted;
}

bool Game::activateMischiefMode() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Escape) {
        return false;
    }
    const bool activated = player_.activateMischiefMode();
    if (activated) {
        eventLog_.emit(GameplayEventType::MischiefActivated);
        soundEvents_.push(SoundId::MischiefActivate);
        advanceOnboardingOnAction(OnboardingStep::ModeAbility);
        syncProgressionFrame();
    }
    return activated;
}

// APRESENTACAO - O petisco altera a decisao/velocidade da DogAI por um tempo.
// Alcance, estoque e cooldown impedem uso ilimitado. Ele ajuda a aproximacao,
// mas nao substitui a verificacao de captura nem transporta o cachorro.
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
        char msg[96];
        std::snprintf(msg, sizeof(msg), "%s ja esta %s!",
            selectedDogAppearance().displayName.c_str(),
            selectedDogAppearance().gender == DogGender::Female ? "atraida" : "atraido");
        setRescueFeedback(msg);
        return false;
    }

    if (!isDogWithinTreatRange()) {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "%s ainda esta fora do alcance (max 20m)! Petisco mantido.",
            selectedDogAppearance().displayName.c_str());
        setRescueFeedback(msg);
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
    eventLog_.emit(GameplayEventType::TreatUsed);
    eventLog_.emit(GameplayEventType::DogDistracted);
    soundEvents_.push(SoundId::DogBark);
    advanceOnboardingOnAction(OnboardingStep::ModeAbility);
    syncProgressionFrame();
    char msg[96];
    std::snprintf(msg, sizeof(msg), "Petisco oferecido! %s esta %s (-35%% vel por 2s)!",
        selectedDogAppearance().displayName.c_str(),
        selectedDogAppearance().gender == DogGender::Female ? "atraida" : "atraido");
    setRescueFeedback(msg);
    return true;
}

bool Game::useFavoriteToy() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    if (player_.favoriteToyInventory() <= 0) {
        setRescueFeedback("Sem Brinquedo Favorito! Colete na pista.");
        return false;
    }

    if (player_.favoriteToyCooldownRemaining() > 0.0f) {
        char msg[96];
        std::snprintf(
            msg, sizeof(msg),
            "Brinquedo em recarga (%.1fs)!",
            static_cast<double>(player_.favoriteToyCooldownRemaining())
        );
        setRescueFeedback(msg);
        return false;
    }

    if (dogAI_.isAttracted()) {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "%s ja esta distraid%s!",
            selectedDogAppearance().displayName.c_str(),
            selectedDogAppearance().gender == DogGender::Female ? "a" : "o");
        setRescueFeedback(msg);
        return false;
    }

    if (!isDogWithinTreatRange()) {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "%s ainda esta fora do alcance (max 20m)! Brinquedo mantido.",
            selectedDogAppearance().displayName.c_str());
        setRescueFeedback(msg);
        return false;
    }

    if (!player_.consumeFavoriteToy()) {
        return false;
    }

    if (!dogAI_.applyFavoriteToyAttraction(config::kRescueToyAttractDuration, player_.targetLane())) {
        return false;
    }

    ++favoriteToysUsedTotal_;
    eventLog_.emit(GameplayEventType::FavoriteToyUsed);
    eventLog_.emit(GameplayEventType::DogDistracted);
    soundEvents_.push(SoundId::DogBark);
    advanceOnboardingOnAction(OnboardingStep::ModeAbility);
    syncProgressionFrame();
    char msg[96];
    std::snprintf(msg, sizeof(msg), "Brinquedo Favorito! %s esta distraid%s (-35%% vel por 3s)!",
        selectedDogAppearance().displayName.c_str(),
        selectedDogAppearance().gender == DogGender::Female ? "a" : "o");
    setRescueFeedback(msg);
    return true;
}

bool Game::callDogByName() {
    if (state_ != GameState::Playing || gameMode_ != GameMode::Rescue) {
        return false;
    }

    if (player_.callDogCooldownRemaining() > 0.0f) {
        char msg[96];
        std::snprintf(
            msg, sizeof(msg),
            "Chamado em recarga (%.1fs)!",
            static_cast<double>(player_.callDogCooldownRemaining())
        );
        setRescueFeedback(msg);
        return false;
    }

    if (!isDogWithinCallRange()) {
        setRescueFeedback("Aproxime-se a <= 12m para chamar pelo nome [Q]!");
        return false;
    }

    if (!player_.consumeCallDogCooldown()) {
        return false;
    }

    dogAI_.applyNameCallHesitation(config::kRescueCallHesitateDuration);
    ++dogCallsTotal_;
    eventLog_.emit(GameplayEventType::DogCalled);
    eventLog_.emit(GameplayEventType::DogDistracted);
    soundEvents_.push(SoundId::DogBark);
    advanceOnboardingOnAction(OnboardingStep::ModeAbility);
    syncProgressionFrame();
    char msg[96];
    std::snprintf(msg, sizeof(msg), "Voce chamou %s! %s hesitou por 1s!",
        selectedDogAppearance().displayName.c_str(),
        selectedDogAppearance().gender == DogGender::Female ? "Ela" : "Ele");
    setRescueFeedback(msg);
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
        eventLog_.emit(GameplayEventType::DogCaptured);
        advanceOnboardingOnAction(OnboardingStep::ModeAbility);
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
        soundEvents_.push(SoundId::UiConfirm);
    } else if (state_ == GameState::Paused) {
        state_ = GameState::Playing;
        timestep_.resetAccumulator();
        soundEvents_.push(SoundId::UiConfirm);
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

bool Game::isDogWithinCallRange() const {
    if (gameMode_ != GameMode::Rescue) {
        return false;
    }
    const float dz = player_.position().z - dogAI_.position().z;
    return dz >= 0.0f && dz <= config::kRescueCallRange;
}

// APRESENTACAO - Captura e uma condicao espacial, nao apenas uma distancia em Z.
// Conferimos alinhamento lateral, altura e linha livre entre as entidades.
// Assim, estar visualmente perto, mas separado por muro/plataforma, nao basta.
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

// APRESENTACAO - Pontuacao da Fuga soma distancia, biscoitos e bonus do combo.
// No Resgate o desempenho tambem e apresentado pelo tempo da captura;
// os recordes dos modos sao persistidos separadamente.
int Game::score() const {
    const int distancePts = static_cast<int>(std::floor(distanceTraveled_));
    const int total = distancePts + biscuitsCollected_ * config::kBiscuitScorePoints + combo_.bonusScore();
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
    if (state_ != GameState::IntroCutscene || introAnimTime_ < 0.95f || introAnimTime_ > 4.35f) {
        return st;
    }

    const float introOriginZ = (gameMode_ == GameMode::Escape) ? 6.0f : 0.0f;
    st.visible = true;
    st.wingPhase = introAnimTime_ * 24.0f;

    if (introAnimTime_ < config::kIntroPhase1WalkEnd) {
        // Chegada suave da borboleta aproximando-se do cachorro pela esquerda
        const float segDur = config::kIntroPhase1WalkEnd - 0.95f;
        const float u = clamp((introAnimTime_ - 0.95f) / segDur, 0.0f, 1.0f);
        st.position = Vec3(
            lerp(-1.95f, 0.56f, u),
            lerp(1.42f, 0.86f, u) + 0.06f * std::sin(u * kPi * 2.0f),
            lerp(introOriginZ + 1.10f, introOriginZ + 0.60f, u)
        );
        const float vx = (0.56f - (-1.95f)) / segDur;
        const float vz = (0.60f - 1.10f) / segDur;
        st.yawDegrees = std::atan2(-vx, -vz) * (180.0f / kPi);
    } else if (introAnimTime_ < config::kIntroPhase2AttentionEnd) {
        // Borboleta paira e danca bem perto do focinho do cachorro (~0.65m .. 1.05m), chamando atencao
        const float segDur = config::kIntroPhase2AttentionEnd - config::kIntroPhase1WalkEnd;
        const float u = clamp((introAnimTime_ - config::kIntroPhase1WalkEnd) / segDur, 0.0f, 1.0f);
        st.position = Vec3(
            0.44f + 0.24f * std::sin(u * kPi * 2.0f),
            0.78f + 0.14f * std::sin(u * kPi * 3.0f),
            lerp(introOriginZ + 0.55f, introOriginZ + 0.15f, u)
        );
        st.yawDegrees = 22.0f * std::cos(u * kPi * 2.0f);
    } else {
        // Borboleta dispara pela rua (-Z) enquanto o cachorro se solta e corre atras
        const float segDur = 4.35f - config::kIntroPhase2AttentionEnd;
        const float u = clamp((introAnimTime_ - config::kIntroPhase2AttentionEnd) / segDur, 0.0f, 1.0f);
        const float zProgress = 0.45f * u + 0.55f * u * u;
        st.position = Vec3(
            lerp(0.44f, -0.35f, u) + 0.40f * std::sin(u * kPi * 2.0f),
            lerp(0.84f, 1.85f, u) + 0.12f * std::sin(u * kPi * 3.0f),
            lerp(introOriginZ + 0.15f, introOriginZ - 14.50f, zProgress)
        );
        const float vx = ((-0.35f - 0.44f) + 0.40f * 2.0f * kPi * std::cos(u * kPi * 2.0f)) / segDur;
        const float vz = ((-14.50f - 0.15f) * (0.45f + 1.10f * u)) / segDur;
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
        st.protectiveCollarActive = player_.isProtectiveCollarActive();
        st.protectiveCollarTimer = player_.protectiveCollarTimeRemaining();
        st.superJumpActive = player_.isSuperJumpActive();
        st.superJumpTimer = player_.superJumpTimeRemaining();
        st.superScentActive = player_.isSuperScentActive();
        st.superScentTimer = player_.superScentTimeRemaining();
        st.shieldBreakTimer = player_.shieldBreakTimer();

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
        st.yawDegrees = dogAI_.yawDegrees();
        st.headYawDegrees = dogAI_.headYawDegrees();
        st.animPhase = dogAI_.animPhase();
        st.tailPhase = dogAI_.tailPhase();
        st.grounded = dogAI_.isGrounded();
        st.ducking = false;
        st.recovering = dogAI_.isRecoveringFromCollision();
        st.penaltyTimer = dogAI_.collisionRecoverTimeRemaining();
        st.attracted = dogAI_.isAttracted();
        st.attractedTimer = dogAI_.attractedTimeRemaining();
        st.favoriteToyAttracted = dogAI_.isFavoriteToyAttracted();
        st.calledHesitating = dogAI_.isCalledHesitating();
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
    snap.exitConfirmationOpen = exitConfirmationOpen_;
    snap.characterSelectFromMain = characterSelectFromMain_;
    snap.showMenuInstructions = (menuScreen_ == MenuScreen::Instructions);
    snap.menuSelectedOption = menuSelectedOption_;
    snap.modeSelectedOption = modeSelectedOption_;
    snap.instructionsTab = instructionsTab_;

    snap.onboardingActive = onboardingActive_;
    snap.onboardingStep = onboardingStep_;
    snap.onboardingSpeedScale = onboardingSpeedScale_;
    snap.onboardingAlreadyCompletedForMode = progression_.hasCompletedOnboarding(gameMode_);

    snap.protectiveCollarActive = player_.isProtectiveCollarActive();
    snap.protectiveCollarRemaining = player_.protectiveCollarTimeRemaining();
    snap.superJumpActive = player_.isSuperJumpActive();
    snap.superJumpRemaining = player_.superJumpTimeRemaining();
    snap.superScentActive = player_.isSuperScentActive();
    snap.superScentRemaining = player_.superScentTimeRemaining();
    snap.mudSlowRemaining = player_.mudSlowTimeRemaining();
    snap.sprinklerSlowRemaining = player_.sprinklerSlowTimeRemaining();
    snap.shieldClearRemaining = 0.0f;
    snap.shieldSmokeIntensity = clamp(shieldSmokeTimer_ /
        (config::kShieldSmokeScreenDuration - config::kShieldSmokeOpaqueDuration), 0.0f, 1.0f);

    snap.comboCount = combo_.actionCount();
    snap.comboMultiplier = combo_.multiplier();
    snap.maxComboCount = combo_.maxActionCount();
    snap.maxComboMultiplier = combo_.maxMultiplier();
    snap.comboTimeRemaining = combo_.timeRemaining();
    snap.comboBannerTimer = combo_.bannerTimer();
    std::snprintf(snap.comboBannerText, sizeof(snap.comboBannerText), "%s", combo_.bannerText());

    snap.favoriteToyInventory = player_.favoriteToyInventory();
    snap.favoriteToyMaxInventory = config::kRescueMaxFavoriteToys;
    snap.favoriteToyCooldownRemaining = player_.favoriteToyCooldownRemaining();
    snap.callDogCooldownRemaining = player_.callDogCooldownRemaining();
    snap.dogWithinCallRange = isDogWithinCallRange();
    snap.dogCalledHesitating = dogAI_.isCalledHesitating();
    snap.dogCalledTimer = dogAI_.callHesitateTimeRemaining();

    snap.activeWorldEvent = activeWorldEvent_;
    snap.worldEventTimeRemaining = worldEventTimer_;
    snap.worldEventBannerTimer = worldEventBannerTimer_;
    std::snprintf(snap.worldEventBannerText, sizeof(snap.worldEventBannerText), "%s", worldEventBannerText_);

    snap.activeMissionCount = progression_.activeMissionCount();
    snap.completedMissionsInRun = progression_.completedMissionsInRun();
    for (int i = 0; i < snap.activeMissionCount && i < 3; ++i) {
        const RunMission& rm = progression_.activeMissions()[static_cast<std::size_t>(i)];
        std::snprintf(snap.missions[i].title, sizeof(snap.missions[i].title), "%s", rm.title);
        std::snprintf(snap.missions[i].description, sizeof(snap.missions[i].description), "%s", rm.description);
        snap.missions[i].progress = rm.progress;
        snap.missions[i].target = rm.target;
        snap.missions[i].completed = rm.completed;
    }
    snap.missionToastTimer = progression_.missionToastTimer();
    std::snprintf(snap.missionToastText, sizeof(snap.missionToastText), "%s", progression_.missionToastText());

    snap.achievementCount = ProgressionSystem::kAchievementCount;
    snap.unlockedAchievementCount = progression_.unlockedAchievementCount();
    for (int i = 0; i < ProgressionSystem::kAchievementCount && i < 8; ++i) {
        const AchievementEntry& ae = progression_.achievements()[static_cast<std::size_t>(i)];
        std::snprintf(snap.achievements[i].title, sizeof(snap.achievements[i].title), "%s", ae.title);
        std::snprintf(snap.achievements[i].description, sizeof(snap.achievements[i].description), "%s", ae.description);
        snap.achievements[i].progress = ae.progress;
        snap.achievements[i].target = ae.target;
        snap.achievements[i].unlocked = ae.unlocked;
    }

    const DogAppearance& dogApp = selectedDogAppearance();
    snap.selectedDogBreed = dogApp.breed;
    snap.selectedDogGender = dogApp.gender;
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
    snap.audioMuted = audioMuted_;
    snap.audioVolumePercent = audioVolumePercent();
    return snap;
}

int Game::audioVolumePercent() const {
    return static_cast<int>(std::floor(clamp(audioVolume_, 0.0f, 1.0f) * 100.0f + 0.5f));
}

void Game::setAudioVolume(float volume) {
    if (!isFiniteFloat(volume)) {
        return;
    }
    const float clamped = clamp(volume, 0.0f, 1.0f);
    const int pct = static_cast<int>(std::floor(clamped * 100.0f + 0.5f));
    audioVolume_ = static_cast<float>(pct) / 100.0f;
}

float Game::stepAudioVolumeDown(float step) {
    if (!isFiniteFloat(step) || step <= 0.0f) {
        return audioVolume_;
    }
    setAudioVolume(audioVolume_ - step);
    return audioVolume_;
}

float Game::stepAudioVolumeUp(float step) {
    if (!isFiniteFloat(step) || step <= 0.0f) {
        return audioVolume_;
    }
    if (audioMuted_) {
        audioMuted_ = false;
    }
    setAudioVolume(audioVolume_ + step);
    return audioVolume_;
}

void Game::setAudioMuted(bool muted) {
    audioMuted_ = muted;
}

bool Game::toggleAudioMute() {
    audioMuted_ = !audioMuted_;
    return audioMuted_;
}

void Game::resetMatchEntities(std::uint32_t seed) {
    timestep_.resetAll();
    collision_.reset();
    lastCollisionResult_.clear();
    combo_.reset();
    eventLog_.resetRun();
    particles_.clear();
    progression_.startRun(gameMode_, seed);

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
    favoriteToysUsedTotal_ = 0;
    dogCallsTotal_ = 0;
    powerUpsCollectedTotal_ = 0;
    destroyedObjectsTotal_ = 0;
    nextMilestoneMeters_ = 50;
    totalCollisions_ = 0;
    biscuitAnimTime_ = 0.0f;
    gameOverAnimTime_ = 0.0f;
    introAnimTime_ = 0.0f;
    introAttentionBarkTriggered_ = false;
    introChaseBarkTriggered_ = false;
    rescueFeedbackTimer_ = 0.0f;
    rescueFeedbackMessage_.clear();

    onboardingActive_ = false;
    onboardingStep_ = OnboardingStep::None;
    onboardingSpeedScale_ = 1.0f;
    onboardingRampTimer_ = 0.0f;
    onboardingStepTimer_ = 0.0f;

    laneBeforeRecentSwitch_ = 0;
    recentLaneSwitchZ_ = 0.0f;
    hasRecentLaneSwitch_ = false;
    wasSuperJumpAir_ = false;
    lastGroundedElevatedSurfaceId_ = 0u;
    activeWorldEvent_ = WorldEventType::None;
    worldEventTimer_ = 0.0f;
    worldEventBannerTimer_ = 0.0f;
    shieldSmokeTimer_ = 0.0f;
    worldEventBannerText_[0] = '\0';
    nextWorldEventDistance_ = config::kWorldEventIntervalDistance;
    worldEventCycleCount_ = 0;
    world_.setSuppressObstacles(false);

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
    if (reason == GameOverReason::RepeatedMinorCollision) {
        world_.clearAllObstaclesAndHazards();
        shieldSmokeTimer_ = config::kShieldSmokeScreenDuration;
    }
    state_ = GameState::GameOver;
    gameOverReason_ = reason;
    gameOverAnimTime_ = 0.0f;
    combo_.breakCombo();
    timestep_.resetAccumulator();

    eventLog_.emit(GameplayEventType::RunFinished, 0u, static_cast<int>(reason), distanceTraveled_);
    const int prevUnlocked = progression_.unlockedAchievementCount();
    const int prevMissions = progression_.completedMissionsInRun();
    const RunProgressSummary summary = buildRunProgressSummary(true, false);
    progression_.processEvents(eventLog_.frameEvents(), summary);
    progression_.finalizeRun(summary);
    if (progression_.unlockedAchievementCount() > prevUnlocked ||
        progression_.completedMissionsInRun() > prevMissions) {
        soundEvents_.push(SoundId::AchievementUnlock);
    }
    soundEvents_.push(SoundId::GameOver);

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

    eventLog_.emit(GameplayEventType::RunFinished, 0u, 0, distanceTraveled_);
    const int prevUnlocked = progression_.unlockedAchievementCount();
    const int prevMissions = progression_.completedMissionsInRun();
    const RunProgressSummary summary = buildRunProgressSummary(true, true);
    progression_.processEvents(eventLog_.frameEvents(), summary);
    progression_.finalizeRun(summary);
    if (progression_.unlockedAchievementCount() > prevUnlocked ||
        progression_.completedMissionsInRun() > prevMissions) {
        soundEvents_.push(SoundId::AchievementUnlock);
    }
    soundEvents_.push(SoundId::Victory);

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
    if (progression_.isDirty()) {
        progression_.save();
    }
}

} // namespace paw
