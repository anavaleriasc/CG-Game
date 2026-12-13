#pragma once

#include <cstdint>

#include "math/MathTypes.h"

namespace paw {
// APRESENTACAO - Painel central de balanceamento.
// Velocidades, gravidade, duracao dos poderes e limites de captura ficam aqui.
// Convencao espacial: X = faixas, Y = altura, -Z = avancar pela rua.
// A tutora atras do cachorro tem Z maior; a distancia de perseguicao e positiva.
namespace config {

// ============================================================================
// Janela e apresentacao
// ============================================================================
constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;
constexpr const char* kWindowTitle = "Pega Toto!";

// ============================================================================
// Faixas e dimensoes da pista (X lateral, Y altura, -Z avanco)
// ============================================================================
constexpr int kLaneCount = 3;
constexpr int kMinLaneIndex = -1;
constexpr int kMaxLaneIndex = 1;
constexpr float kLaneWidth = 2.2f;

constexpr float kRoadWidth = 7.2f;       // 3 faixas * 2.2m + acostamentos laterais
constexpr float kSidewalkWidth = 2.6f;   // Calcada de cada lado
constexpr float kSidewalkHeight = 0.16f;
constexpr float kGrassWidth = 16.0f;     // Gramado residencial alem da calcada
constexpr float kLaneLineWidth = 0.12f;
constexpr float kLaneDashLength = 2.2f;
constexpr float kLaneDashGap = 1.8f;

inline float laneToWorldX(int laneIndex) {
    const int clampedLane = clamp(laneIndex, kMinLaneIndex, kMaxLaneIndex);
    return static_cast<float>(clampedLane) * kLaneWidth;
}

// ============================================================================
// Segmentos do cenario, geracao procedural e reciclagem (Object Pooling)
// ============================================================================
constexpr int kSegmentCount = 10;
constexpr float kSegmentLength = 18.0f;
constexpr int kInitialRearSegments = 2;    // Cobre tutora e camera atras de Z = 0
constexpr float kRecycleBehindMargin = 8.0f;
// Garantia de horizonte minimo a frente da entidade mais avancada (4 segmentos = 72m)
constexpr float kMinForwardRunway = 72.0f;

constexpr std::uint32_t kDefaultWorldSeed = 20261208u;
constexpr float kInitialSafeDistance = 36.0f; // Primeiros 36m sem obstaculos
constexpr int kObstacleRowsPerSegment = 2;    // Fileiras a cada 9.0m (inclusive entre segmentos)
constexpr float kObstacleRowSpacing = kSegmentLength / static_cast<float>(kObstacleRowsPerSegment);
constexpr int kMaxObstaclesPerSegment = 8;
constexpr int kMaxBiscuitsPerSegment = 16;
constexpr int kMaxSurfacesPerSegment = 8;
constexpr int kMaxTrampolinesPerSegment = 4;
constexpr int kMaxPowerUpsPerSegment = 2;
constexpr int kMaxDynamicPropsPerSegment = 4;

// ============================================================================
// Estruturas verticais, rampas e plataformas elevadas (Fase 3.3)
// Dimensoes estilizadas para largura de faixa 2.20m e salto maximo ~1.86m
// ============================================================================
// Caminhao estacionado (PARKED_TRUCK): inacessivel por salto direto do chao (2.25m > 1.86m)
constexpr float kTruckWidth = 1.92f;
constexpr float kTruckLength = 8.20f;
constexpr float kTruckHeight = 2.25f;

// Van estacionada (PARKED_VAN): plataforma intermediaria (1.52m < 1.86m)
constexpr float kVanWidth = 1.86f;
constexpr float kVanLength = 5.50f;
constexpr float kVanHeight = 1.52f;

// Reboque / plataforma de carga (LOADING_TRAILER): estrutura baixa acessivel por salto
constexpr float kTrailerWidth = 1.84f;
constexpr float kTrailerLength = 5.00f;
constexpr float kTrailerHeight = 0.78f;

// Plataforma de obra (CONSTRUCTION_PLATFORM): deck intermediario de madeira/caixas
constexpr float kConstructionWidth = 1.84f;
constexpr float kConstructionLength = 5.40f;
constexpr float kConstructionHeight = 1.35f;

// Rampas de acesso (ACCESS_RAMP): inclinacao suave (<= 30 graus) e continuidade exata
constexpr float kRampWidth = 1.90f;
constexpr float kRampTruckLength = 6.00f;        // atan(2.25 / 6.00) = 20.56 deg
constexpr float kRampVanLength = 5.00f;          // atan(1.52 / 5.00) = 16.91 deg
constexpr float kRampConstructionLength = 5.00f; // atan(1.35 / 5.00) = 15.11 deg
constexpr float kRampTrailerLength = 4.50f;      // atan(0.78 / 4.50) = 9.83 deg
constexpr float kRampDeckThickness = 0.18f;

// Tolerancias fisicas de sustentacao, aterrissagem e transicao rampa->plataforma
constexpr float kPlatformSurfaceGraceHeight = 0.16f; // Margem superior do teto nao penalizavel como parede frontal
constexpr float kPlatformStepUpTolerance = 0.20f;    // Absorve emenda continua rampa->plataforma sem salto artificial
constexpr float kGroundedSnapDownTolerance = 0.16f;  // Estabilidade em transicoes planas sem sugar para o chao
constexpr float kLandingTopMargin = 0.14f;           // Margem vertical superior para aterrissagem valida
constexpr float kLandingSnapMargin = 0.05f;          // Margem inferior de contato no passo discreto
constexpr float kRampSideStepMax = 0.36f;            // Acima disso abaixo da rampa = colisao contra corpo solido da rampa
constexpr float kSurfaceSupportFootprintFactor = 0.42f; // Exige apoio real da base fisica (evita flutuar na borda)

// Altura padrao de biscoitos/petiscos acima de qualquer superficie transitavel
constexpr float kElevatedBiscuitOffsetY = 0.42f;

// Espacamentos base entre plataformas consecutivas (validados dinamicamente pela fisica de salto)
constexpr float kConsecutiveTruckGap = 3.00f;
constexpr float kConsecutiveVanGap = 2.60f;
constexpr float kMultiHeightStepGap = 2.40f;

// ============================================================================
// Trampolins, Muros Altos e Saltos Impulsionados (Fase 3.4)
// Validados para g = -28.0 m/s^2 e salto convencional v0 = 10.2 m/s (pico ~1.77m discreto / 1.86m continuo)
// ============================================================================
constexpr float kTrampolineWidth = 1.90f;               // Compativel com faixa de 2.20m
constexpr float kTrampolineLength = 1.80f;              // Comprimento da superficie elastica ativa
constexpr float kTrampolinePadHeight = 0.24f;           // Altura da superficie ativa acima da base
constexpr float kTrampolineFrameHeight = 0.12f;         // Altura da base/pes estruturais
constexpr float kTrampolineBoostVelocity = 15.80f;      // ~1.55x o salto normal -> pico ~4.57m discreto (y0=0.24m), voo ~1.12s
constexpr float kTrampolineOwnerBoostVelocity = 15.80f; // Mesmo g=-28: garante mesma janela fisica para a Tutora
constexpr float kTrampolineActivationTopMargin = 0.20f; // Tolerancia superior para contato de corrida/aterrissagem
constexpr float kTrampolineActivationBottomMargin = 0.14f;
constexpr float kTrampolineBounceAnimDuration = 0.36f;  // Duracao da animacao de compressao e retorno (s)

// Muro alto (HIGH_WALL): supera o salto normal (~1.77m) e exige salto impulsionado ou desvio
constexpr float kHighWallWidth = 1.92f;
constexpr float kHighWallHeight = 2.60f;                // > 1.86m (salto normal) e << 4.57m (salto impulsionado)
constexpr float kHighWallThickness = 0.52f;             // Espessura solida coerente com tijolos
constexpr float kHighWallClearanceMargin = 0.12f;       // Margem minima de seguranca acima do topo do muro
constexpr float kTrampolineLandingBuffer = 1.40f;       // Espaco livre minimo apos a zona de aterrissagem
constexpr int kMinSegmentsBetweenHighWalls = 3;         // Espacamento minimo (3 segmentos = 54m) entre muros altos

// Feedback visual de aterrissagem e acompanhamento da camera em saltos impulsionados
constexpr float kLandingImpactAnimDuration = 0.30f;
constexpr float kCamBoostedAirDampUp = 3.6f;
constexpr float kCamBoostedAirDampDown = 2.6f;
constexpr float kCamBoostedOffsetY = 1.18f;
constexpr float kCamBoostedOffsetZ = 1.95f;
constexpr float kCamBoostedLookYBonus = 0.78f;

// ============================================================================
// Velocidades, movimentacao e progressao — Modo Fuga (Player = Cachorro)
// (PRESERVADOS sem alteracoes arbitrarias para manter o MVP validado)
// ============================================================================
constexpr float kPlayerInitialSpeed = 8.0f;      // Velocidade base inicial (m/s)
constexpr float kPlayerMaxBaseSpeed = 16.0f;     // Velocidade maxima normal (m/s)
constexpr float kMaxDifficultyDistance = 600.0f; // Distancia (m) ate atingir dificuldade 1.0

// Transicao lateral interpolada (~0.22s por mudanca de faixa)
constexpr float kLaneSwitchDuration = 0.22f;
constexpr float kLaneSwitchSpeed = kLaneWidth / kLaneSwitchDuration; // 10.0 m/s
constexpr float kPlayerMaxLeanDegrees = 16.0f;

// ============================================================================
// Salto, gravidade e agachamento — Cachorro (Modo Fuga)
// ============================================================================
constexpr float kGravity = -28.0f;
constexpr float kJumpInitialVelocity = 10.2f;  // Altura max ~1.86m, voo ~0.73s
constexpr float kFastFallGravityScale = 2.2f;
constexpr float kDuckDuration = 0.75f;

// ============================================================================
// Dimensoes fisicas dos personagens e obstaculos
// ============================================================================
// Cachorro (abstracao fisica independente de raca; padrao visual: Poodle)
constexpr float kPlayerHalfWidth = 0.30f;
constexpr float kPlayerNormalHeight = 0.65f;
constexpr float kPlayerDuckHeight = 0.32f;
constexpr float kPlayerHalfLength = 0.58f;

// Tutora (IA no Modo Fuga e controlavel no Modo Resgate)
constexpr float kOwnerHalfWidth = 0.35f;
constexpr float kOwnerHeight = 1.72f;
constexpr float kOwnerSlideHeight = 0.92f;       // > 0.82m: nao atravessa NARROW_PASSAGE; < 1.15m: atravessa OVERHEAD do Modo Resgate
constexpr float kOwnerHalfLength = 0.34f;

// Fisica da Tutora controlavel (Modo Resgate)
constexpr float kRescueOwnerInitialSpeed = 8.4f;
constexpr float kRescueOwnerMaxBaseSpeed = 14.4f;
constexpr float kOwnerPlayerLaneSwitchDuration = 0.25f;
constexpr float kOwnerPlayerLaneSwitchSpeed = kLaneWidth / kOwnerPlayerLaneSwitchDuration;
constexpr float kOwnerPlayerMaxLeanDegrees = 14.0f;
constexpr float kOwnerPlayerGravity = -28.0f;
constexpr float kOwnerPlayerJumpVelocity = 10.2f; // Altura max ~1.86m, supera LOW_JUMPABLE (0.72m)
constexpr float kOwnerPlayerSlideDuration = 0.72f;

// Dimensoes fisicas dos 4 tipos de obstaculos
constexpr float kLowObstacleHeight = 0.72f;         // Superavel com salto (~1.86m) nos dois modos
constexpr float kHighObstacleHeight = 2.15f;        // Colisao grave -> Game Over imediato
constexpr float kOverheadClearanceY = 0.46f;        // Modo Fuga: 0.32m (cachorro agachado) < 0.46m < 0.65m (em pe)
constexpr float kOverheadTopY = 1.85f;
constexpr float kRescueOverheadClearanceY = 1.15f;  // Modo Resgate: 0.92m (tutora deslizando) < 1.15m < 1.72m (em pe)
constexpr float kRescueOverheadTopY = 2.35f;
constexpr float kNarrowPassageClearanceY = 0.82f;   // 0.65m (cachorro) < 0.82m < 0.92m (tutora deslizando) < 1.72m (tutora em pe)
constexpr float kNarrowPassageTopY = 2.05f;

constexpr float kObstacleHitboxShrink = 0.08f;
constexpr float kBiscuitHalfSize = 0.28f;
constexpr float kBiscuitPickupMargin = 0.12f;

// Temporizadores independentes de colisao leve (compartilhados pelos dois modos):
// 1) Penalidade de velocidade (-40% por 1.0s)
// 2) Janela de vulnerabilidade (5.0s; 2a colisao leve dentro da janela -> Game Over)
constexpr float kCollisionSpeedReduction = 0.40f;
constexpr float kCollisionSpeedMultiplier = 1.0f - kCollisionSpeedReduction; // 0.60f
constexpr float kCollisionPenaltyDuration = 1.0f;
constexpr float kVulnerabilityDuration = 5.0f;
constexpr float kRecoveryToastDuration = 1.2f;

// ============================================================================
// Perfil fisico configuravel por personagem (evita duplicar Player / logica)
// ============================================================================
struct CharacterProfile {
    float halfWidth;
    float normalHeight;
    float duckHeight;
    float halfLength;
    float initialSpeed;
    float maxBaseSpeed;
    float laneSwitchDuration;
    float maxLeanDegrees;
    float gravity;
    float jumpInitialVelocity;
    float trampolineBoostVelocity;
    float fastFallGravityScale;
    float duckDuration;
    bool supportsMischiefMode;
};

inline CharacterProfile makeDogProfile() {
    CharacterProfile p;
    p.halfWidth = kPlayerHalfWidth;
    p.normalHeight = kPlayerNormalHeight;
    p.duckHeight = kPlayerDuckHeight;
    p.halfLength = kPlayerHalfLength;
    p.initialSpeed = kPlayerInitialSpeed;
    p.maxBaseSpeed = kPlayerMaxBaseSpeed;
    p.laneSwitchDuration = kLaneSwitchDuration;
    p.maxLeanDegrees = kPlayerMaxLeanDegrees;
    p.gravity = kGravity;
    p.jumpInitialVelocity = kJumpInitialVelocity;
    p.trampolineBoostVelocity = kTrampolineBoostVelocity;
    p.fastFallGravityScale = kFastFallGravityScale;
    p.duckDuration = kDuckDuration;
    p.supportsMischiefMode = true;
    return p;
}

inline CharacterProfile makeOwnerPlayerProfile() {
    CharacterProfile p;
    p.halfWidth = kOwnerHalfWidth;
    p.normalHeight = kOwnerHeight;
    p.duckHeight = kOwnerSlideHeight;
    p.halfLength = kOwnerHalfLength;
    p.initialSpeed = kRescueOwnerInitialSpeed;
    p.maxBaseSpeed = kRescueOwnerMaxBaseSpeed;
    p.laneSwitchDuration = kOwnerPlayerLaneSwitchDuration;
    p.maxLeanDegrees = kOwnerPlayerMaxLeanDegrees;
    p.gravity = kOwnerPlayerGravity;
    p.jumpInitialVelocity = kOwnerPlayerJumpVelocity;
    p.trampolineBoostVelocity = kTrampolineOwnerBoostVelocity;
    p.fastFallGravityScale = kFastFallGravityScale;
    p.duckDuration = kOwnerPlayerSlideDuration;
    p.supportsMischiefMode = false;
    return p;
}

// ============================================================================
// Pontuacao, Biscoitos, Modo Travessura e Recordes Independentes
// ============================================================================
constexpr int kBiscuitScorePoints = 10;         // Modo Fuga: Pontuacao = metros + 10 * biscoitos
constexpr float kEnergyInitial = 0.0f;
constexpr float kEnergyMax = 100.0f;
constexpr float kEnergyPerBiscuit = 10.0f;
constexpr float kMischiefActivationCost = 100.0f;
constexpr float kMischiefDuration = 4.0f;
constexpr float kMischiefSpeedMultiplier = 1.30f;
constexpr int kMischiefBiscuitsRequired = 10;

constexpr const char* kHighScoreFilePath = "highscore.dat";
constexpr const char* kRescueRecordFilePath = "rescue_record.dat";
constexpr const char* kAchievementsFilePath = "achievements.dat";
constexpr int kMainMenuOptionCount = 7; // Jogar, paginas internas e Sair

// ============================================================================
// Power-ups enxutos do Modo Fuga, Sistema de Combos e Efeitos Ambientais
// ============================================================================
constexpr float kProtectiveCollarDuration = 15.0f;
constexpr float kShieldClearObstaclesDuration = 5.0f; // Apos quebrar o escudo, obstaculos somem por 5s
constexpr float kShieldSmokeOpaqueDuration = 0.45f;
constexpr float kShieldSmokeScreenDuration = 1.45f;   // Fumaca na tela mascarando a remocao dos obstaculos
constexpr float kSuperJumpBootsDuration = 8.0f;
constexpr float kSuperJumpImpulseMultiplier = 1.26f; // ~1.25x do salto normal (~2.85m discreto -> supera HighWall 2.60m)
constexpr float kSuperScentDuration = 10.0f;
constexpr float kSuperScentRadius = 4.6f;
constexpr float kSuperScentPullSpeed = 12.5f;
constexpr int kMinSegmentsBetweenPowerUps = 3;       // 54m minimos entre spawns de power-up

constexpr float kComboInactivityTimeout = 8.0f;
constexpr int kComboTier2Count = 5;
constexpr int kComboTier3Count = 10;
constexpr int kComboTier4Count = 20;
constexpr float kComboBannerDuration = 1.60f;

// Interatividade ambiental, obstaculos dinamicos e limites centralizados de velocidade
constexpr int kCardboardDestroyBonus = 25;
constexpr int kTrashBinDestroyBonus = 30;
constexpr int kLeafPileDestroyBonus = 15;
constexpr float kMudSlowDuration = 0.75f;
constexpr float kMudSpeedFactor = 0.80f;             // -20% velocidade por 0.75s
constexpr float kSprinklerSlowDuration = 0.80f;
constexpr float kSprinklerSpeedFactor = 0.85f;       // -15% velocidade por 0.80s
constexpr float kMinEffectivePlayerSpeed = 4.2f;
constexpr float kMinEffectiveDogSpeed = 4.0f;
constexpr float kDynamicPropsStartDistance = 65.0f;
constexpr float kWorldEventIntervalDistance = 220.0f;
constexpr float kWorldEventDuration = 18.0f;

// Onboarding guiado com ritmo inicial mais lento
constexpr float kOnboardingSlowSpeedFactor = 0.72f;
constexpr float kOnboardingRampDuration = 2.50f;
constexpr float kOnboardingMinOwnerGap = 8.0f;
constexpr float kOnboardingMaxDogGap = 22.0f;

// ============================================================================
// Parametros da OwnerAI — Modo Fuga (PRESERVADOS da Fase 3)
// ============================================================================
constexpr float kOwnerInitialSpeed = 8.0f;
constexpr float kInitialChaseDistance = 6.5f;         // owner.z - player.z > 0
constexpr float kOwnerLaneSwitchDuration = 0.28f;     // Ligeiramente menos agil que o cachorro (0.22s)
constexpr float kOwnerLaneSwitchSpeed = kLaneWidth / kOwnerLaneSwitchDuration;
constexpr float kOwnerMaxLeanDegrees = 14.0f;

// Percepcao e tomada de decisao (sem visao onisciente fora do horizonte)
constexpr float kOwnerBaseLookahead = 5.5f;
constexpr float kOwnerLookaheadTimeScale = 0.45f;     // lookahead = base + vel * scale
constexpr float kOwnerMinLookahead = 7.5f;
constexpr float kOwnerMaxLookahead = 14.0f;
constexpr float kOwnerReactionInterval = 0.08f;       // Tempo de reacao para mudancas nao-emergenciais
constexpr float kOwnerLaneCommitDuration = 0.30f;     // Histerese anti-oscilacao de faixa

// Politica de velocidade e aceleracao fisicas (sem teletransporte nem distancia fixa)
constexpr float kOwnerMaxAccel = 14.0f;               // m/s^2
constexpr float kOwnerMaxDecel = 18.0f;               // m/s^2
constexpr float kOwnerAbsoluteMaxSpeed = 20.5f;       // Limite fisico superior

constexpr float kOwnerCloseChaseDistance = 5.5f;      // Abaixo disso em corrida limpa, cachorro recupera folga
constexpr float kOwnerComfortMaxDistance = 10.5f;     // Acima disso, tutora acelera gradualmente em CHASE
constexpr float kOwnerCloseSpeedFactor = 0.96f;       // Fator sobre baseSpeed em d < 5.5m (jogador limpo)
constexpr float kOwnerComfortSpeedFactor = 0.995f;    // Fator sobre baseSpeed em [5.5m, 10.5m]
constexpr float kOwnerCatchupSlope = 0.18f;           // Bonus linear (m/s por metro acima de 10.5m)
constexpr float kOwnerMaxCatchupBonusSpeed = 4.2f;    // Bonus maximo de recuperacao de distancia

constexpr float kOwnerApproachSpeedBonus = 1.2f;      // Impulso aditivo sobre baseSpeed em APPROACH (lunge final)
constexpr float kOwnerMaxApproachClosingSpeed = 6.2f; // Taxa maxima fisica de aproximacao apos colisao leve
constexpr float kOwnerApproachTargetDistance = 2.65f; // Distancia visivel logo atras do cachorro na camera 3a pessoa (> kCaptureDistance)
constexpr float kOwnerApproachLungeDistance = 1.95f;  // Abaixo disso durante tropeco, tutora parte para captura direta
constexpr float kOwnerAvoidSpeedFactor = 0.93f;       // Perda realista de momento ao desviar lateralmente
constexpr float kOwnerRecoverSpeedScale = 0.50f;      // Desaceleracao temporaria apos colidir
constexpr float kOwnerRecoverDuration = 1.15f;        // Duracao de RECOVER (s)

// Regiao de captura da OwnerAI no Modo Fuga (longitudinal, lateral e vertical)
constexpr float kCaptureDistance = 1.35f;             // owner.z - player.z <= 1.35m
constexpr float kCaptureRearOverlapLimit = -0.85f;    // owner.z - player.z >= -0.85m
constexpr float kCaptureLateralTolerance = 0.72f;     // < metade da faixa (1.1m): sem captura entre faixas
constexpr float kCaptureHeightTolerance = 0.95f;      // Sem captura com separacao vertical suficiente
constexpr float kDangerChaseDistance = 4.2f;          // Limiar de alerta visual de perigo no HUD

// ============================================================================
// Parametros do Modo Resgate — Petiscos, DogAI e Captura Manual (Fase 3.1 / 3.2)
// ============================================================================
constexpr float kRescueInitialDistance = 16.0f;       // Cachorro inicia 16.0m a frente da tutora (dog.z = -16.0, owner.z = 0)
constexpr float kRescueMinChaseDistance = 0.72f;      // Separacao minima: a tutora NUNCA ultrapassa o cachorro (sempre a frente)
constexpr float kRescueMaxEscapeDistance = 40.0f;     // Acima de 40m -> GameOver (DogEscaped)
constexpr float kRescueEscapeDangerDistance = 30.0f;  // Alerta visual de fuga iminente no HUD

// Sistema de petiscos armazenaveis (Modo Resgate)
constexpr int kRescueInitialTreats = 0;
constexpr int kRescueMaxTreats = 5;
constexpr float kRescueTreatRange = 20.0f;            // Alcance maximo (m) para atrair o cachorro
constexpr float kRescueTreatAttractDuration = 2.0f;   // Duracao da atracao (s)
constexpr float kRescueTreatSlowdownRatio = 0.35f;    // Reducao de 35% na velocidade do cachorro
constexpr float kRescueTreatSpeedFactor = 1.0f - kRescueTreatSlowdownRatio; // 0.65f
constexpr float kRescueTreatCooldown = 4.0f;          // Intervalo minimo entre utilizacoes (s)
constexpr float kRescueFeedbackDuration = 2.0f;       // Duracao de mensagens informativas no HUD

// Brinquedo favorito (slot dedicado, limite 2 unidades, alcance 20m, duracao 3s, -35% vel)
constexpr int kRescueMaxFavoriteToys = 2;
constexpr float kRescueToyRange = 20.0f;
constexpr float kRescueToyAttractDuration = 3.0f;
constexpr float kRescueToySlowdownRatio = 0.35f;
constexpr float kRescueToySpeedFactor = 1.0f - kRescueToySlowdownRatio; // 0.65f
constexpr float kRescueToyCooldown = 5.0f;

// Chamado pelo nome [Q] (sem consumir item, alcance 12m, cooldown 12s, hesitacao 1.0s)
constexpr float kRescueCallRange = 12.0f;
constexpr float kRescueCallCooldown = 12.0f;
constexpr float kRescueCallHesitateDuration = 1.0f;
constexpr float kRescueCallSpeedFactor = 0.72f;       // Reducao temporaria durante hesitacao (-28%)

// Parametros da DogAI (FSM de 5 estados: RUNNING, AVOIDING, ESCAPING, ATTRACTED, CAUGHT)
constexpr float kDogInitialSpeed = 8.25f;             // Margem estreita no inicio (vs 8.40 m/s): perseguicao tensa
constexpr float kDogMaxBaseSpeed = 13.95f;            // Margem equilibrada no topo (vs 14.40 m/s): petiscos fazem grande diferenca
constexpr float kDogLaneSwitchDuration = 0.20f;       // Cachorro mais agil lateralmente que a tutora (0.25s)
constexpr float kDogLaneSwitchSpeed = kLaneWidth / kDogLaneSwitchDuration;
constexpr float kDogMaxLeanDegrees = 16.0f;

constexpr float kDogBaseLookahead = 5.5f;
constexpr float kDogLookaheadTimeScale = 0.45f;
constexpr float kDogMinLookahead = 7.5f;
constexpr float kDogMaxLookahead = 13.5f;
constexpr float kDogReactionInterval = 0.10f;
constexpr float kDogLaneCommitDuration = 0.28f;

constexpr float kDogMaxAccel = 16.0f;                 // m/s^2
constexpr float kDogMaxDecel = 18.0f;                 // m/s^2
constexpr float kDogAbsoluteMaxSpeed = 18.5f;         // Teto fisico sem teletransporte

// Fuga acelerada limitada (ESCAPING) e esquiva lateral tatica
constexpr float kDogEscapeTriggerDistance = 7.2f;     // Aciona ESCAPING quando tutora entra em <= 7.2m
constexpr float kDogLateralEvadeDistance = 8.0f;      // Quando nao atraido, finta lateralmente se tutora alinhar na mesma faixa
constexpr float kDogEscapeSpeedBonus = 1.45f;         // Impulso expressivo sobre velocidade base do cachorro
constexpr float kDogEscapeDuration = 1.9f;            // Duracao maxima do surto de fuga (s)
constexpr float kDogEscapeCooldown = 7.0f;            // Recuperacao obrigatoria entre surtos (s)
constexpr float kDogAvoidSpeedFactor = 0.96f;         // Perda leve de momento em desvios laterais
constexpr float kDogCollisionSpeedScale = 0.65f;      // Penalidade fisica se a DogAI colidir
constexpr float kDogCollisionRecoverDuration = 0.85f; // Temporizador independente de recuperacao da DogAI

// Regiao de captura manual da Tutora (tecla F no Modo Resgate)
constexpr float kRescueCaptureDistance = 1.55f;       // owner.z - dog.z <= 1.55m (~1.5m)
constexpr float kRescueCaptureRearLimit = 0.0f;       // Cachorro sempre a frente da tutora (owner.z - dog.z >= 0)
constexpr float kRescueCaptureLateralTolerance = 0.78f; // < metade da faixa (1.1m): sem captura em faixas distintas
constexpr float kRescueCaptureHeightTolerance = 0.95f;  // |owner.y - dog.y| <= 0.95m
constexpr float kRescueCaptureAnimDuration = 0.30f;

// ============================================================================
// Camera tridimensional (projecao perspectiva em 3a pessoa + 2 modos debug [C])
// ============================================================================
constexpr float kCameraFovY = 52.0f;
constexpr float kCameraSpeedFovBonus = 3.5f;   // Abertura suave durante aceleracao / Modo Travessura
constexpr float kCameraFovDamp = 4.5f;
constexpr float kCameraNearPlane = 0.2f;
constexpr float kCameraFarPlane = 175.0f;
constexpr float kCameraPosDampX = 7.5f;
constexpr float kCameraPosDampY = 4.5f;   // Suavizacao vertical para evitar oscilacoes em saltos
constexpr float kCameraSupportDampY = 5.5f; // Suavizacao dedicada para subida/descida de rampas e plataformas
constexpr float kCameraPursuitDamp = 4.2f;  // Suavizacao do recuo de enquadramento quando a tutora se aproxima
constexpr float kCameraPosDampZ = 18.0f;
constexpr float kCameraTargetDamp = 10.0f;

// Recuo suave da camera no Modo Fuga durante vulnerabilidade/aproximacao para exibir a tutora
// logo atras do cachorro na base da tela sem obstruir o protagonista nem os obstaculos a frente
constexpr float kCamEscapePursuitOffsetY = 0.80f;
constexpr float kCamEscapePursuitOffsetZ = 1.25f;

// Acompanhamento vertical por sustentacao (evita camera atravessar caminhoes a 2.25m)
constexpr float kCamThirdPersonSupportYScale = 0.94f;
constexpr float kCamRescueSupportYScale = 0.94f;
constexpr float kCamSideSupportYScale = 0.72f;
constexpr float kCamHighSupportYScale = 0.55f;

// Camera principal do Modo Fuga (enquadra o cachorro ~17-19% da altura util preservando 3 faixas)
constexpr float kCamThirdPersonOffsetX = 0.0f;
constexpr float kCamThirdPersonOffsetY = 2.02f;
constexpr float kCamThirdPersonOffsetZ = 3.55f;
constexpr float kCamThirdPersonLookAheadZ = 11.5f;
constexpr float kCamThirdPersonLookY = 0.62f;
constexpr float kCamThirdPersonFollowXScale = 0.62f;
constexpr float kCamThirdPersonFollowYScale = 0.20f;
constexpr float kCamThirdPersonTargetXScale = 0.45f;
constexpr float kCamThirdPersonTargetYScale = 0.12f;

// Camera principal do Modo Resgate (atras e acima da tutora, mostrando cachorro e obstaculos a frente)
constexpr float kCamRescueOffsetX = 0.0f;
constexpr float kCamRescueOffsetY = 2.85f;
constexpr float kCamRescueOffsetZ = 4.35f;
constexpr float kCamRescueLookAheadZ = 14.2f;
constexpr float kCamRescueLookY = 1.08f;
constexpr float kCamRescueFollowXScale = 0.58f;
constexpr float kCamRescueFollowYScale = 0.18f;
constexpr float kCamRescueTargetXScale = 0.42f;
constexpr float kCamRescueTargetYScale = 0.10f;

// Camera lateral de perseguicao (permite observar simultaneamente cachorro e tutora nos dois modos)
constexpr float kCamSideOffsetX = 9.2f;
constexpr float kCamSideOffsetY = 4.4f;
constexpr float kCamSideOffsetZ = 5.0f;
constexpr float kCamSideLookOffsetZ = 1.6f;     // Modo Fuga: olha atras do cachorro (enquadra tutora)
constexpr float kCamRescueSideLookOffsetZ = -4.0f; // Modo Resgate: olha a frente da tutora (enquadra cachorro)
constexpr float kCamSideLookY = 0.90f;

// Camera longe / alta (visao panoramica das 3 faixas, obstaculos, cachorro e tutora)
constexpr float kCamHighOffsetX = 0.0f;
constexpr float kCamHighOffsetY = 9.4f;
constexpr float kCamHighOffsetZ = 13.5f;
constexpr float kCamHighLookAheadZ = 5.5f;
constexpr float kCamRescueHighLookAheadZ = 10.5f;
constexpr float kCamHighLookY = 0.55f;

// ============================================================================
// Limites temporais do game loop (passo fixo independente de FPS)
// ============================================================================
constexpr float kFixedTimeStep = 1.0f / 60.0f;
constexpr float kMaxFrameDelta = 0.05f;
constexpr int kMaxSubStepsPerFrame = 5;

// ============================================================================
// Cutscene inicial (~5.2s: passeio -> borboleta perto -> cachorro se solta -> corrida)
// ============================================================================
constexpr float kIntroPhase1WalkEnd = 1.60f;
constexpr float kIntroPhase2AttentionEnd = 2.85f;
constexpr float kIntroPhase2BreakEnd = 4.00f;
constexpr float kIntroCutsceneDuration = 5.20f;

// ============================================================================
// Iluminacao e atmosfera cozy (horizontes calibrados para visibilidade de gameplay >= 3s)
// ============================================================================
constexpr float kFogStart = 62.0f;
constexpr float kFogEnd = 148.0f;

} // namespace config
} // namespace paw
