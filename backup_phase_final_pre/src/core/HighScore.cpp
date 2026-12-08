#include "core/HighScore.h"

#include <fstream>
#include <iomanip>

#include "math/MathTypes.h"

namespace paw {

HighScore::HighScore(const std::string& filePath)
    : filePath_(filePath),
      bestScore_(0),
      dirty_(false) {}

int HighScore::load() {
    bestScore_ = 0;
    dirty_ = false;
    if (filePath_.empty()) {
        return bestScore_;
    }

    std::ifstream in(filePath_.c_str());
    if (!in.is_open()) {
        return bestScore_;
    }

    int parsed = 0;
    if ((in >> parsed) && parsed >= 0) {
        bestScore_ = parsed;
    }
    return bestScore_;
}

bool HighScore::save() {
    if (filePath_.empty()) {
        return false;
    }

    std::ofstream out(filePath_.c_str(), std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << bestScore_ << "\n";
    if (!out.good()) {
        return false;
    }

    dirty_ = false;
    return true;
}

bool HighScore::updateBestInMemory(int candidateScore) {
    if (candidateScore > bestScore_) {
        bestScore_ = candidateScore;
        dirty_ = true;
        return true;
    }
    return false;
}

RescueRecord::RescueRecord(const std::string& filePath)
    : filePath_(filePath),
      hasRecord_(false),
      bestTimeSeconds_(0.0f),
      dirty_(false) {}

bool RescueRecord::load() {
    hasRecord_ = false;
    bestTimeSeconds_ = 0.0f;
    dirty_ = false;
    if (filePath_.empty()) {
        return false;
    }

    std::ifstream in(filePath_.c_str());
    if (!in.is_open()) {
        return false;
    }

    float parsed = 0.0f;
    if ((in >> parsed) && isFiniteFloat(parsed) && parsed > 0.05f && parsed < 36000.0f) {
        hasRecord_ = true;
        bestTimeSeconds_ = parsed;
        return true;
    }
    return false;
}

bool RescueRecord::save() {
    if (filePath_.empty() || !hasRecord_) {
        return false;
    }

    std::ofstream out(filePath_.c_str(), std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << std::fixed << std::setprecision(3) << bestTimeSeconds_ << "\n";
    if (!out.good()) {
        return false;
    }

    dirty_ = false;
    return true;
}

bool RescueRecord::updateBestTimeInMemory(float candidateTimeSeconds) {
    if (!isFiniteFloat(candidateTimeSeconds) || candidateTimeSeconds <= 0.05f) {
        return false;
    }

    if (!hasRecord_ || candidateTimeSeconds < bestTimeSeconds_) {
        hasRecord_ = true;
        bestTimeSeconds_ = candidateTimeSeconds;
        dirty_ = true;
        return true;
    }
    return false;
}

} // namespace paw
