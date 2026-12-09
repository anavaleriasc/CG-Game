#pragma once

#include <array>
#include <string>
#include <vector>

#include "graphics/OpenGLPlatform.h"

#include "core/DogCatalog.h"
#include "core/OwnerCatalog.h"
#include "math/MathTypes.h"

namespace paw {

// Partes articuladas compartilhadas pelos modelos 3D das 4 racas (assets/models/characters/<raca>/parts/).
enum class DogPart : int {
    Body = 0,
    Neck = 1,
    Head = 2,
    EarLeft = 3,
    EarRight = 4,
    FrontLegLeft = 5,
    FrontLegRight = 6,
    RearLegLeft = 7,
    RearLegRight = 8,
    Tail = 9,
    Collar = 10,
    CollarTag = 11,
    Count = 12
};

using PoodlePart = DogPart;
constexpr std::size_t kDogBreedAssetCount = 4u;

// Partes articuladas compartilhadas pelos modelos 3D das 4 tutoras (assets/models/characters/owner_<id>/parts/).
enum class OwnerPart : int {
    Pelvis = 0,
    TreatBag = 1,
    Torso = 2,
    Neck = 3,
    Head = 4,
    Eyes = 5,
    Hair = 6,
    Ponytail = 7,
    UpperArmL = 8,
    ForearmL = 9,
    HandL = 10,
    UpperArmR = 11,
    ForearmR = 12,
    HandR = 13,
    ThighL = 14,
    ShinL = 15,
    FootL = 16,
    ThighR = 17,
    ShinR = 18,
    FootR = 19,
    Count = 20
};

constexpr std::size_t kOwnerAvatarAssetCount = 4u;

enum class EnvironmentTexture : int {
    Asphalt = 0,
    Sidewalk = 1,
    Grass = 2,
    Driveway = 3,
    BlobShadow = 4,
    Cloud = 5,
    Count = 6
};

// Props 3D decorativos nao-arquitetonicos curados de LowPoly_City_Props_Curated.obj
// (exclui deliberadamente lojas/edificios shop_* e skyline_*)
enum class SceneryPropKind : int {
    Bench = 0,
    MailboxTall = 1,
    MailboxPost = 2,
    StreetSign = 3,
    CafeTable = 4,
    Lawnmower = 5,
    Crate = 6,
    Barrel = 7,
    FenceWood = 8,
    FencePicket = 9,
    SkyBalloonA = 10,
    SkyBalloonB = 11,
    Count = 12
};

struct SceneryPropAsset {
    std::string name;
    GLuint displayList;
    Vec3 size;
    float recommendedScale;
    float scaledWidth;
    float scaledHeight;
    float scaledDepth;
    int triangleCount;

    SceneryPropAsset()
        : name(),
          displayList(0u),
          size(0.0f, 0.0f, 0.0f),
          recommendedScale(1.0f),
          scaledWidth(0.0f),
          scaledHeight(0.0f),
          scaledDepth(0.0f),
          triangleCount(0) {}
};

struct CharacterMaterialSubMesh {
    GLuint displayList;
    GLuint textureId;
    Vec3 diffuseColor;
    Vec3 specularColor;
    float shininess;
    bool isFur;
    bool isCollar;
    int triangleCount;

    CharacterMaterialSubMesh()
        : displayList(0u),
          textureId(0u),
          diffuseColor(0.94f, 0.90f, 0.83f),
          specularColor(0.06f, 0.06f, 0.06f),
          shininess(8.0f),
          isFur(true),
          isCollar(false),
          triangleCount(0) {}
};

struct CharacterPartAsset {
    std::string id;
    Vec3 localPivot;
    std::vector<CharacterMaterialSubMesh> subMeshes;
    int triangleCount;

    CharacterPartAsset()
        : id(),
          localPivot(0.0f, 0.0f, 0.0f),
          subMeshes(),
          triangleCount(0) {}
};

struct HouseModelAsset {
    std::string name;
    GLuint displayList;
    Vec3 size;
    float recommendedScale;
    float scaledWidth;  // Largura da fachada ao longo da rua (eixo X local -> eixo Z no mundo)
    float scaledHeight; // Altura visual final em metros logicos
    float scaledDepth;  // Profundidade perpendicular a rua (eixo Z local -> eixo X no mundo)
    int triangleCount;

    HouseModelAsset()
        : name(),
          displayList(0u),
          size(0.0f, 0.0f, 0.0f),
          recommendedScale(1.0f),
          scaledWidth(0.0f),
          scaledHeight(0.0f),
          scaledDepth(0.0f),
          triangleCount(0) {}
};

struct TreeModelAsset {
    std::string name;
    GLuint displayList;
    Vec3 size;
    float recommendedScale;
    float scaledHeight;
    float scaledRadius;
    int triangleCount;

