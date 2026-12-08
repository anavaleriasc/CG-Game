#pragma once

#include "core/GameConfig.h"
#include "math/MathTypes.h"

namespace paw {

struct PlayerSpeedInput {
    float progressiveBaseSpeed;
    float initialSpeed;
    float maxBaseSpeed;
    float onboardingSpeedScale;
    bool supportsMischiefMode;
    bool mischiefActive;
    bool collisionRecovering;
    bool mudSlowActive;
    bool sprinklerSlowActive;

    PlayerSpeedInput()
        : progressiveBaseSpeed(config::kPlayerInitialSpeed),
          initialSpeed(config::kPlayerInitialSpeed),
          maxBaseSpeed(config::kPlayerMaxBaseSpeed),
          onboardingSpeedScale(1.0f),
          supportsMischiefMode(true),
          mischiefActive(false),
          collisionRecovering(false),
          mudSlowActive(false),
          sprinklerSlowActive(false) {}
};

struct DogAISpeedInput {
    float difficultyFactor;
    float onboardingSpeedScale;
    bool escapeBurstActive;
    bool avoidingObstacle;
    bool treatAttracted;
    bool favoriteToyAttracted;
    bool calledHesitating;
    bool collisionRecovering;

    DogAISpeedInput()
        : difficultyFactor(0.0f),
          onboardingSpeedScale(1.0f),
          escapeBurstActive(false),
          avoidingObstacle(false),
          treatAttracted(false),
          favoriteToyAttracted(false),
          calledHesitating(false),
          collisionRecovering(false) {}
};

// Composicao centralizada de velocidade efetiva (Secao 12):
// - Garante limites minimos e maximos coerentes (nunca imobiliza)
// - Para desaceleracoes simultaneas sobre a DogAI, prevalece o efeito mais intenso (sem empilhamento multiplicativo)
class SpeedComposer {
public:
    static float composePlayerSpeed(const PlayerSpeedInput& in) {
        const float clampedBase = isFiniteFloat(in.progressiveBaseSpeed)
            ? clamp(in.progressiveBaseSpeed, in.initialSpeed, in.maxBaseSpeed)
            : in.initialSpeed;
        const float onboardingScale = clamp(in.onboardingSpeedScale, 0.50f, 1.0f);
        const float pacedBase = clampedBase * onboardingScale;

        const float mischiefFactor = (in.supportsMischiefMode && in.mischiefActive)
            ? config::kMischiefSpeedMultiplier
            : 1.0f;

        float slowdownFactor = 1.0f;
        if (in.collisionRecovering && config::kCollisionSpeedMultiplier < slowdownFactor) {
            slowdownFactor = config::kCollisionSpeedMultiplier;
        }
        if (in.mudSlowActive && config::kMudSpeedFactor < slowdownFactor) {
            slowdownFactor = config::kMudSpeedFactor;
        }
        if (in.sprinklerSlowActive && config::kSprinklerSpeedFactor < slowdownFactor) {
            slowdownFactor = config::kSprinklerSpeedFactor;
        }

        const float rawSpeed = pacedBase * mischiefFactor * slowdownFactor;
        const float maxAllowed = in.maxBaseSpeed *
            (in.supportsMischiefMode ? config::kMischiefSpeedMultiplier : 1.0f);
        const float minFloor = (in.initialSpeed * onboardingScale < config::kMinEffectivePlayerSpeed)
            ? (in.initialSpeed * onboardingScale)
            : config::kMinEffectivePlayerSpeed;
        return clamp(rawSpeed, minFloor, maxAllowed);
    }

    static float composeDogAISpeed(const DogAISpeedInput& in) {
        const float diff = clamp(in.difficultyFactor, 0.0f, 1.0f);
        const float onboardingScale = clamp(in.onboardingSpeedScale, 0.50f, 1.0f);
        float desired = lerp(config::kDogInitialSpeed, config::kDogMaxBaseSpeed, diff) * onboardingScale;

        const bool distracted = in.treatAttracted || in.favoriteToyAttracted || in.calledHesitating;
        if (in.escapeBurstActive && !distracted) {
            desired += config::kDogEscapeSpeedBonus;
        }

        if (in.avoidingObstacle) {
            desired *= config::kDogAvoidSpeedFactor;
        }

        // Prevalece o efeito desacelerador mais intenso (sem multiplicar varias reducoes entre si)
        float strongestSlow = 1.0f;
        if (in.treatAttracted && config::kRescueTreatSpeedFactor < strongestSlow) {
            strongestSlow = config::kRescueTreatSpeedFactor;
        }
        if (in.favoriteToyAttracted && config::kRescueToySpeedFactor < strongestSlow) {
            strongestSlow = config::kRescueToySpeedFactor;
        }
        if (in.calledHesitating && config::kRescueCallSpeedFactor < strongestSlow) {
            strongestSlow = config::kRescueCallSpeedFactor;
        }
        if (in.collisionRecovering && config::kDogCollisionSpeedScale < strongestSlow) {
            strongestSlow = config::kDogCollisionSpeedScale;
        }
        desired *= strongestSlow;

        return clamp(desired, config::kMinEffectiveDogSpeed * onboardingScale, config::kDogAbsoluteMaxSpeed);
    }
};

} // namespace paw

