#include "core/Progression.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace paw {

namespace {

const char* const kAchievementsHeader = "PAW_ACH_V1";

void copyStr(char* dst, std::size_t cap, const char* src) {
    if (dst == nullptr || cap == 0u) {
        return;
    }
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    std::snprintf(dst, cap, "%s", src);
}

RunMission makeMission(MissionKind kind, const char* title, const char* desc, int target) {
    RunMission m;
    m.kind = kind;
    copyStr(m.title, sizeof(m.title), title);
    copyStr(m.description, sizeof(m.description), desc);
    m.progress = 0;
    m.target = (target > 0) ? target : 1;
    m.completed = false;
    return m;
}

} // namespace

ProgressionSystem::ProgressionSystem(const std::string& filePath)
    : filePath_(filePath),
      dirty_(false),
      onboardingEscapeDone_(false),
      onboardingRescueDone_(false),
      missions_(),
      missionCount_(0),
      achievements_(),
      missionToastTimer_(0.0f) {
    missionToastText_[0] = '\0';
    initAchievementDefaults();
}

void ProgressionSystem::initAchievementDefaults() {
    struct Def {
        AchievementId id;
        const char* title;
        const char* desc;
        int target;
    };
    const Def defs[kAchievementCount] = {
        {AchievementId::FirstSteps, "Primeiros passos", "Complete 1 partida em qualquer modo.", 1},
        {AchievementId::CookieLover, "Amante de biscoitos", "Colete 50 biscoitos ou petiscos acumulados.", 50},
        {AchievementId::LimitlessMischief, "Travessura sem limites", "Destrua 10 objetos no Modo Travessura.", 10},
        {AchievementId::ComboMaster, "Combo de elite", "Alcance multiplicador 3x em uma corrida.", 3},
        {AchievementId::BestFriend, "Grande amizade", "Conclua um resgate bem-sucedido no Modo Resgate.", 1},
        {AchievementId::FamiliarVoice, "Voz familiar", "Use Chamado pelo nome [Q] 3 vezes.", 3},
        {AchievementId::Collector, "Colecao especial", "Colete 10 power-ups ou brinquedos favoritos.", 10},
        {AchievementId::MissionAccomplished, "Objetivo cumprido", "Conclua 3 missoes de partida.", 3}
    };

    for (int i = 0; i < kAchievementCount; ++i) {
        AchievementEntry& entry = achievements_[static_cast<std::size_t>(i)];
        entry.id = defs[i].id;
        copyStr(entry.title, sizeof(entry.title), defs[i].title);
        copyStr(entry.description, sizeof(entry.description), defs[i].desc);
        entry.progress = 0;
        entry.target = defs[i].target;
        entry.unlocked = false;
    }
}

bool ProgressionSystem::load() {
    initAchievementDefaults();
    onboardingEscapeDone_ = false;
    onboardingRescueDone_ = false;
    dirty_ = false;

    if (filePath_.empty()) {
        return false;
    }

    std::ifstream in(filePath_.c_str());
    if (!in.is_open()) {
        return false; // Ausencia inicial nao e erro
    }

    std::string header;
    if (!std::getline(in, header)) {
        std::fprintf(stderr, "[Progression] Aviso: arquivo '%s' vazio; usando valores padrao.\n", filePath_.c_str());
        return false;
    }
    if (!header.empty() && header[header.size() - 1u] == '\r') {
        header.erase(header.size() - 1u);
    }
    if (header != kAchievementsHeader) {
        std::fprintf(stderr, "[Progression] Aviso: cabecalho invalido em '%s'; ignorando dados corrompidos.\n", filePath_.c_str());
        return false;
    }

    int escOnb = 0;
    int resOnb = 0;
    if (!(in >> escOnb >> resOnb)) {
        std::fprintf(stderr, "[Progression] Aviso: flags corrompidas em '%s'; usando padrao.\n", filePath_.c_str());
        initAchievementDefaults();
        return false;
    }
    onboardingEscapeDone_ = (escOnb != 0);
    onboardingRescueDone_ = (resOnb != 0);

    for (int i = 0; i < kAchievementCount; ++i) {
        int idInt = -1;
        int prog = 0;
        int unl = 0;
        if (!(in >> idInt >> prog >> unl) || idInt != i || prog < 0) {
            std::fprintf(stderr, "[Progression] Aviso: registro de conquista corrompido em '%s'; restaurando padrao.\n", filePath_.c_str());
            initAchievementDefaults();
            onboardingEscapeDone_ = false;
            onboardingRescueDone_ = false;
            return false;
        }
        AchievementEntry& entry = achievements_[static_cast<std::size_t>(i)];
        entry.progress = (prog > entry.target) ? entry.target : prog;
        entry.unlocked = (unl != 0) || (entry.progress >= entry.target);
    }

    return true;
}