    TreeModelAsset()
        : name(),
          displayList(0u),
          size(0.0f, 0.0f, 0.0f),
          recommendedScale(1.0f),
          scaledHeight(0.0f),
          scaledRadius(0.0f),
          triangleCount(0) {}
};

struct VehicleModelAsset {
    std::string name;
    GLuint displayList;
    Vec3 size;          // Dimensoes locais brutas do OBJ (antes de rotacao/escala)
    float localWidth;   // Largura efetiva apos alinhamento ao longo de Z
    float localHeight;  // Altura efetiva em Y
    float localLength;  // Comprimento efetivo ao longo de Z
    float yawOffsetDeg; // Rotacao Y necessaria para alinhar comprimento em -Z (cabine a frente)
    int triangleCount;

    VehicleModelAsset()
        : name(),
          displayList(0u),
          size(0.0f, 0.0f, 0.0f),
          localWidth(1.0f),
          localHeight(1.0f),
          localLength(1.0f),
          yawOffsetDeg(0.0f),
          triangleCount(0) {}
};

enum class ExpansionPropMesh : int {
    ProtectiveCollar = 0,
    SuperJumpBoots = 1,
    SuperScent = 2,
    FavoriteToy = 3,
    ButterflyWing = 4,
    CardboardBox = 5,
    InteractiveBin = 6,
    LeafPile = 7,
    MudPuddle = 8,
    WaterSprinkler = 9,
    RollingBall = 10,
    TimedGate = 11,
    Count = 12
};

struct PropModelAsset {
    std::string name;
    GLuint displayList;
    Vec3 size;
    int triangleCount;

    PropModelAsset()
        : name(),
          displayList(0u),
          size(0.0f, 0.0f, 0.0f),
          triangleCount(0) {}
};

// Gerenciador de recursos OpenGL 1.1 (Display Lists + Texturas 2D) com fallback seguro e RAII.
class AssetManager {
public:
    AssetManager();
    ~AssetManager();

    // Carrega os packs OBJ (casas, arvores e veiculos) e a textura de paleta compartilhada.
    // Em caso de arquivo ausente/corrompido, registra aviso em stderr e recorre a fallback seguro.
    bool init();

    // Libera explicitamente todas as Display Lists e texturas antes da destruicao do contexto OpenGL.
    void shutdown();

    bool hasHouseModels() const { return !houseModels_.empty(); }
    int houseModelCount() const { return static_cast<int>(houseModels_.size()); }

    bool hasTreeModels() const { return !treeModels_.empty(); }
    int treeModelCount() const { return static_cast<int>(treeModels_.size()); }

    bool hasCarModels() const { return !carModels_.empty(); }
    int carModelCount() const { return static_cast<int>(carModels_.size()); }

    bool hasVanModels() const { return !vanModels_.empty(); }
    int vanModelCount() const { return static_cast<int>(vanModels_.size()); }

    bool hasTruckModels() const { return !truckModels_.empty(); }
    int truckModelCount() const { return static_cast<int>(truckModels_.size()); }

    bool hasSceneryProp(SceneryPropKind kind) const;
    int sceneryPropCount() const;
    const SceneryPropAsset* sceneryProp(SceneryPropKind kind) const;
    void drawSceneryProp(SceneryPropKind kind) const;

    bool hasDogModel(DogBreed breed) const;
    bool hasAnyDogModel() const;
    int dogTriangleCount(DogBreed breed) const;
    Vec3 dogPartLocalPivot(DogBreed breed, DogPart part) const;
    void drawDogPart(
        DogBreed breed,
        DogPart part,
        const Vec3& furTint = Vec3(1.0f, 1.0f, 1.0f),
        bool overrideCollarColor = false,
        const Vec3& collarOverrideColor = Vec3(0.92f, 0.36f, 0.62f)
    ) const;

    bool hasPoodleModel() const { return hasDogModel(DogBreed::Poodle); }
    int poodleTriangleCount() const { return dogTriangleCount(DogBreed::Poodle); }
    Vec3 poodlePartLocalPivot(DogPart part) const { return dogPartLocalPivot(DogBreed::Poodle, part); }
    void drawPoodlePart(
        DogPart part,
        const Vec3& furTint = Vec3(1.0f, 1.0f, 1.0f),
        bool overrideCollarColor = false,
        const Vec3& collarOverrideColor = Vec3(0.92f, 0.36f, 0.62f)
    ) const {
        drawDogPart(DogBreed::Poodle, part, furTint, overrideCollarColor, collarOverrideColor);
    }

