#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "math/MathTypes.h"

namespace paw {

// Identificador estavel de raca de cachorro (apenas aspecto cosmetico/visual;
// os atributos fisicos permanecem centralizados em CharacterProfile).
enum class DogBreed : int {
    Poodle = 0,
    Corgi = 1,
    Husky = 2,
    Beagle = 3
};

enum class DogGender {
    Female,
    Male
};

// Metadados puramente visuais e de assets de uma raca (ZERO dependencias de OpenGL).
// Prepara o terreno para o AssetManager carregar malhas .obj/.mtl/texturas na Fase 4.
struct DogAppearance {
    DogBreed breed;
    DogGender gender;
    std::string id;
    std::string displayName;
    std::string breedName;
    std::string description;
    bool available;

    // Referencias declarativas de assets futuros (nenhum arquivo externo carregado na Fase 3.2)
    std::string modelPath;
    std::string materialPath;
    std::string texturePath;

    // Normalizacao visual de escala e orientacao para o modelo 3D futuro
    Vec3 modelScale;
    Vec3 modelRotationDeg;

    // Paleta provisoria utilizada pelo proxy geometrico e como fallback visual seguro
    Vec3 primaryColor;
    Vec3 secondaryColor;
    Vec3 accentColor;
    Vec3 collarColor;

    DogAppearance()
        : breed(DogBreed::Poodle),
                    gender(DogGender::Female),
          id("poodle"),
          displayName("Bela"),
          breedName("Poodle"),
          description("Pelagem fofa e encaracolada, agil e brincalhona."),
          available(true),
          modelPath("assets/models/characters/poodle/poodle_complete.obj"),
          materialPath("assets/models/characters/poodle/poodle_complete.mtl"),
          texturePath("assets/models/characters/poodle/textures/fur_primary_diffuse.bmp"),
          modelScale(1.0f, 1.0f, 1.0f),
          modelRotationDeg(0.0f, 0.0f, 0.0f),
          primaryColor(0.95f, 0.90f, 0.80f),
          secondaryColor(0.86f, 0.77f, 0.64f),
          accentColor(0.98f, 0.95f, 0.89f),
          collarColor(0.92f, 0.36f, 0.62f) {}

    std::string fullLabel() const {
        return breedName.empty() ? displayName : (displayName + " (" + breedName + ")");
    }
};

// Catalogo extensivel de cachorros compartilhado entre Modo Fuga e Modo Resgate.
// A selecao e estritamente cosmetica e nao altera Player, OwnerAI, DogAI ou colisoes.
class DogCatalog {
public:
    DogCatalog();

    // Cria o catalogo canonico do jogo (Poodle, Corgi, Husky e Beagle com nomes proprios).
    static DogCatalog createDefault();

    // Constroi os metadados canonicos de cada cachorro do catalogo padrao.
    static DogAppearance makePoodleAppearance();
    static DogAppearance makeCorgiAppearance();
    static DogAppearance makeHuskyAppearance();
    static DogAppearance makeBeagleAppearance();

    // Registra uma nova raca no catalogo. Retorna false se id/nome vazios ou duplicados.
    bool registerDog(const DogAppearance& appearance);

    // Atualiza disponibilidade de selecao de uma raca ja registrada.
    bool setAvailable(DogBreed breed, bool available);

    std::size_t totalCount() const { return entries_.size(); }
    std::size_t selectableCount() const;
    std::vector<const DogAppearance*> selectableEntries() const;

    const DogAppearance* findByBreed(DogBreed breed) const;
    const DogAppearance* findById(const std::string& id) const;

    bool isRegistered(DogBreed breed) const;
    bool isSelectable(DogBreed breed) const;

    DogBreed defaultBreed() const;
    const DogAppearance& defaultAppearance() const;

    // Resolve uma raca selecionavel; qualquer ID invalido ou indisponivel recorre ao padrao.
    const DogAppearance& resolveOrDefault(DogBreed breed) const;

    // Avanca/retrocede ciclicamente somente entre opcoes disponiveis (seguro com 0 ou 1 item).
    DogBreed cycleSelectable(DogBreed current, int delta) const;

    // Indice 0-based dentro das opcoes selecionaveis, ou -1 se nao selecionavel.
    int selectableIndexOf(DogBreed breed) const;

private:
    std::vector<DogAppearance> entries_;
    DogAppearance fallbackAppearance_;
};

} // namespace paw
