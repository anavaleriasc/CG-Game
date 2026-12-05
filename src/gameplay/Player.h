#pragma once

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "math/MathTypes.h"

namespace paw {

class Player {
public:
    Player();

    void configureProfile(CharacterType type, const config::CharacterProfile& profile);
    void reset();
    void resetAs(CharacterType type);

    // Comandos discretos de controle do jogador (compartilhados entre Fuga e Resgate)
    bool moveLeft();
    bool moveRight();
    bool requestLane(int newTargetLane);
    bool jump();
    bool startDuck();
    bool triggerFastFall();
    bool activateMischiefMode();

    // Inventario de petiscos e animacao de captura (Modo Resgate)
    bool addTreat();
    bool canUseTreat() const;
    bool consumeTreat();
    void triggerCaptureAnim();

    // Eventos externos de gameplay
    void applyCollisionPenalty();
    // Registra uma colisao leve: aplica penalidade de velocidade (1s) e inicia
    // a janela de vulnerabilidade (5s). Retorna true se o jogador JA estava
    // vulneravel (configurando segunda colisao leve -> Game Over).
    bool applyMinorCollision();
    void addEnergy(float amount);

    // Atualiza fisica, temporizadores e deslocamento em passo fixo.
    // ceilingBlocked indica se ha geometria suspensa impedindo retorno a altura normal.
    void update(float dt, float progressiveBaseSpeed, bool ceilingBlocked);

    // Utilitario de teste/depuracao para posicionar diretamente em testes unitarios
    void setPositionForTest(const Vec3& pos);

    // Consultas somente leitura
    CharacterType characterType() const { return characterType_; }
    const config::CharacterProfile& profile() const { return profile_; }
    const Vec3& position() const { return position_; }
    const Vec3& previousPosition() const { return previousPosition_; }
    float longitudinalSpeed() const { return longitudinalSpeed_; }
    float baseSpeed() const { return baseSpeed_; }
    float verticalVelocity() const { return verticalVelocity_; }
    int currentLane() const { return currentLane_; }
    int targetLane() const { return targetLane_; }
    bool isGrounded() const { return grounded_; }
    bool isJumping() const { return jumping_; }
    bool isFastFalling() const { return fastFalling_; }
    bool isDucking() const { return ducking_; }
    bool isCeilingBlocked() const { return ceilingBlocked_; }
    bool isRecovering() const { return recovering_; }
    float penaltyTimeRemaining() const { return penaltyTimer_; }
    bool isVulnerable() const { return vulnerable_; }
    float vulnerabilityTimeRemaining() const { return vulnerabilityTimer_; }
    float recoveryFeedbackTimer() const { return recoveryFeedbackTimer_; }

    float energy() const { return energy_; }
    bool isMischiefReady() const;
    bool isMischiefActive() const { return mischiefActive_; }
    float mischiefTimeRemaining() const { return mischiefTimer_; }

    int treatInventory() const { return treatInventory_; }
    float treatCooldownRemaining() const { return treatCooldownTimer_; }
    float captureAnimRemaining() const { return captureAnimTimer_; }
    bool isCaptureAnimActive() const { return captureAnimTimer_ > 0.0f; }

    float currentHeight() const;
    float leanDegrees() const { return leanDegrees_; }
    float animPhase() const { return animPhase_; }
    float tailPhase() const { return tailPhase_; }

    AABB bounds() const;
    AABB standingBounds() const;
    ProxyEntityState proxySnapshot() const;

private:
    void beginLaneTransition(int newTargetLane);
    void updateLaneMovement(float dt);
    void updateVerticalPhysics(float dt);
    void updateTimers(float dt, bool ceilingBlocked);
    void updateLongitudinalSpeed(float progressiveBaseSpeed);

    CharacterType characterType_;
    config::CharacterProfile profile_;

    Vec3 position_;
    Vec3 previousPosition_;
    float longitudinalSpeed_;
    float baseSpeed_;
    float verticalVelocity_;

    int currentLane_;
    int targetLane_;
    float laneStartX_;
    float laneTargetX_;
    float laneTransitionElapsed_;
    float laneTransitionDuration_;
    float lateralVelocity_;
    float leanDegrees_;

    bool grounded_;
    bool jumping_;
    bool fastFalling_;

    bool ducking_;
    float duckTimer_;
    bool ceilingBlocked_;

    bool recovering_;
    float penaltyTimer_;
    bool vulnerable_;
    float vulnerabilityTimer_;
    float recoveryFeedbackTimer_;

    float energy_;
    bool mischiefActive_;
    float mischiefTimer_;

    int treatInventory_;
    float treatCooldownTimer_;
    float captureAnimTimer_;

    float animPhase_;
    float tailPhase_;
};

} // namespace paw
