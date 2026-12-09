#include "core/DogCatalog.h"

// APRESENTACAO - Aparencia e mecanica sao independentes.
// O catalogo descreve racas e recursos visuais. Dimensoes, velocidade e capacidade
// de passar por obstaculos vem do perfil fisico, nao do modelo 3D escolhido.
namespace paw {

DogCatalog::DogCatalog()
    : entries_(), fallbackAppearance_(makePoodleAppearance()) {}

DogAppearance DogCatalog::makePoodleAppearance() {
  DogAppearance poodle;
  poodle.breed = DogBreed::Poodle;
  poodle.id = "poodle";
  poodle.displayName = "Bela";
  poodle.breedName = "Poodle";
  poodle.description = "Pelagem fofa e encaracolada, agil e brincalhona.";
  poodle.available = true;
  poodle.modelPath = "assets/models/characters/poodle/poodle_complete.obj";
  poodle.materialPath = "assets/models/characters/poodle/poodle_complete.mtl";
  poodle.texturePath = "assets/models/characters/poodle/textures/fur_primary_diffuse.bmp";
  poodle.modelScale = Vec3(1.0f, 1.0f, 1.0f);
  poodle.modelRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
  poodle.primaryColor = Vec3(0.95f, 0.90f, 0.80f);
  poodle.secondaryColor = Vec3(0.86f, 0.77f, 0.64f);
  poodle.accentColor = Vec3(0.98f, 0.95f, 0.89f);
  poodle.collarColor = Vec3(0.92f, 0.36f, 0.62f);
  return poodle;
}

DogAppearance DogCatalog::makeCorgiAppearance() {
  DogAppearance corgi;
  corgi.breed = DogBreed::Corgi;
  corgi.gender = DogGender::Male;
  corgi.id = "corgi";
  corgi.displayName = "Pipoca";
  corgi.breedName = "Corgi";
  corgi.description = "Baixinho, energetico e cheio de carisma.";
  corgi.available = true;
  corgi.modelPath = "assets/models/characters/corgi/corgi_complete.obj";
  corgi.materialPath = "assets/models/characters/corgi/corgi_complete.mtl";
  corgi.texturePath = "assets/models/characters/corgi/textures/coat_diffuse.bmp";
  corgi.modelScale = Vec3(1.0f, 1.0f, 1.0f);
  corgi.modelRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
  corgi.primaryColor = Vec3(0.88f, 0.56f, 0.24f);
  corgi.secondaryColor = Vec3(0.76f, 0.44f, 0.18f);
  corgi.accentColor = Vec3(0.97f, 0.95f, 0.90f);
  corgi.collarColor = Vec3(0.92f, 0.28f, 0.26f);
  return corgi;
}

DogAppearance DogCatalog::makeHuskyAppearance() {
  DogAppearance husky;
  husky.breed = DogBreed::Husky;
  husky.gender = DogGender::Male;
  husky.id = "husky";
  husky.displayName = "Thor";
  husky.breedName = "Husky";
  husky.description = "Corredor veloz de pelagem dupla e olhar atento.";
  husky.available = true;
  husky.modelPath = "assets/models/characters/husky/husky_complete.obj";
  husky.materialPath = "assets/models/characters/husky/husky_complete.mtl";
  husky.texturePath = "assets/models/characters/husky/textures/coat_diffuse.bmp";
  husky.modelScale = Vec3(1.0f, 1.0f, 1.0f);
  husky.modelRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
  husky.primaryColor = Vec3(0.46f, 0.50f, 0.56f);
  husky.secondaryColor = Vec3(0.28f, 0.31f, 0.36f);
  husky.accentColor = Vec3(0.95f, 0.96f, 0.98f);
  husky.collarColor = Vec3(0.22f, 0.52f, 0.96f);
  return husky;
}

DogAppearance DogCatalog::makeBeagleAppearance() {
  DogAppearance beagle;
  beagle.breed = DogBreed::Beagle;
  beagle.id = "beagle";
  beagle.displayName = "Mel";
  beagle.breedName = "Beagle";
  beagle.description = "Farejadora curiosa que adora biscoitos.";
  beagle.available = true;
  beagle.modelPath = "assets/models/characters/beagle/beagle_complete.obj";
  beagle.materialPath = "assets/models/characters/beagle/beagle_complete.mtl";
  beagle.texturePath = "assets/models/characters/beagle/textures/coat_diffuse.bmp";
  beagle.modelScale = Vec3(1.0f, 1.0f, 1.0f);
  beagle.modelRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
  beagle.primaryColor = Vec3(0.78f, 0.50f, 0.26f);
  beagle.secondaryColor = Vec3(0.26f, 0.18f, 0.14f);
  beagle.accentColor = Vec3(0.96f, 0.93f, 0.86f);
  beagle.collarColor = Vec3(0.24f, 0.80f, 0.54f);
  return beagle;
}

DogCatalog DogCatalog::createDefault() {
  DogCatalog catalog;
  catalog.registerDog(makePoodleAppearance());
  catalog.registerDog(makeCorgiAppearance());
  catalog.registerDog(makeHuskyAppearance());
  catalog.registerDog(makeBeagleAppearance());
  return catalog;
}

bool DogCatalog::registerDog(const DogAppearance &appearance) {
  if (appearance.id.empty() || appearance.displayName.empty()) {
    return false;
  }
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].breed == appearance.breed ||
        entries_[i].id == appearance.id) {
      return false;
    }
  }
  entries_.push_back(appearance);
  return true;
}

