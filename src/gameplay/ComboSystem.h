#pragma once

#include <cstdio>

#include "core/GameConfig.h"

namespace paw {

// Sistema de combos do Modo Fuga:
// 0-4 acoes -> 1x, 5-9 -> 2x, 10-19 -> 3x, 20+ -> 4x.
// Janela de inatividade (~8s), colisao prejudicial nao absorvida ou fim da partida encerram o combo.
class ComboSystem {
public:
    ComboSystem()
        : actionCount_(0),
          multiplier_(1),
          maxActionCount_(0),
          maxMultiplier_(1),
          timeRemaining_(0.0f),
          bannerTimer_(0.0f),
          bonusScore_(0) {
        bannerText_[0] = '\0';
    }

    void reset() {
        actionCount_ = 0;
        multiplier_ = 1;
        maxActionCount_ = 0;
        maxMultiplier_ = 1;
        timeRemaining_ = 0.0f;
        bannerTimer_ = 0.0f;
        bonusScore_ = 0;
        bannerText_[0] = '\0';
    }

    void update(float dt) {
        if (dt <= 0.0f) {
            return;
        }
        if (bannerTimer_ > 0.0f) {
            bannerTimer_ -= dt;
            if (bannerTimer_ <= 0.0f) {
                bannerTimer_ = 0.0f;
                bannerText_[0] = '\0';
            }
        }
        if (actionCount_ > 0 && timeRemaining_ > 0.0f) {
            timeRemaining_ -= dt;
            if (timeRemaining_ <= 0.0f) {
                breakCombo();
            }
        }
    }

    void registerValidAction() {
        ++actionCount_;
        if (actionCount_ > maxActionCount_) {
            maxActionCount_ = actionCount_;
        }
        timeRemaining_ = config::kComboInactivityTimeout;

        const int prevMult = multiplier_;
        multiplier_ = multiplierForCount(actionCount_);
        if (multiplier_ > maxMultiplier_) {
            maxMultiplier_ = multiplier_;
        }

        if (multiplier_ > prevMult) {
            bannerTimer_ = config::kComboBannerDuration;
            if (multiplier_ == 2) {
                std::snprintf(bannerText_, sizeof(bannerText_), "BOM GAROTO! 2x");
            } else if (multiplier_ == 3) {
                std::snprintf(bannerText_, sizeof(bannerText_), "INCRIVEL! 3x");
            } else if (multiplier_ >= 4) {
                std::snprintf(bannerText_, sizeof(bannerText_), "TRAVESSURA PERFEITA! 4x");
            }
        }
    }

    void addBonusScore(int rawPoints) {
        if (rawPoints > 0) {
            bonusScore_ += rawPoints;
        }
    }

    void breakCombo() {
        actionCount_ = 0;
        multiplier_ = 1;
        timeRemaining_ = 0.0f;
    }

    static int multiplierForCount(int count) {
        if (count >= config::kComboTier4Count) {
            return 4;
        }
        if (count >= config::kComboTier3Count) {
            return 3;
        }
        if (count >= config::kComboTier2Count) {
            return 2;
        }
        return 1;
    }

    int actionCount() const { return actionCount_; }
    int multiplier() const { return multiplier_; }
    int maxActionCount() const { return maxActionCount_; }
    int maxMultiplier() const { return maxMultiplier_; }
    float timeRemaining() const { return timeRemaining_; }
    float bannerTimer() const { return bannerTimer_; }
    const char* bannerText() const { return bannerText_; }
    int bonusScore() const { return bonusScore_; }

private:
    int actionCount_;
    int multiplier_;
    int maxActionCount_;
    int maxMultiplier_;
    float timeRemaining_;
    float bannerTimer_;
    int bonusScore_;
    char bannerText_[48];
};

} // namespace paw

