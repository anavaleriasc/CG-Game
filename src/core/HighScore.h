#pragma once

#include <string>

#include "core/GameConfig.h"

namespace paw {

// Recorde do Modo Fuga (maior pontuacao; formato legado compativel com highscore.dat)
class HighScore {
public:
    explicit HighScore(const std::string& filePath = config::kHighScoreFilePath);

    int load();
    bool save();
    bool updateBestInMemory(int candidateScore);

    int bestScore() const { return bestScore_; }
    bool isDirty() const { return dirty_; }
    const std::string& filePath() const { return filePath_; }

private:
    std::string filePath_;
    int bestScore_;
    bool dirty_;
};

// Recorde independente do Modo Resgate (menor tempo de captura bem-sucedida em segundos).
// Armazenado separadamente para nunca sobrescrever nem corromper highscore.dat.
class RescueRecord {
public:
    explicit RescueRecord(const std::string& filePath = config::kRescueRecordFilePath);

    bool load();
    bool save();
    // Atualiza somente se candidateTimeSeconds > 0 e (ainda nao ha recorde OU e estritamente menor).
    bool updateBestTimeInMemory(float candidateTimeSeconds);

    bool hasRecord() const { return hasRecord_; }
    float bestTimeSeconds() const { return bestTimeSeconds_; }
    bool isDirty() const { return dirty_; }
    const std::string& filePath() const { return filePath_; }

private:
    std::string filePath_;
    bool hasRecord_;
    float bestTimeSeconds_;
    bool dirty_;
};

} // namespace paw
