#pragma once

#include <string>
#include <vector>

#include <GL/freeglut.h>

#include "math/MathTypes.h"

namespace paw {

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

    bool hasPaletteTexture() const { return paletteTextureId_ != 0u; }
    bool usingFallbackTexture() const { return usingFallbackTexture_; }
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

private:
    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    static std::string resolveRelativeAssetPath(const std::string& relativePath);
    static GLuint compileMeshToDisplayList(const struct ObjMesh& mesh);
    void drawTexturedDisplayList(GLuint displayList) const;

    void loadHouseModels();
    void loadTreeModels();
    void loadVehicleModels();
    void loadExpansionPropModels();

    std::vector<HouseModelAsset> houseModels_;
    std::vector<TreeModelAsset> treeModels_;
    std::vector<VehicleModelAsset> carModels_;
    std::vector<VehicleModelAsset> vanModels_;
    std::vector<VehicleModelAsset> truckModels_;
    std::vector<PropModelAsset> expansionProps_;
    GLuint paletteTextureId_;
    bool usingFallbackTexture_;
    int totalCompiledTriangles_;
    bool initialized_;
};

} // namespace paw
