#include "core/FixedTimestep.h"

#include "math/MathTypes.h"

namespace paw {

FixedTimestep::FixedTimestep(float fixedDt, float maxFrameDelta, int maxSubSteps)
    : fixedDt_(fixedDt > kEpsilon && isFiniteFloat(fixedDt) ? fixedDt : config::kFixedTimeStep),
      maxFrameDelta_(maxFrameDelta > kEpsilon && isFiniteFloat(maxFrameDelta) ? maxFrameDelta : config::kMaxFrameDelta),
      maxSubSteps_(maxSubSteps > 0 ? maxSubSteps : config::kMaxSubStepsPerFrame),
      accumulator_(0.0f),
      totalSimulatedTime_(0.0),
      totalStepsExecuted_(0),
      clampedDeltaCount_(0) {
    if (maxFrameDelta_ < fixedDt_) {
        maxFrameDelta_ = fixedDt_;
    }
}

// APRESENTACAO - Independencia da taxa de quadros.
// O acumulador converte o tempo real em passos iguais de fisica (1/60 s).
// Um quadro lento pode executar varios passos; um quadro rapido pode nao executar
// nenhum. O limite de delta/subpassos evita tentar recuperar uma pausa muito longa.
int FixedTimestep::consumeSteps(float rawFrameDt) {
    if (!isFiniteFloat(rawFrameDt) || rawFrameDt <= 0.0f) {
        return 0;
    }

    float clampedDt = rawFrameDt;
    if (clampedDt > maxFrameDelta_) {
        clampedDt = maxFrameDelta_;
        ++clampedDeltaCount_;
    }

    accumulator_ += static_cast<double>(clampedDt);

    const double stepDt = static_cast<double>(fixedDt_);
    int steps = 0;
    while (accumulator_ >= stepDt && steps < maxSubSteps_) {
        accumulator_ -= stepDt;
        ++steps;
        ++totalStepsExecuted_;
        totalSimulatedTime_ += stepDt;
    }

    // Evita espiral da morte se o acumulador ainda estiver muito cheio apos maxSubSteps_
    if (steps == maxSubSteps_ && accumulator_ > stepDt) {
        accumulator_ = stepDt;
    }

    return steps;
}

void FixedTimestep::resetAccumulator() {
    accumulator_ = 0.0;
}

void FixedTimestep::resetAll() {
    accumulator_ = 0.0;
    totalSimulatedTime_ = 0.0;
    totalStepsExecuted_ = 0;
    clampedDeltaCount_ = 0;
}

float FixedTimestep::interpolationAlpha() const {
    return clamp(static_cast<float>(accumulator_) / fixedDt_, 0.0f, 1.0f);
}

} // namespace paw