bool ProgressionSystem::save() {
    if (filePath_.empty()) {
        dirty_ = false;
        return false;
    }

    std::ofstream out(filePath_.c_str(), std::ios::trunc);
    if (!out.is_open()) {
        std::fprintf(stderr, "[Progression] Aviso: nao foi possivel gravar '%s'.\n", filePath_.c_str());
        return false;
    }

    out << kAchievementsHeader << "\n";
    out << (onboardingEscapeDone_ ? 1 : 0) << " " << (onboardingRescueDone_ ? 1 : 0) << "\n";
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementEntry& entry = achievements_[static_cast<std::size_t>(i)];
        out << i << " " << entry.progress << " " << (entry.unlocked ? 1 : 0) << "\n";
    }

    if (!out.good()) {
        std::fprintf(stderr, "[Progression] Aviso: falha ao gravar '%s'.\n", filePath_.c_str());
        return false;
    }

    dirty_ = false;
    return true;
}

void ProgressionSystem::startRun(GameMode mode, std::uint32_t seed) {
    missionToastTimer_ = 0.0f;
    missionToastText_[0] = '\0';
    missionCount_ = kMaxActiveMissions;

    if (mode == GameMode::Rescue) {
        const RunMission pool[5] = {
            makeMission(MissionKind::OfferTreats, "Petisco Estrategico", "Ofereca 2 petiscos [E] dentro do alcance.", 2),
            makeMission(MissionKind::CallDogByName, "Voz Familiar", "Chame pelo nome [Q] 1 vez.", 1),
            makeMission(MissionKind::UseFavoriteToy, "Brinquedo Favorito", "Use 1 brinquedo favorito [T].", 1),
            makeMission(MissionKind::TravelDistance, "Folego de Tutora", "Percorra 140m na perseguicao.", 140),
            makeMission(MissionKind::FastRescue, "Resgate Agil", "Conclua uma captura [F] em ate 45s.", 1)
        };
        const std::size_t shift = static_cast<std::size_t>(seed % 5u);
        for (int i = 0; i < kMaxActiveMissions; ++i) {
            missions_[static_cast<std::size_t>(i)] = pool[(shift + static_cast<std::size_t>(i)) % 5u];
        }
    } else {
        const RunMission pool[6] = {
            makeMission(MissionKind::CollectBiscuits, "Faro de Biscoitos", "Colete 12 biscoitos nesta corrida.", 12),
            makeMission(MissionKind::TravelDistance, "Corrida no Bairro", "Percorra 180m nesta corrida.", 180),
            makeMission(MissionKind::ActivateMischief, "Hora da Bagunca", "Ative o Modo Travessura [E] 1 vez.", 1),
            makeMission(MissionKind::ReachCombo2x, "Embalado!", "Alcance Combo 2x (5 acoes validas).", 2),
            makeMission(MissionKind::CollectPowerUp, "Bem Equipado", "Colete 1 power-up na pista.", 1),
            makeMission(MissionKind::DestroyObjects, "Travessura Total", "Destrua 3 objetos no Modo Travessura.", 3)
        };
        const std::size_t shift = static_cast<std::size_t>(seed % 6u);
        for (int i = 0; i < kMaxActiveMissions; ++i) {
            missions_[static_cast<std::size_t>(i)] = pool[(shift + static_cast<std::size_t>(i)) % 6u];
        }
    }
}

