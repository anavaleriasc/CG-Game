#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "math/MathTypes.h"

namespace paw {

// Identificador estavel de avatar da tutora (estritamente cosmetico;
// fisica, AABB e IA permanecem em CharacterProfile / OwnerAI).
enum class OwnerAvatar : int {
    Clara = 0,
    Maya = 1,
    Sofia = 2,
    Lia = 3
};

// Variacao de penteado do proxy 3D da tutora (ZERO dependencias de OpenGL).
enum class OwnerHairStyle : int {
    HighBun = 0,
    Ponytail = 1,
    ShortBob = 2,
    CurlyAfro = 3
};

struct OwnerAppearance {
    OwnerAvatar avatar;
    std::string id;
    std::string displayName;
    std::string styleTag;
    std::string description;
    bool available;

    OwnerHairStyle hairStyle;
    Vec3 skinColor;
    Vec3 hairColor;
    Vec3 topColor;
    Vec3 pantsColor;
    Vec3 shoeColor;

    OwnerAppearance()
        : avatar(OwnerAvatar::Clara),
          id("clara"),
          displayName("Clara"),
          styleTag("Sueter Coral"),
          description("Atenta e esportiva, sempre pronta para a corrida."),
          available(true),
          hairStyle(OwnerHairStyle::HighBun),
          skinColor(0.96f, 0.80f, 0.68f),
          hairColor(0.30f, 0.18f, 0.12f),
          topColor(0.90f, 0.46f, 0.38f),
          pantsColor(0.24f, 0.38f, 0.62f),
          shoeColor(0.95f, 0.94f, 0.90f) {}
};

// Catalogo extensivel de avatares da tutora compartilhado entre Modo Fuga e Modo Resgate.
class OwnerCatalog {
public:
    OwnerCatalog();

    static OwnerCatalog createDefault();

    static OwnerAppearance makeClaraAppearance();
    static OwnerAppearance makeMayaAppearance();
    static OwnerAppearance makeSofiaAppearance();
    static OwnerAppearance makeLiaAppearance();

    bool registerOwner(const OwnerAppearance& appearance);
    bool setAvailable(OwnerAvatar avatar, bool available);

    std::size_t totalCount() const { return entries_.size(); }
    std::size_t selectableCount() const;
    std::vector<const OwnerAppearance*> selectableEntries() const;

    const OwnerAppearance* findByAvatar(OwnerAvatar avatar) const;
    const OwnerAppearance* findById(const std::string& id) const;

    bool isRegistered(OwnerAvatar avatar) const;
    bool isSelectable(OwnerAvatar avatar) const;

    OwnerAvatar defaultAvatar() const;
    const OwnerAppearance& defaultAppearance() const;

    const OwnerAppearance& resolveOrDefault(OwnerAvatar avatar) const;
    OwnerAvatar cycleSelectable(OwnerAvatar current, int delta) const;
    int selectableIndexOf(OwnerAvatar avatar) const;

private:
    std::vector<OwnerAppearance> entries_;
    OwnerAppearance fallbackAppearance_;
};

} // namespace paw

