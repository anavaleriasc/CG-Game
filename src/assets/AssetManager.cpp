#include "assets/AssetManager.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include "assets/ImageLoader.h"
#include "assets/ObjLoader.h"

namespace paw {

namespace {

const char* const kHousePackObjRelativePath = "assets/models/LowPoly_House_20_Pack_obj.obj";
const char* const kTreePackObjRelativePath = "assets/models/LowPoly_Tree_Collection_01_obj.obj";
const char* const kCarPackObjRelativePath = "assets/models/LowPoly_Cars_01_obj.obj";
const char* const kExpansionPropsObjRelativePath = "assets/models/Gameplay_Expansion_Props.obj";
const char* const kPaletteBmpRelativePath = "assets/textures/houses/color_512x512.bmp";

const char* expansionPropObjectName(ExpansionPropMesh id) {
    switch (id) {
        case ExpansionPropMesh::ProtectiveCollar: return "protective_collar";
        case ExpansionPropMesh::SuperJumpBoots:   return "super_jump_boots";
        case ExpansionPropMesh::SuperScent:       return "super_scent";
        case ExpansionPropMesh::FavoriteToy:      return "favorite_toy";
        case ExpansionPropMesh::ButterflyWing:    return "butterfly_wing";
        case ExpansionPropMesh::CardboardBox:     return "cardboard_box";
        case ExpansionPropMesh::InteractiveBin:   return "interactive_bin";
        case ExpansionPropMesh::LeafPile:         return "leaf_pile";
        case ExpansionPropMesh::MudPuddle:        return "mud_puddle";
        case ExpansionPropMesh::WaterSprinkler:   return "water_sprinkler";
        case ExpansionPropMesh::RollingBall:      return "rolling_ball";
        case ExpansionPropMesh::TimedGate:        return "timed_gate";
        default:                                  return "";
    }
}

// Metas de escala para encaixe harmonioso das casas na calcada/gramado sem sobreposicao
constexpr float kTargetHouseMaxHeight = 6.20f;
constexpr float kTargetHouseMaxFrontage = 11.20f;
constexpr float kTargetHouseMaxDepth = 9.20f;

// Metas de escala para arvores residenciais (sem invadir calcada nem casas)
constexpr float kTargetTreeMaxHeight = 4.60f;
constexpr float kTargetTreeMaxWidth = 2.60f;
constexpr std::size_t kMaxCompiledTrees = 40u;

int wrapIndex(int variantIndex, std::size_t count) {
    const int n = static_cast<int>(count);
    int idx = variantIndex % n;
    if (idx < 0) {
        idx += n;
    }
    return idx;
}

} // namespace

AssetManager::AssetManager()
    : houseModels_(),
      treeModels_(),
      carModels_(),
      vanModels_(),
      truckModels_(),
      expansionProps_(static_cast<std::size_t>(ExpansionPropMesh::Count)),
      paletteTextureId_(0u),
      usingFallbackTexture_(false),
      totalCompiledTriangles_(0),
      initialized_(false) {}

AssetManager::~AssetManager() {
    // shutdown() deve ser invocado explicitamente antes da destruicao do contexto OpenGL.
}

std::string AssetManager::resolveRelativeAssetPath(const std::string& relativePath) {
    {
        std::ifstream direct(relativePath.c_str(), std::ios::binary);
        if (direct.is_open()) {
            return relativePath;
        }
    }
    const std::string parentPath = "../" + relativePath;
    {
        std::ifstream fromBuildDir(parentPath.c_str(), std::ios::binary);
        if (fromBuildDir.is_open()) {
            return parentPath;
        }
    }
    return relativePath;
}

GLuint AssetManager::compileMeshToDisplayList(const ObjMesh& mesh) {
    if (mesh.empty()) {
        return 0u;
    }
    const GLuint listId = glGenLists(1);
    if (listId == 0u) {
        return 0u;
    }

    glNewList(listId, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    const std::size_t vCount = mesh.vertexCount();
    for (std::size_t v = 0; v < vCount; ++v) {
        glNormal3fv(&mesh.normals[v * 3u]);
        glTexCoord2fv(&mesh.texCoords[v * 2u]);
        glVertex3fv(&mesh.positions[v * 3u]);
    }
    glEnd();
    glEndList();
    return listId;
}

bool AssetManager::init() {
    if (initialized_) {
        shutdown();
    }
    initialized_ = true;
    usingFallbackTexture_ = false;
    totalCompiledTriangles_ = 0;

    // 1. Carrega textura de paleta de cores compartilhada (casas, arvores e veiculos)
    ImageData paletteImg;
    std::string imgErr;
    const std::string resolvedBmp = resolveRelativeAssetPath(kPaletteBmpRelativePath);
    if (!loadBmp24(resolvedBmp, paletteImg, &imgErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Usando paleta procedural de fallback.\n", imgErr.c_str());
        paletteImg = createFallbackHousePalette();
        usingFallbackTexture_ = true;
    }

    if (paletteImg.valid()) {
        glGenTextures(1, &paletteTextureId_);
        if (paletteTextureId_ != 0u) {
            glBindTexture(GL_TEXTURE_2D, paletteTextureId_);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RGB,
                paletteImg.width,
                paletteImg.height,
                0,
                GL_RGB,
                GL_UNSIGNED_BYTE,
                &paletteImg.rgb[0]
            );
            glBindTexture(GL_TEXTURE_2D, 0u);
        }
    }

    // 2. Carrega cada pack OBJ de forma independente (falha em um nao impede os demais)
    loadHouseModels();
    loadTreeModels();
    loadVehicleModels();
    loadExpansionPropModels();

    return hasHouseModels() || hasTreeModels() || hasCarModels() || hasVanModels() || hasTruckModels();
}

void AssetManager::loadHouseModels() {
    ObjPack pack;
    std::string objErr;
    const std::string resolvedObj = resolveRelativeAssetPath(kHousePackObjRelativePath);
    if (!loadObjPack(resolvedObj, pack, true, &objErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Mantendo casas geometricas provisorias.\n", objErr.c_str());
        return;
    }

    houseModels_.reserve(pack.meshes.size());
    for (std::size_t i = 0; i < pack.meshes.size(); ++i) {
        const ObjMesh& mesh = pack.meshes[i];
        const Vec3 sz = mesh.size();
        if (mesh.empty() || sz.x < 0.01f || sz.y < 0.01f || sz.z < 0.01f) {
            continue;
        }

        const GLuint listId = compileMeshToDisplayList(mesh);
        if (listId == 0u) {
            continue;
        }

        float scale = kTargetHouseMaxHeight / sz.y;
        const float scaleFrontage = kTargetHouseMaxFrontage / sz.x;
        const float scaleDepth = kTargetHouseMaxDepth / sz.z;
        if (scaleFrontage < scale) scale = scaleFrontage;
        if (scaleDepth < scale) scale = scaleDepth;

        HouseModelAsset asset;
        asset.name = mesh.name;
        asset.displayList = listId;
        asset.size = sz;
        asset.recommendedScale = scale;
        asset.scaledWidth = sz.x * scale;
        asset.scaledHeight = sz.y * scale;
        asset.scaledDepth = sz.z * scale;
        asset.triangleCount = static_cast<int>(mesh.triangleCount());

        totalCompiledTriangles_ += asset.triangleCount;
        houseModels_.push_back(asset);
    }
}

void AssetManager::loadTreeModels() {
    ObjPack pack;
    std::string objErr;
    const std::string resolvedObj = resolveRelativeAssetPath(kTreePackObjRelativePath);
    if (!loadObjPack(resolvedObj, pack, true, &objErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Mantendo arvores geometricas provisorias.\n", objErr.c_str());
        return;
    }

    // Seleciona arvores 3D bem proporcionadas (descarta silhuetas achatadas ou muito largas)
    std::vector<std::size_t> candidates;
    candidates.reserve(pack.meshes.size());
    for (std::size_t i = 0; i < pack.meshes.size(); ++i) {
        const ObjMesh& mesh = pack.meshes[i];
        if (mesh.empty() || !hasValidNormalizedUVs(mesh, 0.25f)) {
            continue;
        }
        const Vec3 sz = mesh.size();
        const float minW = (sz.x < sz.z) ? sz.x : sz.z;
        const float maxW = (sz.x > sz.z) ? sz.x : sz.z;
        const std::size_t tris = mesh.triangleCount();
        if (minW < 1.25f || maxW > 6.50f || (maxW / minW) > 1.65f) {
            continue;
        }
        if (sz.y < 3.00f || sz.y > 8.80f || tris < 80u || tris > 1400u) {
            continue;
        }
        candidates.push_back(i);
    }

    if (candidates.empty()) {
        for (std::size_t i = 0; i < pack.meshes.size() && candidates.size() < kMaxCompiledTrees; ++i) {
            if (!pack.meshes[i].empty()) {
                candidates.push_back(i);
            }
        }
    }

    const std::size_t targetCount = (candidates.size() < kMaxCompiledTrees) ? candidates.size() : kMaxCompiledTrees;
    treeModels_.reserve(targetCount);
    for (std::size_t k = 0; k < targetCount; ++k) {
        // Amostragem uniforme ao longo de todo o catalogo de candidatos para maxima variedade
        const std::size_t pickIdx = (targetCount > 1u)
            ? (k * (candidates.size() - 1u)) / (targetCount - 1u)
            : 0u;
        const ObjMesh& mesh = pack.meshes[candidates[pickIdx]];
        const Vec3 sz = mesh.size();
        const GLuint listId = compileMeshToDisplayList(mesh);
        if (listId == 0u) {
            continue;
        }

        const float maxHoriz = (sz.x > sz.z) ? sz.x : sz.z;
        float scale = kTargetTreeMaxHeight / sz.y;
        const float scaleHoriz = kTargetTreeMaxWidth / maxHoriz;
        if (scaleHoriz < scale) {
            scale = scaleHoriz;
        }

        TreeModelAsset asset;
        asset.name = mesh.name;
        asset.displayList = listId;
        asset.size = sz;
        asset.recommendedScale = scale;
        asset.scaledHeight = sz.y * scale;
        asset.scaledRadius = maxHoriz * scale * 0.5f;
        asset.triangleCount = static_cast<int>(mesh.triangleCount());

        totalCompiledTriangles_ += asset.triangleCount;
        treeModels_.push_back(asset);
    }
}

void AssetManager::loadVehicleModels() {
    ObjPack pack;
    std::string objErr;
    const std::string resolvedObj = resolveRelativeAssetPath(kCarPackObjRelativePath);
    if (!loadObjPack(resolvedObj, pack, false, &objErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Mantendo veiculos geometricos provisorios.\n", objErr.c_str());
        return;
    }

    // Reconstroi veiculos multi-partes (cabine + bau + rodas) por proximidade espacial em XZ
    mergeOverlappingObjMeshes(pack, 0.35f, true);

    for (std::size_t i = 0; i < pack.meshes.size(); ++i) {
        const ObjMesh& mesh = pack.meshes[i];
        if (mesh.empty() || !hasValidNormalizedUVs(mesh, 0.25f)) {
            continue;
        }

        const Vec3 sz = mesh.size();
        const float maxHoriz = (sz.x > sz.z) ? sz.x : sz.z;
        const float minHoriz = (sz.x < sz.z) ? sz.x : sz.z;
        if (maxHoriz < 3.50f || minHoriz < 1.20f || sz.y < 1.00f) {
            continue; // Descarta rodas soltas e pecas isoladas
        }

        const bool orientedAlongX = (sz.x > sz.z * 1.15f);
        const float localLen = orientedAlongX ? sz.x : sz.z;
        const float localWid = orientedAlongX ? sz.z : sz.x;

        // Classificacao fisica por proporcoes reais do pack:
        // - Caminhoes bau de teto plano: comprimento >= 10.5m, altura >= 4.2m (Clusters 4 e 5, cabine em +X)
        // - Vans / SUVs: comprimento [4.9m..6.2m], altura [1.85m..2.40m]
        // - Carros de passeio (sedans): comprimento [4.2m..5.2m], altura [1.20m..1.80m]
        enum class VehicleBucket { None, Car, Van, Truck };
        VehicleBucket bucket = VehicleBucket::None;
        if (orientedAlongX && localLen >= 10.5f && sz.y >= 4.20f) {
            bucket = VehicleBucket::Truck;
        } else if (!orientedAlongX && localLen >= 4.90f && localLen <= 6.20f && sz.y >= 1.85f && sz.y <= 2.40f) {
            bucket = VehicleBucket::Van;
        } else if (!orientedAlongX && localLen >= 4.20f && localLen <= 5.20f && sz.y >= 1.20f && sz.y < 1.80f) {
            bucket = VehicleBucket::Car;
        }

        if (bucket == VehicleBucket::None) {
            continue;
        }

        const GLuint listId = compileMeshToDisplayList(mesh);
        if (listId == 0u) {
            continue;
        }

        VehicleModelAsset asset;
        asset.name = mesh.name;
        asset.displayList = listId;
        asset.size = sz;
        asset.localWidth = localWid;
        asset.localHeight = sz.y;
        asset.localLength = localLen;
        // Nos caminhoes bau do pack, a cabine fica em +X; +90 deg alinha +X -> -Z (frente da pista)
        asset.yawOffsetDeg = orientedAlongX ? 90.0f : 0.0f;
        asset.triangleCount = static_cast<int>(mesh.triangleCount());

        totalCompiledTriangles_ += asset.triangleCount;
        if (bucket == VehicleBucket::Truck) {
            truckModels_.push_back(asset);
        } else if (bucket == VehicleBucket::Van) {
            vanModels_.push_back(asset);
        } else {
            carModels_.push_back(asset);
        }
    }
}

void AssetManager::shutdown() {
    if (!initialized_) {
        return;
    }

    for (std::size_t i = 0; i < houseModels_.size(); ++i) {
        if (houseModels_[i].displayList != 0u) {
            glDeleteLists(houseModels_[i].displayList, 1);
            houseModels_[i].displayList = 0u;
        }
    }
    houseModels_.clear();

    for (std::size_t i = 0; i < treeModels_.size(); ++i) {
        if (treeModels_[i].displayList != 0u) {
            glDeleteLists(treeModels_[i].displayList, 1);
            treeModels_[i].displayList = 0u;
        }
    }
    treeModels_.clear();

    for (std::size_t i = 0; i < carModels_.size(); ++i) {
        if (carModels_[i].displayList != 0u) {
            glDeleteLists(carModels_[i].displayList, 1);
            carModels_[i].displayList = 0u;
        }
    }
    carModels_.clear();

    for (std::size_t i = 0; i < vanModels_.size(); ++i) {
        if (vanModels_[i].displayList != 0u) {
            glDeleteLists(vanModels_[i].displayList, 1);
            vanModels_[i].displayList = 0u;
        }
    }
    vanModels_.clear();

    for (std::size_t i = 0; i < truckModels_.size(); ++i) {
        if (truckModels_[i].displayList != 0u) {
            glDeleteLists(truckModels_[i].displayList, 1);
            truckModels_[i].displayList = 0u;
        }
    }
    truckModels_.clear();

    for (std::size_t i = 0; i < expansionProps_.size(); ++i) {
        if (expansionProps_[i].displayList != 0u) {
            glDeleteLists(expansionProps_[i].displayList, 1);
            expansionProps_[i].displayList = 0u;
        }
        expansionProps_[i].name.clear();
        expansionProps_[i].size = Vec3(0.0f, 0.0f, 0.0f);
        expansionProps_[i].triangleCount = 0;
    }

    if (paletteTextureId_ != 0u) {
        glDeleteTextures(1, &paletteTextureId_);
        paletteTextureId_ = 0u;
    }

    totalCompiledTriangles_ = 0;
    usingFallbackTexture_ = false;
    initialized_ = false;
}

const HouseModelAsset* AssetManager::houseModel(int variantIndex) const {
    if (houseModels_.empty()) {
        return nullptr;
    }
    return &houseModels_[static_cast<std::size_t>(wrapIndex(variantIndex, houseModels_.size()))];
}

const TreeModelAsset* AssetManager::treeModel(int variantIndex) const {
    if (treeModels_.empty()) {
        return nullptr;
    }
    return &treeModels_[static_cast<std::size_t>(wrapIndex(variantIndex, treeModels_.size()))];
}

const VehicleModelAsset* AssetManager::carModel(int variantIndex) const {
    if (carModels_.empty()) {
        return nullptr;
    }
    return &carModels_[static_cast<std::size_t>(wrapIndex(variantIndex, carModels_.size()))];
}

const VehicleModelAsset* AssetManager::vanModel(int variantIndex) const {
    if (vanModels_.empty()) {
        return nullptr;
    }
    return &vanModels_[static_cast<std::size_t>(wrapIndex(variantIndex, vanModels_.size()))];
}

const VehicleModelAsset* AssetManager::truckModel(int variantIndex) const {
    if (truckModels_.empty()) {
        return nullptr;
    }
    return &truckModels_[static_cast<std::size_t>(wrapIndex(variantIndex, truckModels_.size()))];
}

void AssetManager::drawTexturedDisplayList(GLuint displayList) const {
    if (displayList == 0u) {
        return;
    }

    if (paletteTextureId_ != 0u) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, paletteTextureId_);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor3f(1.0f, 1.0f, 1.0f);
    } else {
        glColor3f(0.92f, 0.86f, 0.78f);
    }

    glCallList(displayList);

    if (paletteTextureId_ != 0u) {
        glBindTexture(GL_TEXTURE_2D, 0u);
        glDisable(GL_TEXTURE_2D);
    }
}

void AssetManager::drawHouseModel(int variantIndex) const {
    const HouseModelAsset* asset = houseModel(variantIndex);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

void AssetManager::drawTreeModel(int variantIndex) const {
    const TreeModelAsset* asset = treeModel(variantIndex);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

void AssetManager::drawCarModel(int variantIndex) const {
    const VehicleModelAsset* asset = carModel(variantIndex);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

void AssetManager::drawVanModel(int variantIndex) const {
    const VehicleModelAsset* asset = vanModel(variantIndex);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

void AssetManager::drawTruckModel(int variantIndex) const {
    const VehicleModelAsset* asset = truckModel(variantIndex);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

void AssetManager::loadExpansionPropModels() {
    expansionProps_.assign(static_cast<std::size_t>(ExpansionPropMesh::Count), PropModelAsset());

    ObjPack pack;
    std::string objErr;
    const std::string resolvedObj = resolveRelativeAssetPath(kExpansionPropsObjRelativePath);
    if (!loadObjPack(resolvedObj, pack, true, &objErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Usando geometria procedural para itens/props.\n", objErr.c_str());
        return;
    }

    for (int idx = 0; idx < static_cast<int>(ExpansionPropMesh::Count); ++idx) {
        const ExpansionPropMesh propId = static_cast<ExpansionPropMesh>(idx);
        const char* targetName = expansionPropObjectName(propId);
        for (std::size_t m = 0; m < pack.meshes.size(); ++m) {
            const ObjMesh& mesh = pack.meshes[m];
            if (mesh.name == targetName && !mesh.empty()) {
                const GLuint listId = compileMeshToDisplayList(mesh);
                if (listId != 0u) {
                    PropModelAsset asset;
                    asset.name = mesh.name;
                    asset.displayList = listId;
                    asset.size = mesh.size();
                    asset.triangleCount = static_cast<int>(mesh.triangleCount());
                    expansionProps_[static_cast<std::size_t>(idx)] = asset;
                    totalCompiledTriangles_ += asset.triangleCount;
                }
                break;
            }
        }
    }
}

bool AssetManager::hasExpansionProp(ExpansionPropMesh id) const {
    return expansionProp(id) != nullptr;
}

const PropModelAsset* AssetManager::expansionProp(ExpansionPropMesh id) const {
    const int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(expansionProps_.size())) {
        return nullptr;
    }
    const PropModelAsset& asset = expansionProps_[static_cast<std::size_t>(idx)];
    return (asset.displayList != 0u) ? &asset : nullptr;
}

bool AssetManager::drawExpansionProp(ExpansionPropMesh id, float targetHeight) const {
    const PropModelAsset* asset = expansionProp(id);
    if (asset == nullptr || asset->displayList == 0u) {
        return false;
    }
    const float refY = (asset->size.y > 0.01f) ? asset->size.y : 1.0f;
    const float scale = (targetHeight > 0.01f) ? (targetHeight / refY) : 1.0f;
    glPushMatrix();
        glScalef(scale, scale, scale);
        glCallList(asset->displayList);
    glPopMatrix();
    return true;
}

} // namespace paw