void ProgressionSystem::processEvents(const std::vector<GameplayEvent>& events, const RunProgressSummary& summary) {
    for (std::size_t e = 0; e < events.size(); ++e) {
        const GameplayEvent& ev = events[e];
        switch (ev.type) {
            case GameplayEventType::CookieCollected:
                if (addAchievementProgress(AchievementId::CookieLover, 1)) {
                    setToast("CONQUISTA", "Amante de biscoitos");
                }
                break;
            case GameplayEventType::ObjectDestroyed:
                if (addAchievementProgress(AchievementId::LimitlessMischief, 1)) {
                    setToast("CONQUISTA", "Travessura sem limites");
                }
                break;
            case GameplayEventType::PowerUpCollected:
                if (addAchievementProgress(AchievementId::Collector, 1)) {
                    setToast("CONQUISTA", "Colecao especial");
                }
                break;
            case GameplayEventType::DogCalled:
                if (addAchievementProgress(AchievementId::FamiliarVoice, 1)) {
                    setToast("CONQUISTA", "Voz familiar");
                }
                break;
            case GameplayEventType::DogCaptured:
                if (addAchievementProgress(AchievementId::BestFriend, 1)) {
                    setToast("CONQUISTA", "Grande amizade");
                }
                break;
            default:
                break;
        }
    }

    if (summary.maxComboMultiplierRun >= 3) {
        if (setAchievementProgressMax(AchievementId::ComboMaster, summary.maxComboMultiplierRun)) {
            setToast("CONQUISTA", "Combo de elite");
        }
    } else if (summary.maxComboMultiplierRun > 1) {
        setAchievementProgressMax(AchievementId::ComboMaster, summary.maxComboMultiplierRun);
    }

    for (int i = 0; i < missionCount_; ++i) {
        RunMission& m = missions_[static_cast<std::size_t>(i)];
        if (m.completed) {
            continue;
        }
        switch (m.kind) {
            case MissionKind::CollectBiscuits:
                m.progress = summary.totalBiscuitsRun;
                break;
            case MissionKind::TravelDistance:
                m.progress = summary.distanceMetersRun;
                break;
            case MissionKind::ActivateMischief:
                m.progress = (summary.destroyedObjectsRun > 0 || m.progress > 0) ? 1 : 0;
                for (std::size_t e = 0; e < events.size(); ++e) {
                    if (events[e].type == GameplayEventType::MischiefActivated) {
                        m.progress = 1;
                    }
                }
                break;
            case MissionKind::ReachCombo2x:
                m.progress = summary.maxComboMultiplierRun;
                break;
            case MissionKind::CollectPowerUp:
                m.progress = summary.powerUpsCollectedRun;
                break;
            case MissionKind::DestroyObjects:
                m.progress = summary.destroyedObjectsRun;
                break;
            case MissionKind::OfferTreats:
                m.progress = summary.treatsUsedRun;
                break;
            case MissionKind::CallDogByName:
                m.progress = summary.dogCallsRun;
                break;
            case MissionKind::UseFavoriteToy:
                m.progress = summary.favoriteToysUsedRun;
                break;
            case MissionKind::FastRescue:
                m.progress = (summary.wonRescue && summary.elapsedSeconds <= 45.0f) ? 1 : 0;
                break;
            default:
                break;
        }

        if (m.progress >= m.target) {
            m.progress = m.target;
            m.completed = true;
            setToast("MISSAO CONCLUIDA", m.title);
            if (addAchievementProgress(AchievementId::MissionAccomplished, 1)) {
                setToast("CONQUISTA", "Objetivo cumprido");
            }
        }
    }
}

