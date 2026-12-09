#pragma once

#include "core/DogCatalog.h"
#include "math/MathTypes.h"

namespace paw {

struct DogVisualTuning {
    float overallScale;
    float headWidthScale;
    float muzzleDepthScale;
};

struct DogBootVisualTuning {
    float frontOffsetZ;
    float rearOffsetZ;
    float offsetY;
    Vec3 scale;
};

inline DogVisualTuning dogVisualTuning(DogBreed breed) {
    switch (breed) {
        case DogBreed::Corgi:
            return DogVisualTuning{1.0f, 0.90f, 0.88f};
        case DogBreed::Husky:
            return DogVisualTuning{1.0f, 0.90f, 0.88f};
        case DogBreed::Beagle:
            return DogVisualTuning{0.85f, 0.88f, 0.84f};
        case DogBreed::Poodle:
        default:
            return DogVisualTuning{1.0f, 1.0f, 1.0f};
    }
}

inline DogBootVisualTuning dogBootVisualTuning(DogBreed breed) {
    switch (breed) {
        case DogBreed::Corgi:
            return DogBootVisualTuning{-0.020f, 0.002f, 0.0f, Vec3(0.96f, 0.86f, 1.06f)};
        case DogBreed::Husky:
            return DogBootVisualTuning{-0.017f, 0.012f, 0.0f, Vec3(0.88f, 0.92f, 1.00f)};
        case DogBreed::Beagle:
            return DogBootVisualTuning{-0.018f, 0.011f, 0.0f, Vec3(0.92f, 0.86f, 1.04f)};
        case DogBreed::Poodle:
        default:
            return DogBootVisualTuning{-0.015f, 0.015f, 0.0f, Vec3(1.04f, 1.00f, 1.02f)};
    }
}

} // namespace paw
