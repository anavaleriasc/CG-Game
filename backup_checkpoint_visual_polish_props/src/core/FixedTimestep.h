#pragma once

#include "core/GameConfig.h"

namespace paw {

class FixedTimestep {
public:
    explicit FixedTimestep(
        float fixedDt = config::kFixedTimeStep,
        float maxFrameDelta = config::kMaxFrameDelta,
        int maxSubSteps = config::kMaxSubStepsPerFrame
    );

    // Acumula o delta bruto do quadro (com clamping seguro) e retorna
    // quantos passos fixos devem ser executados neste quadro.
    int consumeSteps(float rawFrameDt);

    void resetAccumulator();
    void resetAll();

    float fixedDt() const { return fixedDt_; }
    float maxFrameDelta() const { return maxFrameDelta_; }
    int maxSubSteps() const { return maxSubSteps_; }
    float accumulator() const { return static_cast<float>(accumulator_); }
    float interpolationAlpha() const;
    double totalSimulatedTime() const { return totalSimulatedTime_; }
    int totalStepsExecuted() const { return totalStepsExecuted_; }
    int clampedDeltaCount() const { return clampedDeltaCount_; }

private:
    float fixedDt_;
    float maxFrameDelta_;
    int maxSubSteps_;
    double accumulator_;
    double totalSimulatedTime_;
    int totalStepsExecuted_;
    int clampedDeltaCount_;
};

} // namespace paw