void ProgressionSystem::finalizeRun(const RunProgressSummary& summary) {
    if (!summary.runEnded) {
        return;
    }
    if (addAchievementProgress(AchievementId::FirstSteps, 1)) {
        setToast("CONQUISTA", "Primeiros passos");
    }
    if (summary.wonRescue) {
        if (addAchievementProgress(AchievementId::BestFriend, 1)) {
            setToast("CONQUISTA", "Grande amizade");
        }
    }
    for (int i = 0; i < missionCount_; ++i) {
        RunMission& m = missions_[static_cast<std::size_t>(i)];
        if (!m.completed && m.kind == MissionKind::FastRescue &&
            summary.wonRescue && summary.elapsedSeconds <= 45.0f) {
            m.progress = m.target;
            m.completed = true;
            addAchievementProgress(AchievementId::MissionAccomplished, 1);
        }
    }
    if (dirty_) {
        save();
    }
}

bool ProgressionSystem::hasCompletedOnboarding(GameMode mode) const {
    return (mode == GameMode::Rescue) ? onboardingRescueDone_ : onboardingEscapeDone_;
}

void ProgressionSystem::markOnboardingCompleted(GameMode mode) {
    if (mode == GameMode::Rescue) {
        if (!onboardingRescueDone_) {
            onboardingRescueDone_ = true;
            dirty_ = true;
        }
    } else {
        if (!onboardingEscapeDone_) {
            onboardingEscapeDone_ = true;
            dirty_ = true;
        }
    }
}

void ProgressionSystem::resetOnboardingCompleted() {
    onboardingEscapeDone_ = false;
    onboardingRescueDone_ = false;
    dirty_ = true;
}

int ProgressionSystem::completedMissionsInRun() const {
    int count = 0;
    for (int i = 0; i < missionCount_; ++i) {
        if (missions_[static_cast<std::size_t>(i)].completed) {
            ++count;
        }
    }
    return count;
}

int ProgressionSystem::unlockedAchievementCount() const {
    int count = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        if (achievements_[static_cast<std::size_t>(i)].unlocked) {
            ++count;
        }
    }
    return count;
}

void ProgressionSystem::updateToastTimer(float dt) {
    if (dt <= 0.0f || missionToastTimer_ <= 0.0f) {
        return;
    }
    missionToastTimer_ -= dt;
    if (missionToastTimer_ <= 0.0f) {
        missionToastTimer_ = 0.0f;
        missionToastText_[0] = '\0';
    }
}

bool ProgressionSystem::addAchievementProgress(AchievementId id, int delta) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= kAchievementCount || delta <= 0) {
        return false;
    }
    AchievementEntry& entry = achievements_[static_cast<std::size_t>(idx)];
    const bool wasUnlocked = entry.unlocked;
    const int next = entry.progress + delta;
    entry.progress = (next > entry.target) ? entry.target : next;
    if (entry.progress >= entry.target) {
        entry.unlocked = true;
    }
    dirty_ = true;
    return !wasUnlocked && entry.unlocked;
}

bool ProgressionSystem::setAchievementProgressMax(AchievementId id, int value) {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= kAchievementCount || value <= 0) {
        return false;
    }
    AchievementEntry& entry = achievements_[static_cast<std::size_t>(idx)];
    if (value <= entry.progress) {
        return false;
    }
    const bool wasUnlocked = entry.unlocked;
    entry.progress = (value > entry.target) ? entry.target : value;
    if (entry.progress >= entry.target) {
        entry.unlocked = true;
    }
    dirty_ = true;
    return !wasUnlocked && entry.unlocked;
}

void ProgressionSystem::setToast(const char* prefix, const char* title) {
    std::snprintf(missionToastText_, sizeof(missionToastText_), "%s: %s!", prefix, title);
    missionToastTimer_ = 2.4f;
}

} // namespace paw

