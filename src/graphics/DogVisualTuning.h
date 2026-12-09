#pragma once

#include "core/DogCatalog.h"

namespace paw {

struct DogVisualTuning {
    float overallScale;
    float headWidthScale;
    float muzzleDepthScale;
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

} // namespace paw