    bool hasOwnerModel(OwnerAvatar avatar) const;
    bool hasAnyOwnerModel() const;
    int ownerTriangleCount(OwnerAvatar avatar) const;
    Vec3 ownerPartLocalPivot(OwnerAvatar avatar, OwnerPart part) const;
    void drawOwnerPart(
        OwnerAvatar avatar,
        OwnerPart part,
        const Vec3& topTint = Vec3(1.0f, 1.0f, 1.0f)
    ) const;

    bool hasPaletteTexture() const { return paletteTextureId_ != 0u; }
    bool usingFallbackTexture() const { return usingFallbackTexture_; }
    GLuint environmentTextureId(EnvironmentTexture tex) const;
    bool hasEnvironmentTexture(EnvironmentTexture tex) const { return environmentTextureId(tex) != 0u; }
    int loadedTextureCount() const;
    int totalCompiledTriangles() const { return totalCompiledTriangles_; }

    const HouseModelAsset* houseModel(int variantIndex) const;
    const TreeModelAsset* treeModel(int variantIndex) const;
    const VehicleModelAsset* carModel(int variantIndex) const;
    const VehicleModelAsset* vanModel(int variantIndex) const;
    const VehicleModelAsset* truckModel(int variantIndex) const;

    void drawHouseModel(int variantIndex) const;
    void drawTreeModel(int variantIndex) const;
    void drawCarModel(int variantIndex) const;
    void drawVanModel(int variantIndex) const;
    void drawTruckModel(int variantIndex) const;

    bool hasExpansionProp(ExpansionPropMesh id) const;
    const PropModelAsset* expansionProp(ExpansionPropMesh id) const;
    bool drawExpansionProp(ExpansionPropMesh id, float targetHeight) const;

    bool hasBiscuitModel() const { return biscuitModelLoaded_; }
    void drawBiscuitModel() const;

private:
    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    struct NamedTexture {
        std::string path;
        GLuint textureId;

        NamedTexture() : path(), textureId(0u) {}
    };

    struct DogModelAsset {
        std::array<CharacterPartAsset, static_cast<std::size_t>(DogPart::Count)> parts;
        bool loaded;
        int triangleCount;

        DogModelAsset() : parts(), loaded(false), triangleCount(0) {}
    };

    struct OwnerModelAsset {
        std::array<CharacterPartAsset, static_cast<std::size_t>(OwnerPart::Count)> parts;
        bool loaded;
        int triangleCount;

        OwnerModelAsset() : parts(), loaded(false), triangleCount(0) {}
    };

    static std::string resolveRelativeAssetPath(const std::string& relativePath);
    static int breedToAssetIndex(DogBreed breed);
    static int ownerToAssetIndex(OwnerAvatar avatar);
    static GLuint compileMeshToDisplayList(const struct ObjMesh& mesh);
    static GLuint compileMeshRangeToDisplayList(
        const struct ObjMesh& mesh,
        std::size_t startVertex,
        std::size_t vertexCount
    );
    GLuint loadOrGetCharacterTexture(const std::string& relativeBmpPath);
    void drawTexturedDisplayList(GLuint displayList) const;
    void clearDogModelAssets(int breedIndex);
    void clearAllDogAssets();
    void clearOwnerModelAssets(int avatarIndex);
    void clearAllOwnerAssets();

    void loadHouseModels();
    void loadTreeModels();
    void loadVehicleModels();
    void loadSceneryProps();
    void clearSceneryProps();
    void loadDogModel(DogBreed breed);
    void loadAllDogModels();
    void loadOwnerModel(OwnerAvatar avatar);
    void loadAllOwnerModels();
    void loadEnvironmentTextures();
    void clearEnvironmentTextures();
    void loadExpansionPropModels();
    void loadBiscuitModel();
    void clearBiscuitModel();

    std::vector<HouseModelAsset> houseModels_;
    std::vector<TreeModelAsset> treeModels_;
    std::vector<VehicleModelAsset> carModels_;
    std::vector<VehicleModelAsset> vanModels_;
    std::vector<VehicleModelAsset> truckModels_;
    std::array<SceneryPropAsset, static_cast<std::size_t>(SceneryPropKind::Count)> sceneryProps_;
    std::array<DogModelAsset, kDogBreedAssetCount> dogModels_;
    std::array<OwnerModelAsset, kOwnerAvatarAssetCount> ownerModels_;
    std::array<GLuint, static_cast<std::size_t>(EnvironmentTexture::Count)> envTextures_;
    std::vector<NamedTexture> characterTextures_;
    std::vector<PropModelAsset> expansionProps_;
    CharacterPartAsset biscuitModel_;
    bool biscuitModelLoaded_;
    GLuint paletteTextureId_;
    bool usingFallbackTexture_;
    int totalCompiledTriangles_;
    bool initialized_;
};

} // namespace paw
