#pragma once

#include <cstdint>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "gameplay/WalkableSurface.h"
#include "math/MathTypes.h"

namespace paw {

class World;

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
    bool applyTrampolineLaunch(std::uint64_t trampolineId, float launchSurfaceY, float boostVelocity);
    bool startDuck();
    bool triggerFastFall();
    bool activateMischiefMode();

    // Inventario de petiscos, brinquedo favorito, chamado e animacao de captura (Modo Resgate)
    bool addTreat();
    bool canUseTreat() const;
    bool consumeTreat();
    bool addFavoriteToy();
    bool canUseFavoriteToy() const;
    bool consumeFavoriteToy();
    bool canCallDog() const;
    bool consumeCallDogCooldown();
    void triggerCaptureAnim();

    // Power-ups enxutos do Modo Fuga (Coleira Protetora, Superpulo, Superfaro)
    void activatePowerUp(PowerUpType type);
    bool consumeProtectiveCollar();
    void applyProtectedShieldDisplacement(int safeLane, int bounceDirection, float wallX, float fallbackSafeZ);

    // Efeitos ambientais temporarios (lama e aspersor)
    void applyMudSlow(float durationSeconds = config::kMudSlowDuration);
    void applySprinklerSlow(float durationSeconds = config::kSprinklerSlowDuration);

    // Eventos externos de gameplay
    void applyCollisionPenalty();
    // Registra uma colisao leve: aplica penalidade de velocidade (1s) e inicia
    // a janela de vulnerabilidade (5s). Retorna true se o jogador JA estava
    // vulneravel (configurando segunda colisao leve -> Game Over).
    bool applyMinorCollision();
    void addEnergy(float amount);

    // Atualiza fisica, temporizadores e deslocamento em passo fixo (somente chao Y = 0; legado).
    void update(float dt, float progressiveBaseSpeed, bool ceilingBlocked);

    // Atualiza fisica completa com sustentacao em rampas e plataformas elevadas (Fase 3.3).
    void update(
        float dt,
        float progressiveBaseSpeed,
        bool ceilingBlocked,
        const World& world,
        float onboardingSpeedScale = 1.0f
    );

    // Corrige velocidade/altura em caso de colisao ascendente contra a face inferior de uma estrutura
    void applyUndersideBump(float ceilingY);

    // Rebote lateral ao raspar/colidir lateralmente contra obstaculo ou veiculo alto:
    // empurra o personagem para fora da parede solida e retorna suavemente para a faixa segura de origem.
    void applyLateralBounce(int safeLane, int bounceDirection, float wallX);

    // Utilitario de teste/depuracao para posicionar diretamente em testes unitarios
    void setPositionForTest(const Vec3& pos);
    void setGroundedSupportForTest(const Vec3& pos, std::uint64_t surfaceId, SurfaceType surfaceType);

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
    bool isBoostedJumping() const {
        return !grounded_ && (jumpOrigin_ == JumpOrigin::Trampoline || jumpOrigin_ == JumpOrigin::SuperJump);
    }
    bool isTrampolineJumping() const { return !grounded_ && jumpOrigin_ == JumpOrigin::Trampoline; }
    bool isSuperJumping() const { return !grounded_ && jumpOrigin_ == JumpOrigin::SuperJump; }
    bool isFastFalling() const { return fastFalling_; }
    JumpOrigin jumpOrigin() const { return jumpOrigin_; }
    float launchHeight() const { return launchHeight_; }
    float predictedApexY() const;
    float appliedBoostImpulse() const { return appliedBoostImpulse_; }
    float timeSinceLaunch() const { return timeSinceLaunch_; }
    std::uint64_t lastTrampolineId() const { return lastTrampolineId_; }
    float landingImpactTimer() const { return landingImpactTimer_; }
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
    int favoriteToyInventory() const { return favoriteToyInventory_; }
    float favoriteToyCooldownRemaining() const { return favoriteToyCooldownTimer_; }
    float callDogCooldownRemaining() const { return callDogCooldownTimer_; }
    float captureAnimRemaining() const { return captureAnimTimer_; }
    bool isCaptureAnimActive() const { return captureAnimTimer_ > 0.0f; }

    bool isProtectiveCollarActive() const { return protectiveCollarTimer_ > 0.0f; }
    float protectiveCollarTimeRemaining() const { return protectiveCollarTimer_; }
    bool isSuperJumpActive() const { return superJumpTimer_ > 0.0f; }
    float superJumpTimeRemaining() const { return superJumpTimer_; }
    bool isSuperScentActive() const { return superScentTimer_ > 0.0f; }
    float superScentTimeRemaining() const { return superScentTimer_; }
    float shieldBreakTimer() const { return shieldBreakTimer_; }
    bool isMudSlowActive() const { return mudSlowTimer_ > 0.0f; }
    float mudSlowTimeRemaining() const { return mudSlowTimer_; }
    bool isSprinklerSlowActive() const { return sprinklerSlowTimer_ > 0.0f; }
    float sprinklerSlowTimeRemaining() const { return sprinklerSlowTimer_; }

    float currentHeight() const;
    float leanDegrees() const { return leanDegrees_; }
    float animPhase() const { return animPhase_; }
    float tailPhase() const { return tailPhase_; }
    float slideBlend() const { return slideBlend_; }
    float slideElapsed() const { return slideElapsed_; }

    // Estado vertical de sustentacao (Fase 3.3)
    const SurfaceContact& surfaceContact() const { return surfaceContact_; }
    std::uint64_t supportSurfaceId() const { return surfaceContact_.surfaceId; }
    std::uint64_t previousSurfaceId() const { return surfaceContact_.previousSurfaceId; }
    SurfaceType supportSurfaceType() const { return surfaceContact_.surfaceType; }
    float supportHeight() const { return surfaceContact_.supportHeight; }
    float supportSlopeRadians() const { return surfaceContact_.slopeAngleRadians; }
    float supportSlopeDegrees() const { return surfaceContact_.slopeAngleRadians * kRadToDeg; }
    ContactType lastVerticalContact() const { return surfaceContact_.contactType; }

    AABB bounds() const;
    AABB standingBounds() const;
    ProxyEntityState proxySnapshot() const;

private:
    void beginLaneTransition(int newTargetLane);
    void updateLaneMovement(float dt);
    void updateVerticalPhysics(float dt);
    void updateVerticalPhysicsWithWorld(float dt, const World& world);
    void updateTimers(float dt, bool ceilingBlocked);
    void updateLongitudinalSpeed(float progressiveBaseSpeed, float onboardingSpeedScale = 1.0f);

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
    JumpOrigin jumpOrigin_;
    float launchHeight_;
    float appliedBoostImpulse_;
    float timeSinceLaunch_;
    std::uint64_t lastTrampolineId_;
    float landingImpactTimer_;

    bool ducking_;
    float duckTimer_;
    float slideBlend_;
    float slideElapsed_;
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
    int favoriteToyInventory_;
    float favoriteToyCooldownTimer_;
    float callDogCooldownTimer_;
    float captureAnimTimer_;

    float protectiveCollarTimer_;
    float superJumpTimer_;
    float superScentTimer_;
    float shieldBreakTimer_;
    float mudSlowTimer_;
    float sprinklerSlowTimer_;
    float onboardingSpeedScale_;

    float animPhase_;
    float tailPhase_;
    SurfaceContact surfaceContact_;
};

} // namespace paw
