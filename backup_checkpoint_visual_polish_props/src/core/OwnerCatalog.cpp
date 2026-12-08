#include "core/OwnerCatalog.h"

namespace paw {

OwnerCatalog::OwnerCatalog()
    : entries_(),
      fallbackAppearance_(makeClaraAppearance()) {}

OwnerAppearance OwnerCatalog::makeClaraAppearance() {
    OwnerAppearance clara;
    clara.avatar = OwnerAvatar::Clara;
    clara.id = "clara";
    clara.displayName = "Clara";
    clara.styleTag = "Sueter Coral";
    clara.description = "Atenta e esportiva, sempre pronta para a corrida.";
    clara.available = true;
    clara.hairStyle = OwnerHairStyle::HighBun;
    clara.skinColor = Vec3(0.96f, 0.80f, 0.68f);
    clara.hairColor = Vec3(0.30f, 0.18f, 0.12f);
    clara.topColor = Vec3(0.90f, 0.46f, 0.38f);
    clara.pantsColor = Vec3(0.24f, 0.38f, 0.62f);
    clara.shoeColor = Vec3(0.95f, 0.94f, 0.90f);
    return clara;
}

OwnerAppearance OwnerCatalog::makeMayaAppearance() {
    OwnerAppearance maya;
    maya.avatar = OwnerAvatar::Maya;
    maya.id = "maya";
    maya.displayName = "Maya";
    maya.styleTag = "Jaqueta Menta";
    maya.description = "Corredora agil de rabo de cavalo e passos firmes.";
    maya.available = true;
    maya.hairStyle = OwnerHairStyle::Ponytail;
    maya.skinColor = Vec3(0.76f, 0.56f, 0.42f);
    maya.hairColor = Vec3(0.12f, 0.12f, 0.15f);
    maya.topColor = Vec3(0.24f, 0.72f, 0.56f);
    maya.pantsColor = Vec3(0.22f, 0.25f, 0.30f);
    maya.shoeColor = Vec3(0.96f, 0.92f, 0.78f);
    return maya;
}

OwnerAppearance OwnerCatalog::makeSofiaAppearance() {
    OwnerAppearance sofia;
    sofia.avatar = OwnerAvatar::Sofia;
    sofia.id = "sofia";
    sofia.displayName = "Sofia";
    sofia.styleTag = "Sueter Lavanda";
    sofia.description = "Estilo leve, corte curto e olhar atento na pista.";
    sofia.available = true;
    sofia.hairStyle = OwnerHairStyle::ShortBob;
    sofia.skinColor = Vec3(0.95f, 0.82f, 0.74f);
    sofia.hairColor = Vec3(0.84f, 0.68f, 0.34f);
    sofia.topColor = Vec3(0.58f, 0.48f, 0.84f);
    sofia.pantsColor = Vec3(0.40f, 0.56f, 0.78f);
    sofia.shoeColor = Vec3(0.97f, 0.97f, 0.98f);
    return sofia;
}

OwnerAppearance OwnerCatalog::makeLiaAppearance() {
    OwnerAppearance lia;
    lia.avatar = OwnerAvatar::Lia;
    lia.id = "lia";
    lia.displayName = "Lia";
    lia.styleTag = "Moletom Mostarda";
    lia.description = "Cheia de energia e reflexos rapidos nos saltos.";
    lia.available = true;
    lia.hairStyle = OwnerHairStyle::CurlyAfro;
    lia.skinColor = Vec3(0.42f, 0.27f, 0.19f);
    lia.hairColor = Vec3(0.14f, 0.10f, 0.09f);
    lia.topColor = Vec3(0.92f, 0.72f, 0.24f);
    lia.pantsColor = Vec3(0.18f, 0.26f, 0.44f);
    lia.shoeColor = Vec3(0.92f, 0.42f, 0.36f);
    return lia;
}

OwnerCatalog OwnerCatalog::createDefault() {
    OwnerCatalog catalog;
    catalog.registerOwner(makeClaraAppearance());
    catalog.registerOwner(makeMayaAppearance());
    catalog.registerOwner(makeSofiaAppearance());
    catalog.registerOwner(makeLiaAppearance());
    return catalog;
}

bool OwnerCatalog::registerOwner(const OwnerAppearance& appearance) {
    if (appearance.id.empty() || appearance.displayName.empty()) {
        return false;
    }
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].avatar == appearance.avatar || entries_[i].id == appearance.id) {
            return false;
        }
    }
    entries_.push_back(appearance);
    return true;
}

bool OwnerCatalog::setAvailable(OwnerAvatar avatar, bool available) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].avatar == avatar) {
            entries_[i].available = available;
            return true;
        }
    }
    return false;
}

std::size_t OwnerCatalog::selectableCount() const {
    std::size_t count = 0;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].available) {
            ++count;
        }
    }
    return count;
}

std::vector<const OwnerAppearance*> OwnerCatalog::selectableEntries() const {
    std::vector<const OwnerAppearance*> result;
    result.reserve(entries_.size());
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].available) {
            result.push_back(&entries_[i]);
        }
    }
    return result;
}

const OwnerAppearance* OwnerCatalog::findByAvatar(OwnerAvatar avatar) const {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].avatar == avatar) {
            return &entries_[i];
        }
    }
    return nullptr;
}

const OwnerAppearance* OwnerCatalog::findById(const std::string& id) const {
    if (id.empty()) {
        return nullptr;
    }
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].id == id) {
            return &entries_[i];
        }
    }
    return nullptr;
}

bool OwnerCatalog::isRegistered(OwnerAvatar avatar) const {
    return findByAvatar(avatar) != nullptr;
}

bool OwnerCatalog::isSelectable(OwnerAvatar avatar) const {
    const OwnerAppearance* entry = findByAvatar(avatar);
    return (entry != nullptr) && entry->available;
}

OwnerAvatar OwnerCatalog::defaultAvatar() const {
    return defaultAppearance().avatar;
}

const OwnerAppearance& OwnerCatalog::defaultAppearance() const {
    const OwnerAppearance* clara = findByAvatar(OwnerAvatar::Clara);
    if (clara != nullptr && clara->available) {
        return *clara;
    }
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].available) {
            return entries_[i];
        }
    }
    return fallbackAppearance_;
}

const OwnerAppearance& OwnerCatalog::resolveOrDefault(OwnerAvatar avatar) const {
    const OwnerAppearance* entry = findByAvatar(avatar);
    if (entry != nullptr && entry->available) {
        return *entry;
    }
    return defaultAppearance();
}

OwnerAvatar OwnerCatalog::cycleSelectable(OwnerAvatar current, int delta) const {
    const std::vector<const OwnerAppearance*> options = selectableEntries();
    if (options.empty()) {
        return defaultAvatar();
    }
    if (options.size() == 1) {
        return options[0]->avatar;
    }

    int currentIdx = -1;
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (options[i]->avatar == current) {
            currentIdx = static_cast<int>(i);
            break;
        }
    }
    if (currentIdx < 0) {
        return options[0]->avatar;
    }

    const int count = static_cast<int>(options.size());
    int nextIdx = (currentIdx + delta) % count;
    if (nextIdx < 0) {
        nextIdx += count;
    }
    return options[static_cast<std::size_t>(nextIdx)]->avatar;
}

int OwnerCatalog::selectableIndexOf(OwnerAvatar avatar) const {
    int idx = 0;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (!entries_[i].available) {
            continue;
        }
        if (entries_[i].avatar == avatar) {
            return idx;
        }
        ++idx;
    }
    return -1;
}

} // namespace paw