bool DogCatalog::setAvailable(DogBreed breed, bool available) {
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].breed == breed) {
      entries_[i].available = available;
      return true;
    }
  }
  return false;
}

std::size_t DogCatalog::selectableCount() const {
  std::size_t count = 0;
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].available) {
      ++count;
    }
  }
  return count;
}

std::vector<const DogAppearance *> DogCatalog::selectableEntries() const {
  std::vector<const DogAppearance *> result;
  result.reserve(entries_.size());
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].available) {
      result.push_back(&entries_[i]);
    }
  }
  return result;
}

const DogAppearance *DogCatalog::findByBreed(DogBreed breed) const {
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].breed == breed) {
      return &entries_[i];
    }
  }
  return nullptr;
}

const DogAppearance *DogCatalog::findById(const std::string &id) const {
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

bool DogCatalog::isRegistered(DogBreed breed) const {
  return findByBreed(breed) != nullptr;
}

bool DogCatalog::isSelectable(DogBreed breed) const {
  const DogAppearance *entry = findByBreed(breed);
  return (entry != nullptr) && entry->available;
}

DogBreed DogCatalog::defaultBreed() const { return defaultAppearance().breed; }

const DogAppearance &DogCatalog::defaultAppearance() const {
  const DogAppearance *poodle = findByBreed(DogBreed::Poodle);
  if (poodle != nullptr && poodle->available) {
    return *poodle;
  }
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].available) {
      return entries_[i];
    }
  }
  return fallbackAppearance_;
}

const DogAppearance &DogCatalog::resolveOrDefault(DogBreed breed) const {
  const DogAppearance *entry = findByBreed(breed);
  if (entry != nullptr && entry->available) {
    return *entry;
  }
  return defaultAppearance();
}

DogBreed DogCatalog::cycleSelectable(DogBreed current, int delta) const {
  const std::vector<const DogAppearance *> options = selectableEntries();
  if (options.empty()) {
    return defaultBreed();
  }
  if (options.size() == 1) {
    return options[0]->breed;
  }

  int currentIdx = -1;
  for (std::size_t i = 0; i < options.size(); ++i) {
    if (options[i]->breed == current) {
      currentIdx = static_cast<int>(i);
      break;
    }
  }
  if (currentIdx < 0) {
    return options[0]->breed;
  }

  const int count = static_cast<int>(options.size());
  int nextIdx = (currentIdx + delta) % count;
  if (nextIdx < 0) {
    nextIdx += count;
  }
  return options[static_cast<std::size_t>(nextIdx)]->breed;
}

int DogCatalog::selectableIndexOf(DogBreed breed) const {
  int idx = 0;
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (!entries_[i].available) {
      continue;
    }
    if (entries_[i].breed == breed) {
      return idx;
    }
    ++idx;
  }
  return -1;
}

} // namespace paw
