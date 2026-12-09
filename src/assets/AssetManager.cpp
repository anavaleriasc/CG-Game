#include "assets/AssetManager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

#include "graphics/OpenGLPlatform.h"

#include "assets/ImageLoader.h"
#include "assets/ObjLoader.h"

namespace paw {

namespace {

const char* const kHousePackObjRelativePath = "assets/models/LowPoly_House_20_Pack_obj.obj";
const char* const kTreePackObjRelativePath = "assets/models/LowPoly_Tree_Collection_01_obj.obj";
const char* const kCarPackObjRelativePath = "assets/models/LowPoly_Cars_01_obj.obj";
const char* const kCuratedCityPropsObjRelativePath = "assets/models/LowPoly_City_Props_Curated.obj";
const char* const kExpansionPropsObjRelativePath = "assets/models/Gameplay_Expansion_Props.obj";
const char* const kPaletteBmpRelativePath = "assets/textures/houses/color_512x512.bmp";

struct SceneryPropSpec {
    SceneryPropKind kind;
    const char* objectName;
    float targetHeight;
};

// Apenas mobiliario urbano, jardim, cercas e baloes (nenhuma nova construcao/edificio)
const SceneryPropSpec kSceneryPropSpecs[static_cast<std::size_t>(SceneryPropKind::Count)] = {
    {SceneryPropKind::Bench,       "prop_bench",        0.92f},
    {SceneryPropKind::MailboxTall, "prop_mailbox_tall", 1.32f},
    {SceneryPropKind::MailboxPost, "prop_mailbox_post", 1.12f},
    {SceneryPropKind::StreetSign,  "prop_streetsign",   3.35f},
    {SceneryPropKind::CafeTable,   "prop_cafe_table",   1.12f},
    {SceneryPropKind::Lawnmower,   "prop_lawnmower",    0.86f},
    {SceneryPropKind::Crate,       "prop_crate",        0.68f},
    {SceneryPropKind::Barrel,      "prop_barrel",       0.84f},
    {SceneryPropKind::FenceWood,   "prop_fence_wood",   0.92f},
    {SceneryPropKind::FencePicket, "prop_fence_picket", 0.96f},
    {SceneryPropKind::SkyBalloonA, "sky_balloon_a",     8.60f},
    {SceneryPropKind::SkyBalloonB, "sky_balloon_b",     7.20f}
};

const char* const kEnvTexturePaths[static_cast<std::size_t>(EnvironmentTexture::Count)] = {
    "assets/textures/environment/asphalt_diffuse.bmp",
    "assets/textures/environment/sidewalk_diffuse.bmp",
    "assets/textures/environment/grass_diffuse.bmp",
    "assets/textures/environment/driveway_diffuse.bmp",
    "assets/textures/environment/blob_shadow_rgba.bmp",
    "assets/textures/environment/cloud_stylized_rgba.bmp"
};

struct DogPartSpec {
    DogPart part;
    const char* id;
    float localPivotX;
    float localPivotY;
    float localPivotZ;
};

struct DogBreedAssetSpec {
    DogBreed breed;
    const char* displayName;
    const char* partsDirRelativePath;
    const char* texturesDirRelativePath;
    DogPartSpec parts[static_cast<std::size_t>(DogPart::Count)];
};

// Hierarquia e pivos locais exatos em coordenadas OpenGL (+X dir, +Y cima, -Z frente)
// provenientes de assets/models/characters/<raca>/metadata.json (altura 0.6500 m)
const DogBreedAssetSpec kDogBreedAssetSpecs[kDogBreedAssetCount] = {
    {
        DogBreed::Poodle,
        "Bela (Poodle)",
        "assets/models/characters/poodle/parts/",
        "assets/models/characters/poodle/textures/",
        {
            {DogPart::Body,          "body",             0.000000f,  0.000000f,  0.000000f},
            {DogPart::Neck,          "neck",             0.000000f,  0.330945f, -0.119631f},
            {DogPart::Head,          "head",             0.000000f,  0.075766f, -0.017945f},
            {DogPart::EarLeft,       "ear_left",        -0.103680f,  0.093711f, -0.005982f},
            {DogPart::EarRight,      "ear_right",        0.103680f,  0.093711f, -0.005982f},
            {DogPart::FrontLegLeft,  "front_leg_left",  -0.063803f,  0.225271f, -0.105674f},
            {DogPart::FrontLegRight, "front_leg_right",  0.063803f,  0.225271f, -0.105674f},
            {DogPart::RearLegLeft,   "rear_leg_left",   -0.067791f,  0.229259f,  0.144554f},
            {DogPart::RearLegRight,  "rear_leg_right",   0.067791f,  0.229259f,  0.144554f},
            {DogPart::Tail,          "tail",             0.000000f,  0.307019f,  0.209354f},
            {DogPart::Collar,        "collar",           0.000000f,  0.037883f, -0.011963f},
            {DogPart::CollarTag,     "collar_tag",       0.000000f, -0.032898f, -0.072775f}
        }
    },
    {
        DogBreed::Corgi,
        "Pipoca (Corgi)",
        "assets/models/characters/corgi/parts/",
        "assets/models/characters/corgi/textures/",
        {
            {DogPart::Body,          "body",             0.000000f,  0.000000f,  0.000000f},
            {DogPart::Neck,          "neck",             0.000000f,  0.299678f, -0.162386f},
            {DogPart::Head,          "head",             0.000000f,  0.085907f, -0.017810f},
            {DogPart::EarLeft,       "ear_left",        -0.079622f,  0.115242f, -0.003143f},
            {DogPart::EarRight,      "ear_right",        0.079622f,  0.115242f, -0.003143f},
            {DogPart::FrontLegLeft,  "front_leg_left",  -0.071240f,  0.186531f, -0.136195f},
            {DogPart::FrontLegRight, "front_leg_right",  0.071240f,  0.186531f, -0.136195f},
            {DogPart::RearLegLeft,   "rear_leg_left",   -0.075431f,  0.188626f,  0.204292f},
            {DogPart::RearLegRight,  "rear_leg_right",   0.075431f,  0.188626f,  0.204292f},
            {DogPart::Tail,          "tail",             0.000000f,  0.274534f,  0.276580f},
            {DogPart::Collar,        "collar",           0.000000f,  0.041906f, -0.010477f},
            {DogPart::CollarTag,     "collar_tag",       0.000000f, -0.036391f, -0.084860f}
        }
    },
    {
        DogBreed::Husky,
        "Thor (Husky)",
        "assets/models/characters/husky/parts/",
        "assets/models/characters/husky/textures/",
        {
            {DogPart::Body,          "body",             0.000000f,  0.000000f,  0.000000f},
            {DogPart::Neck,          "neck",             0.000000f,  0.341636f, -0.132459f},
            {DogPart::Head,          "head",             0.000000f,  0.074569f, -0.016680f},
            {DogPart::EarLeft,       "ear_left",        -0.060833f,  0.115779f,  0.000000f},
            {DogPart::EarRight,      "ear_right",        0.060833f,  0.115779f,  0.000000f},
            {DogPart::FrontLegLeft,  "front_leg_left",  -0.062795f,  0.235669f, -0.115779f},
            {DogPart::FrontLegRight, "front_leg_right",  0.062795f,  0.235669f, -0.115779f},
            {DogPart::RearLegLeft,   "rear_leg_left",   -0.066720f,  0.239594f,  0.152083f},
            {DogPart::RearLegRight,  "rear_leg_right",   0.066720f,  0.239594f,  0.152083f},
            {DogPart::Tail,          "tail",             0.000000f,  0.310239f,  0.213897f},
            {DogPart::Collar,        "collar",           0.000000f,  0.039247f, -0.008831f},
            {DogPart::CollarTag,     "collar_tag",       0.000000f, -0.033482f, -0.077513f}
        }
    },
    {
        DogBreed::Beagle,
        "Mel (Beagle)",
        "assets/models/characters/beagle/parts/",
        "assets/models/characters/beagle/textures/",
        {
            {DogPart::Body,          "body",             0.000000f,  0.000000f,  0.000000f},
            {DogPart::Neck,          "neck",             0.000000f,  0.354936f, -0.139419f},
            {DogPart::Head,          "head",             0.000000f,  0.082384f, -0.016899f},
            {DogPart::EarLeft,       "ear_left",        -0.107733f,  0.107733f, -0.004225f},
            {DogPart::EarRight,      "ear_right",        0.107733f,  0.107733f, -0.004225f},
            {DogPart::FrontLegLeft,  "front_leg_left",  -0.067597f,  0.245090f, -0.121464f},
            {DogPart::FrontLegRight, "front_leg_right",  0.067597f,  0.245090f, -0.121464f},
            {DogPart::RearLegLeft,   "rear_leg_left",   -0.071822f,  0.249315f,  0.160544f},
            {DogPart::RearLegRight,  "rear_leg_right",   0.071822f,  0.249315f,  0.160544f},
            {DogPart::Tail,          "tail",             0.000000f,  0.323249f,  0.227085f},
            {DogPart::Collar,        "collar",           0.000000f,  0.038023f, -0.006337f},
            {DogPart::CollarTag,     "collar_tag",       0.000000f, -0.035396f, -0.081328f}
        }
    }
};

struct OwnerPartSpec {
    OwnerPart part;
    const char* id;
    float localPivotX;
    float localPivotY;
    float localPivotZ;
};

struct OwnerAvatarAssetSpec {
    OwnerAvatar avatar;
    const char* displayName;
    const char* partsDirRelativePath;
    const char* texturesDirRelativePath;
    OwnerPartSpec parts[static_cast<std::size_t>(OwnerPart::Count)];
};

// Hierarquia e pivos locais exatos em coordenadas OpenGL (+X dir, +Y cima, -Z frente)
// provenientes de assets/models/characters/owner_<id>/metadata.json (crânio 1.675 m / total ~1.72 m)
const OwnerAvatarAssetSpec kOwnerAvatarAssetSpecs[kOwnerAvatarAssetCount] = {
    {
        OwnerAvatar::Clara,
        "Clara (Sueter Coral)",
        "assets/models/characters/owner_clara/parts/",
        "assets/models/characters/owner_clara/textures/",
        {
            {OwnerPart::Pelvis,    "pelvis",       0.000000f,  0.790221f,  0.000000f},
            {OwnerPart::TreatBag,  "treat_bag",    0.169117f,  0.145964f, -0.022146f},
            {OwnerPart::Torso,     "torso",        0.000000f,  0.140931f,  0.000000f},
            {OwnerPart::Neck,      "neck",         0.000000f,  0.355348f, -0.004027f},
            {OwnerPart::Head,      "head",         0.000000f,  0.074492f, -0.004027f},
            {OwnerPart::Eyes,      "eyes",         0.000000f,  0.134891f, -0.107712f},
            {OwnerPart::Hair,      "hair",         0.000000f,  0.179184f,  0.018120f},
            {OwnerPart::Ponytail,  "ponytail",     0.000000f,  0.297969f,  0.094625f},
            {OwnerPart::UpperArmL, "upper_arm_l", -0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmL,  "forearm_l",   -0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandL,     "hand_l",      -0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::UpperArmR, "upper_arm_r",  0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmR,  "forearm_r",    0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandR,     "hand_r",       0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::ThighL,    "thigh_l",     -0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinL,     "shin_l",      -0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootL,     "foot_l",      -0.002013f, -0.362395f,  0.005033f},
            {OwnerPart::ThighR,    "thigh_r",      0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinR,     "shin_r",       0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootR,     "foot_r",       0.002013f, -0.362395f,  0.005033f}
        }
    },
    {
        OwnerAvatar::Maya,
        "Maya (Jaqueta Menta)",
        "assets/models/characters/owner_maya/parts/",
        "assets/models/characters/owner_maya/textures/",
        {
            {OwnerPart::Pelvis,    "pelvis",       0.000000f,  0.790221f,  0.000000f},
            {OwnerPart::TreatBag,  "treat_bag",    0.169117f,  0.145964f, -0.022146f},
            {OwnerPart::Torso,     "torso",        0.000000f,  0.140931f,  0.000000f},
            {OwnerPart::Neck,      "neck",         0.000000f,  0.355348f, -0.004027f},
            {OwnerPart::Head,      "head",         0.000000f,  0.074492f, -0.004027f},
            {OwnerPart::Eyes,      "eyes",         0.000000f,  0.134891f, -0.107712f},
            {OwnerPart::Hair,      "hair",         0.000000f,  0.179184f,  0.018120f},
            {OwnerPart::Ponytail,  "ponytail",     0.000000f,  0.251663f,  0.165091f},
            {OwnerPart::UpperArmL, "upper_arm_l", -0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmL,  "forearm_l",   -0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandL,     "hand_l",      -0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::UpperArmR, "upper_arm_r",  0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmR,  "forearm_r",    0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandR,     "hand_r",       0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::ThighL,    "thigh_l",     -0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinL,     "shin_l",      -0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootL,     "foot_l",      -0.002013f, -0.362395f,  0.005033f},
            {OwnerPart::ThighR,    "thigh_r",      0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinR,     "shin_r",       0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootR,     "foot_r",       0.002013f, -0.362395f,  0.005033f}
        }
    },
    {
        OwnerAvatar::Sofia,
        "Sofia (Sueter Lavanda)",
        "assets/models/characters/owner_sofia/parts/",
        "assets/models/characters/owner_sofia/textures/",
        {
            {OwnerPart::Pelvis,    "pelvis",       0.000000f,  0.790221f,  0.000000f},
            {OwnerPart::TreatBag,  "treat_bag",    0.169117f,  0.145964f, -0.022146f},
            {OwnerPart::Torso,     "torso",        0.000000f,  0.140931f,  0.000000f},
            {OwnerPart::Neck,      "neck",         0.000000f,  0.355348f, -0.004027f},
            {OwnerPart::Head,      "head",         0.000000f,  0.074492f, -0.004027f},
            {OwnerPart::Eyes,      "eyes",         0.000000f,  0.134891f, -0.107712f},
            {OwnerPart::Hair,      "hair",         0.000000f,  0.179184f,  0.018120f},
            {OwnerPart::Ponytail,  "ponytail",     0.000000f,  0.214417f,  0.140931f},
            {OwnerPart::UpperArmL, "upper_arm_l", -0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmL,  "forearm_l",   -0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandL,     "hand_l",      -0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::UpperArmR, "upper_arm_r",  0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmR,  "forearm_r",    0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandR,     "hand_r",       0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::ThighL,    "thigh_l",     -0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinL,     "shin_l",      -0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootL,     "foot_l",      -0.002013f, -0.362395f,  0.005033f},
            {OwnerPart::ThighR,    "thigh_r",      0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinR,     "shin_r",       0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootR,     "foot_r",       0.002013f, -0.362395f,  0.005033f}
        }
    },
    {
        OwnerAvatar::Lia,
        "Lia (Moletom Mostarda)",
        "assets/models/characters/owner_lia/parts/",
        "assets/models/characters/owner_lia/textures/",
        {
            {OwnerPart::Pelvis,    "pelvis",       0.000000f,  0.790221f,  0.000000f},
            {OwnerPart::TreatBag,  "treat_bag",    0.169117f,  0.145964f, -0.022146f},
            {OwnerPart::Torso,     "torso",        0.000000f,  0.140931f,  0.000000f},
            {OwnerPart::Neck,      "neck",         0.000000f,  0.355348f, -0.004027f},
            {OwnerPart::Head,      "head",         0.000000f,  0.074492f, -0.004027f},
            {OwnerPart::Eyes,      "eyes",         0.000000f,  0.134891f, -0.107712f},
            {OwnerPart::Hair,      "hair",         0.000000f,  0.189250f,  0.023153f},
            {OwnerPart::Ponytail,  "ponytail",     0.000000f,  0.259716f,  0.108718f},
            {OwnerPart::UpperArmL, "upper_arm_l", -0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmL,  "forearm_l",   -0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandL,     "hand_l",      -0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::UpperArmR, "upper_arm_r",  0.167104f,  0.292935f,  0.005033f},
            {OwnerPart::ForearmR,  "forearm_r",    0.103159f, -0.231698f,  0.005073f},
            {OwnerPart::HandR,     "hand_r",       0.094972f, -0.213310f,  0.004670f},
            {OwnerPart::ThighL,    "thigh_l",     -0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinL,     "shin_l",      -0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootL,     "foot_l",      -0.002013f, -0.362395f,  0.005033f},
            {OwnerPart::ThighR,    "thigh_r",      0.095632f,  0.000000f,  0.000000f},
            {OwnerPart::ShinR,     "shin_r",       0.003020f, -0.301995f, -0.005033f},
            {OwnerPart::FootR,     "foot_r",       0.002013f, -0.362395f,  0.005033f}
        }
    }
};

Vec3 linearToSrgbColor(const Vec3& lin) {
    const float invGamma = 1.0f / 2.2f;
    return Vec3(
        std::pow(clamp(lin.x, 0.0f, 1.0f), invGamma),
        std::pow(clamp(lin.y, 0.0f, 1.0f), invGamma),
        std::pow(clamp(lin.z, 0.0f, 1.0f), invGamma)
    );
}

std::string extractFileBaseName(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return (slash == std::string::npos) ? path : path.substr(slash + 1u);
}

std::string replaceExtensionWithBmp(const std::string& fileName) {
    const std::size_t dot = fileName.find_last_of('.');
    if (dot == std::string::npos) {
        return fileName + ".bmp";
    }
    return fileName.substr(0u, dot) + ".bmp";
}

const MtlMaterial* findMtlByName(const std::vector<MtlMaterial>& materials, const std::string& name) {
    for (std::size_t i = 0; i < materials.size(); ++i) {
        if (materials[i].name == name) {
            return &materials[i];
        }
    }
    return nullptr;
}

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
      sceneryProps_(),
      dogModels_(),
      ownerModels_(),
      envTextures_(),
      characterTextures_(),
      expansionProps_(static_cast<std::size_t>(ExpansionPropMesh::Count)),
      biscuitModel_(),
      biscuitModelLoaded_(false),
      paletteTextureId_(0u),
      usingFallbackTexture_(false),
      totalCompiledTriangles_(0),
      initialized_(false) {
    envTextures_.fill(0u);
}

int AssetManager::breedToAssetIndex(DogBreed breed) {
    switch (breed) {
        case DogBreed::Poodle: return 0;
        case DogBreed::Corgi:  return 1;
        case DogBreed::Husky:  return 2;
        case DogBreed::Beagle: return 3;
        default:               return -1;
    }
}

int AssetManager::ownerToAssetIndex(OwnerAvatar avatar) {
    switch (avatar) {
        case OwnerAvatar::Clara: return 0;
        case OwnerAvatar::Maya:  return 1;
        case OwnerAvatar::Sofia: return 2;
        case OwnerAvatar::Lia:   return 3;
        default:                 return -1;
    }
}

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

// APRESENTACAO - O OBJ fornece triangulos, normais e coordenadas UV.
// A display list grava comandos graficos da malha uma vez para reutiliza-los
// nos quadros seguintes. UV associa a superficie 3D aos pontos da textura 2D.
GLuint AssetManager::compileMeshRangeToDisplayList(
    const ObjMesh& mesh,
    std::size_t startVertex,
    std::size_t vertexCount
) {
    if (mesh.empty() || vertexCount == 0u || (startVertex + vertexCount) > mesh.vertexCount()) {
        return 0u;
    }
    const GLuint listId = glGenLists(1);
    if (listId == 0u) {
        return 0u;
    }

    glNewList(listId, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    const std::size_t endVertex = startVertex + vertexCount;
    for (std::size_t v = startVertex; v < endVertex; ++v) {
        glNormal3fv(&mesh.normals[v * 3u]);
        glTexCoord2fv(&mesh.texCoords[v * 2u]);
        glVertex3fv(&mesh.positions[v * 3u]);
    }
    glEnd();
    glEndList();
    return listId;
}

GLuint AssetManager::compileMeshToDisplayList(const ObjMesh& mesh) {
    return compileMeshRangeToDisplayList(mesh, 0u, mesh.vertexCount());
}

GLuint AssetManager::loadOrGetCharacterTexture(const std::string& relativeBmpPath) {
    if (relativeBmpPath.empty()) {
        return 0u;
    }
    for (std::size_t i = 0; i < characterTextures_.size(); ++i) {
        if (characterTextures_[i].path == relativeBmpPath) {
            return characterTextures_[i].textureId;
        }
    }

    ImageData img;
    std::string imgErr;
    const std::string resolved = resolveRelativeAssetPath(relativeBmpPath);
    if (!loadBmp24(resolved, img, &imgErr) || !img.valid()) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Usando cor difusa solida de fallback.\n", imgErr.c_str());
        return 0u;
    }

    GLuint texId = 0u;
    glGenTextures(1, &texId);
    if (texId == 0u) {
        return 0u;
    }

    glBindTexture(GL_TEXTURE_2D, texId);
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
        img.width,
        img.height,
        0,
        GL_RGB,
        GL_UNSIGNED_BYTE,
        &img.rgb[0]
    );
    glBindTexture(GL_TEXTURE_2D, 0u);

    NamedTexture entry;
    entry.path = relativeBmpPath;
    entry.textureId = texId;
    characterTextures_.push_back(entry);
    return texId;
}

// APRESENTACAO - Assets sao preparados com um contexto OpenGL valido.
// Carregamos modelos/texturas e preparamos recursos reutilizaveis; quando um
// asset falha, os caminhos de fallback mantem a cena desenhavel.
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

    // 2. Carrega texturas estilizadas de ambiente com mipmaps (e fallback seguro)
    loadEnvironmentTextures();

    // 3. Carrega cada pack OBJ de forma independente (falha em um nao impede os demais)
    loadHouseModels();
    loadTreeModels();
    loadVehicleModels();
    loadSceneryProps();
    loadAllDogModels();
    loadAllOwnerModels();
    loadExpansionPropModels();
    loadBiscuitModel();

    return hasHouseModels() || hasTreeModels() || hasCarModels() || hasVanModels() || hasTruckModels() || (sceneryPropCount() > 0) || hasAnyDogModel() || hasAnyOwnerModel();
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

void AssetManager::clearDogModelAssets(int breedIndex) {
    if (breedIndex < 0 || breedIndex >= static_cast<int>(dogModels_.size())) {
        return;
    }
    DogModelAsset& model = dogModels_[static_cast<std::size_t>(breedIndex)];
    for (std::size_t i = 0; i < model.parts.size(); ++i) {
        for (std::size_t j = 0; j < model.parts[i].subMeshes.size(); ++j) {
            if (model.parts[i].subMeshes[j].displayList != 0u) {
                glDeleteLists(model.parts[i].subMeshes[j].displayList, 1);
                model.parts[i].subMeshes[j].displayList = 0u;
            }
        }
        model.parts[i] = CharacterPartAsset();
    }
    model.loaded = false;
    model.triangleCount = 0;
}

void AssetManager::clearAllDogAssets() {
    for (int b = 0; b < static_cast<int>(dogModels_.size()); ++b) {
        clearDogModelAssets(b);
    }
    for (std::size_t i = 0; i < characterTextures_.size(); ++i) {
        if (characterTextures_[i].textureId != 0u) {
            glDeleteTextures(1, &characterTextures_[i].textureId);
            characterTextures_[i].textureId = 0u;
        }
    }
    characterTextures_.clear();
}

void AssetManager::loadDogModel(DogBreed breed) {
    const int breedIdx = breedToAssetIndex(breed);
    if (breedIdx < 0 || breedIdx >= static_cast<int>(kDogBreedAssetCount)) {
        return;
    }

    clearDogModelAssets(breedIdx);
    const DogBreedAssetSpec& breedSpec = kDogBreedAssetSpecs[static_cast<std::size_t>(breedIdx)];
    DogModelAsset& model = dogModels_[static_cast<std::size_t>(breedIdx)];

    int compiledTris = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(DogPart::Count); ++i) {
        const DogPartSpec& spec = breedSpec.parts[i];
        const std::string relObj = std::string(breedSpec.partsDirRelativePath) + spec.id + ".obj";
        const std::string resolvedObj = resolveRelativeAssetPath(relObj);

        ObjMesh mesh;
        std::vector<ObjMaterialGroup> groups;
        std::vector<MtlMaterial> materials;
        std::string objErr;
        if (!loadObjMeshWithMaterials(resolvedObj, mesh, groups, materials, &objErr)) {
            std::fprintf(
                stderr,
                "[AssetManager] Aviso: falha ao carregar parte '%s' de %s (%s). Usando proxy geometrico de fallback.\n",
                spec.id,
                breedSpec.displayName,
                objErr.c_str()
            );
            clearDogModelAssets(breedIdx);
            return;
        }

        CharacterPartAsset partAsset;
        partAsset.id = spec.id;
        partAsset.localPivot = Vec3(spec.localPivotX, spec.localPivotY, spec.localPivotZ);

        if (groups.empty()) {
            ObjMaterialGroup fallbackGrp;
            fallbackGrp.materialName = "Mat_Coat";
            fallbackGrp.startVertex = 0u;
            fallbackGrp.vertexCount = mesh.vertexCount();
            groups.push_back(fallbackGrp);
        }

        partAsset.subMeshes.reserve(groups.size());
        for (std::size_t g = 0; g < groups.size(); ++g) {
            const ObjMaterialGroup& grp = groups[g];
            const GLuint listId = compileMeshRangeToDisplayList(mesh, grp.startVertex, grp.vertexCount);
            if (listId == 0u) {
                std::fprintf(
                    stderr,
                    "[AssetManager] Aviso: falha ao compilar Display List para '%s' de %s (%s). Usando proxy de fallback.\n",
                    spec.id,
                    breedSpec.displayName,
                    grp.materialName.c_str()
                );
                clearDogModelAssets(breedIdx);
                return;
            }

            CharacterMaterialSubMesh sub;
            sub.displayList = listId;
            sub.triangleCount = static_cast<int>(grp.vertexCount / 3u);

            const MtlMaterial* mtl = findMtlByName(materials, grp.materialName);
            const std::string& mName = grp.materialName;
            sub.isCollar = (mName == "Mat_Collar");
            sub.isFur = (
                mName == "Mat_Coat" ||
                mName == "Mat_Fur_Primary" ||
                mName == "Mat_Fur_Secondary" ||
                mName == "Mat_Ear_Inner"
            );

            if (mtl != nullptr && !mtl->mapKd.empty()) {
                const std::string bmpFile = replaceExtensionWithBmp(extractFileBaseName(mtl->mapKd));
                const std::string bmpRel = std::string(breedSpec.texturesDirRelativePath) + bmpFile;
                sub.textureId = loadOrGetCharacterTexture(bmpRel);
            }

            // Cores difusas canonicas + resposta especular calibrada para OpenGL 1.1
            if (mName == "Mat_Coat") {
                sub.diffuseColor = (sub.textureId != 0u)
                    ? Vec3(1.0f, 1.0f, 1.0f)
                    : ((mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.92f, 0.88f, 0.82f));
                sub.specularColor = Vec3(0.05f, 0.05f, 0.05f);
                sub.shininess = 8.0f;
            } else if (mName == "Mat_Fur_Primary") {
                sub.diffuseColor = (sub.textureId != 0u) ? Vec3(1.0f, 1.0f, 1.0f) : Vec3(0.94f, 0.90f, 0.83f);
                sub.specularColor = Vec3(0.04f, 0.04f, 0.04f);
                sub.shininess = 6.0f;
            } else if (mName == "Mat_Fur_Secondary") {
                sub.diffuseColor = (sub.textureId != 0u) ? Vec3(1.0f, 1.0f, 1.0f) : Vec3(0.88f, 0.77f, 0.63f);
                sub.specularColor = Vec3(0.04f, 0.04f, 0.04f);
                sub.shininess = 6.0f;
            } else if (mName == "Mat_Ear_Inner") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.835f, 0.675f, 0.560f);
                sub.specularColor = Vec3(0.04f, 0.04f, 0.04f);
                sub.shininess = 6.0f;
            } else if (mName == "Mat_Eyes") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.032f, 0.018f, 0.014f);
                sub.specularColor = Vec3(0.85f, 0.85f, 0.85f);
                sub.shininess = 96.0f;
            } else if (mName == "Mat_Eye_Iris") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.38f, 0.78f, 0.98f);
                sub.specularColor = Vec3(0.85f, 0.90f, 0.95f);
                sub.shininess = 96.0f;
            } else if (mName == "Mat_Eye_White") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.98f, 0.98f, 0.99f);
                sub.specularColor = Vec3(0.60f, 0.60f, 0.60f);
                sub.shininess = 64.0f;
            } else if (mName == "Mat_Nose") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.068f, 0.044f, 0.036f);
                sub.specularColor = Vec3(0.65f, 0.65f, 0.65f);
                sub.shininess = 72.0f;
            } else if (mName == "Mat_Mouth") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.145f, 0.088f, 0.068f);
                sub.specularColor = Vec3(0.08f, 0.08f, 0.08f);
                sub.shininess = 12.0f;
            } else if (mName == "Mat_Collar") {
                sub.diffuseColor = (sub.textureId != 0u)
                    ? Vec3(1.0f, 1.0f, 1.0f)
                    : ((mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.92f, 0.36f, 0.62f));
                sub.specularColor = Vec3(0.30f, 0.25f, 0.25f);
                sub.shininess = 32.0f;
            } else if (mName == "Mat_Tag_Gold") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse) ? mtl->diffuse : Vec3(0.95f, 0.72f, 0.16f);
                sub.specularColor = Vec3(0.95f, 0.85f, 0.45f);
                sub.shininess = 84.0f;
            } else if (mtl != nullptr) {
                sub.diffuseColor = mtl->hasDiffuse ? mtl->diffuse : Vec3(0.94f, 0.90f, 0.83f);
                sub.specularColor = mtl->specular;
                sub.shininess = clamp(mtl->shininess * 0.128f, 2.0f, 128.0f);
            }

            partAsset.triangleCount += sub.triangleCount;
            partAsset.subMeshes.push_back(sub);
        }

        compiledTris += partAsset.triangleCount;
        model.parts[i] = partAsset;
    }

    model.loaded = true;
    model.triangleCount = compiledTris;
    totalCompiledTriangles_ += compiledTris;
}

void AssetManager::clearSceneryProps() {
    for (std::size_t i = 0; i < sceneryProps_.size(); ++i) {
        if (sceneryProps_[i].displayList != 0u) {
            glDeleteLists(sceneryProps_[i].displayList, 1);
            sceneryProps_[i].displayList = 0u;
        }
        sceneryProps_[i] = SceneryPropAsset();
    }
}

void AssetManager::loadSceneryProps() {
    clearSceneryProps();

    ObjPack pack;
    std::string objErr;
    const std::string resolvedObj = resolveRelativeAssetPath(kCuratedCityPropsObjRelativePath);
    if (!loadObjPack(resolvedObj, pack, true, &objErr)) {
        std::fprintf(stderr, "[AssetManager] Aviso: %s. Mantendo mobiliario urbano procedural.\n", objErr.c_str());
        return;
    }

    for (std::size_t s = 0; s < static_cast<std::size_t>(SceneryPropKind::Count); ++s) {
        const SceneryPropSpec& spec = kSceneryPropSpecs[s];
        const ObjMesh* matched = nullptr;
        for (std::size_t m = 0; m < pack.meshes.size(); ++m) {
            if (pack.meshes[m].name == spec.objectName && !pack.meshes[m].empty()) {
                matched = &pack.meshes[m];
                break;
            }
        }
        if (matched == nullptr) {
            continue;
        }

        const GLuint listId = compileMeshToDisplayList(*matched);
        if (listId == 0u) {
            continue;
        }

        const Vec3 sz = matched->size();
        const float scale = (sz.y > kEpsilon) ? (spec.targetHeight / sz.y) : 1.0f;

        SceneryPropAsset asset;
        asset.name = matched->name;
        asset.displayList = listId;
        asset.size = sz;
        asset.recommendedScale = scale;
        asset.scaledWidth = sz.x * scale;
        asset.scaledHeight = sz.y * scale;
        asset.scaledDepth = sz.z * scale;
        asset.triangleCount = static_cast<int>(matched->triangleCount());

        sceneryProps_[s] = asset;
        totalCompiledTriangles_ += asset.triangleCount;
    }
}

void AssetManager::loadAllDogModels() {
    clearAllDogAssets();
    loadDogModel(DogBreed::Poodle);
    loadDogModel(DogBreed::Corgi);
    loadDogModel(DogBreed::Husky);
    loadDogModel(DogBreed::Beagle);
}

void AssetManager::clearOwnerModelAssets(int avatarIndex) {
    if (avatarIndex < 0 || avatarIndex >= static_cast<int>(ownerModels_.size())) {
        return;
    }
    OwnerModelAsset& model = ownerModels_[static_cast<std::size_t>(avatarIndex)];
    for (std::size_t i = 0; i < model.parts.size(); ++i) {
        CharacterPartAsset& part = model.parts[i];
        for (std::size_t s = 0; s < part.subMeshes.size(); ++s) {
            if (part.subMeshes[s].displayList != 0u) {
                glDeleteLists(part.subMeshes[s].displayList, 1);
                part.subMeshes[s].displayList = 0u;
            }
        }
        part.subMeshes.clear();
        part.triangleCount = 0;
    }
    model.loaded = false;
    model.triangleCount = 0;
}

void AssetManager::clearAllOwnerAssets() {
    for (int a = 0; a < static_cast<int>(ownerModels_.size()); ++a) {
        clearOwnerModelAssets(a);
    }
}

void AssetManager::loadOwnerModel(OwnerAvatar avatar) {
    const int avatarIdx = ownerToAssetIndex(avatar);
    if (avatarIdx < 0 || avatarIdx >= static_cast<int>(kOwnerAvatarAssetCount)) {
        return;
    }

    clearOwnerModelAssets(avatarIdx);
    const OwnerAvatarAssetSpec& avatarSpec = kOwnerAvatarAssetSpecs[static_cast<std::size_t>(avatarIdx)];
    OwnerModelAsset& model = ownerModels_[static_cast<std::size_t>(avatarIdx)];

    int compiledTris = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(OwnerPart::Count); ++i) {
        const OwnerPartSpec& spec = avatarSpec.parts[i];
        const std::string relObj = std::string(avatarSpec.partsDirRelativePath) + spec.id + ".obj";
        const std::string resolvedObj = resolveRelativeAssetPath(relObj);

        ObjMesh mesh;
        std::vector<ObjMaterialGroup> groups;
        std::vector<MtlMaterial> materials;
        std::string objErr;
        if (!loadObjMeshWithMaterials(resolvedObj, mesh, groups, materials, &objErr)) {
            std::fprintf(
                stderr,
                "[AssetManager] Aviso: falha ao carregar parte '%s' de %s (%s). Usando proxy geometrico de fallback.\n",
                spec.id,
                avatarSpec.displayName,
                objErr.c_str()
            );
            clearOwnerModelAssets(avatarIdx);
            return;
        }

        CharacterPartAsset partAsset;
        partAsset.id = spec.id;
        partAsset.localPivot = Vec3(spec.localPivotX, spec.localPivotY, spec.localPivotZ);

        if (groups.empty()) {
            ObjMaterialGroup fallbackGrp;
            fallbackGrp.materialName = "Mat_Shirt";
            fallbackGrp.startVertex = 0u;
            fallbackGrp.vertexCount = mesh.vertexCount();
            groups.push_back(fallbackGrp);
        }

        partAsset.subMeshes.reserve(groups.size());
        for (std::size_t g = 0; g < groups.size(); ++g) {
            const ObjMaterialGroup& grp = groups[g];
            const GLuint listId = compileMeshRangeToDisplayList(mesh, grp.startVertex, grp.vertexCount);
            if (listId == 0u) {
                std::fprintf(
                    stderr,
                    "[AssetManager] Aviso: falha ao compilar Display List para '%s' de %s (%s). Usando proxy de fallback.\n",
                    spec.id,
                    avatarSpec.displayName,
                    grp.materialName.c_str()
                );
                clearOwnerModelAssets(avatarIdx);
                return;
            }

            CharacterMaterialSubMesh sub;
            sub.displayList = listId;
            sub.triangleCount = static_cast<int>(grp.vertexCount / 3u);

            const MtlMaterial* mtl = findMtlByName(materials, grp.materialName);
            const std::string& mName = grp.materialName;
            // Reaproveita isFur para sinalizar partes que aceitam tint de flash/approach (camiseta/jaqueta/moletom)
            sub.isFur = (mName == "Mat_Shirt");
            sub.isCollar = false;

            if (mtl != nullptr && !mtl->mapKd.empty()) {
                const std::string bmpFile = replaceExtensionWithBmp(extractFileBaseName(mtl->mapKd));
                const std::string bmpRel = std::string(avatarSpec.texturesDirRelativePath) + bmpFile;
                sub.textureId = loadOrGetCharacterTexture(bmpRel);
            }

            if (sub.textureId != 0u) {
                sub.diffuseColor = Vec3(1.0f, 1.0f, 1.0f);
                if (mName == "Mat_Hair" || mName == "Mat_TreatBag") {
                    sub.specularColor = Vec3(0.14f, 0.12f, 0.10f);
                    sub.shininess = 18.0f;
                } else {
                    sub.specularColor = Vec3(0.06f, 0.06f, 0.06f);
                    sub.shininess = 10.0f;
                }
            } else if (mName == "Mat_Eyes" || mName == "Mat_Eye_Pupil") {
                sub.diffuseColor = (mtl != nullptr && mtl->hasDiffuse)
                    ? linearToSrgbColor(mtl->diffuse)
                    : Vec3(0.12f, 0.06f, 0.04f);
                sub.specularColor = Vec3(0.85f, 0.85f, 0.85f);
                sub.shininess = 96.0f;
            } else if (mName == "Mat_Eye_White") {
                sub.diffuseColor = Vec3(0.985f, 0.980f, 0.968f);
                sub.specularColor = Vec3(0.55f, 0.55f, 0.55f);
                sub.shininess = 64.0f;
            } else if (mtl != nullptr && mtl->hasDiffuse) {
                sub.diffuseColor = linearToSrgbColor(mtl->diffuse);
                sub.specularColor = Vec3(0.10f, 0.10f, 0.10f);
                sub.shininess = 14.0f;
            } else {
                sub.diffuseColor = Vec3(0.90f, 0.85f, 0.80f);
                sub.specularColor = Vec3(0.08f, 0.08f, 0.08f);
                sub.shininess = 12.0f;
            }

            partAsset.triangleCount += sub.triangleCount;
            partAsset.subMeshes.push_back(sub);
        }

        compiledTris += partAsset.triangleCount;
        model.parts[i] = partAsset;
    }

    model.loaded = true;
    model.triangleCount = compiledTris;
    totalCompiledTriangles_ += compiledTris;
}

void AssetManager::loadAllOwnerModels() {
    clearAllOwnerAssets();
    loadOwnerModel(OwnerAvatar::Clara);
    loadOwnerModel(OwnerAvatar::Maya);
    loadOwnerModel(OwnerAvatar::Sofia);
    loadOwnerModel(OwnerAvatar::Lia);
}

void AssetManager::clearEnvironmentTextures() {
    for (std::size_t i = 0; i < envTextures_.size(); ++i) {
        if (envTextures_[i] != 0u) {
            glDeleteTextures(1, &envTextures_[i]);
            envTextures_[i] = 0u;
        }
    }
}

void AssetManager::loadEnvironmentTextures() {
    clearEnvironmentTextures();

    for (std::size_t i = 0; i < envTextures_.size(); ++i) {
        const EnvironmentTexture kind = static_cast<EnvironmentTexture>(i);
        const bool isRgba = (kind == EnvironmentTexture::BlobShadow || kind == EnvironmentTexture::Cloud);
        const std::string resolved = resolveRelativeAssetPath(kEnvTexturePaths[i]);

        GLuint texId = 0u;
        glGenTextures(1, &texId);
        if (texId == 0u) {
            continue;
        }

        glBindTexture(GL_TEXTURE_2D, texId);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        const GLint wrapMode = isRgba ? GL_CLAMP : GL_REPEAT;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

        if (isRgba) {
            ImageDataRgba img;
            std::string err;
            if (!loadBmp32Rgba(resolved, img, &err) || !img.valid()) {
                std::fprintf(stderr, "[AssetManager] Aviso: %s. Usando textura RGBA procedural de fallback.\n", err.c_str());
                img = (kind == EnvironmentTexture::BlobShadow)
                    ? createSoftBlobShadowTexture(128)
                    : createStylizedCloudTexture(256, 128);
            }
            gluBuild2DMipmaps(
                GL_TEXTURE_2D,
                GL_RGBA,
                img.width,
                img.height,
                GL_RGBA,
                GL_UNSIGNED_BYTE,
                &img.rgba[0]
            );
        } else {
            ImageData img;
            std::string err;
            if (!loadBmp24(resolved, img, &err) || !img.valid()) {
                std::fprintf(stderr, "[AssetManager] Aviso: %s. Usando textura de terreno procedural de fallback.\n", err.c_str());
                img = createFallbackTerrainTexture(static_cast<int>(i));
            }
            gluBuild2DMipmaps(
                GL_TEXTURE_2D,
                GL_RGB,
                img.width,
                img.height,
                GL_RGB,
                GL_UNSIGNED_BYTE,
                &img.rgb[0]
            );
        }

        glBindTexture(GL_TEXTURE_2D, 0u);
        envTextures_[i] = texId;
    }
}

GLuint AssetManager::environmentTextureId(EnvironmentTexture tex) const {
    const std::size_t idx = static_cast<std::size_t>(tex);
    if (idx >= envTextures_.size()) {
        return 0u;
    }
    return envTextures_[idx];
}

int AssetManager::loadedTextureCount() const {
    int count = (paletteTextureId_ != 0u) ? 1 : 0;
    for (std::size_t i = 0; i < envTextures_.size(); ++i) {
        if (envTextures_[i] != 0u) {
            ++count;
        }
    }
    count += static_cast<int>(characterTextures_.size());
    return count;
}

// APRESENTACAO - Texturas e display lists pertencem ao contexto grafico.
// Liberamos esses recursos antes de fechar a janela para encerrar corretamente.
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

    clearSceneryProps();
    clearAllOwnerAssets();
    clearAllDogAssets();
    clearBiscuitModel();
    clearEnvironmentTextures();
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

bool AssetManager::hasSceneryProp(SceneryPropKind kind) const {
    const std::size_t idx = static_cast<std::size_t>(kind);
    return (idx < sceneryProps_.size()) && (sceneryProps_[idx].displayList != 0u);
}

int AssetManager::sceneryPropCount() const {
    int count = 0;
    for (std::size_t i = 0; i < sceneryProps_.size(); ++i) {
        if (sceneryProps_[i].displayList != 0u) {
            ++count;
        }
    }
    return count;
}

const SceneryPropAsset* AssetManager::sceneryProp(SceneryPropKind kind) const {
    const std::size_t idx = static_cast<std::size_t>(kind);
    if (idx >= sceneryProps_.size() || sceneryProps_[idx].displayList == 0u) {
        return nullptr;
    }
    return &sceneryProps_[idx];
}

void AssetManager::drawSceneryProp(SceneryPropKind kind) const {
    const SceneryPropAsset* asset = sceneryProp(kind);
    if (asset != nullptr) {
        drawTexturedDisplayList(asset->displayList);
    }
}

bool AssetManager::hasDogModel(DogBreed breed) const {
    const int breedIdx = breedToAssetIndex(breed);
    if (breedIdx < 0 || breedIdx >= static_cast<int>(dogModels_.size())) {
        return false;
    }
    return dogModels_[static_cast<std::size_t>(breedIdx)].loaded;
}

bool AssetManager::hasAnyDogModel() const {
    for (std::size_t i = 0; i < dogModels_.size(); ++i) {
        if (dogModels_[i].loaded) {
            return true;
        }
    }
    return false;
}

int AssetManager::dogTriangleCount(DogBreed breed) const {
    const int breedIdx = breedToAssetIndex(breed);
    if (breedIdx < 0 || breedIdx >= static_cast<int>(dogModels_.size())) {
        return 0;
    }
    return dogModels_[static_cast<std::size_t>(breedIdx)].triangleCount;
}

Vec3 AssetManager::dogPartLocalPivot(DogBreed breed, DogPart part) const {
    const int breedIdx = breedToAssetIndex(breed);
    const std::size_t idx = static_cast<std::size_t>(part);
    if (breedIdx < 0 || breedIdx >= static_cast<int>(kDogBreedAssetCount) ||
        idx >= static_cast<std::size_t>(DogPart::Count)) {
        return Vec3(0.0f, 0.0f, 0.0f);
    }
    const DogModelAsset& model = dogModels_[static_cast<std::size_t>(breedIdx)];
    if (model.loaded) {
        return model.parts[idx].localPivot;
    }
    const DogPartSpec& spec = kDogBreedAssetSpecs[static_cast<std::size_t>(breedIdx)].parts[idx];
    return Vec3(spec.localPivotX, spec.localPivotY, spec.localPivotZ);
}

void AssetManager::drawDogPart(
    DogBreed breed,
    DogPart part,
    const Vec3& furTint,
    bool overrideCollarColor,
    const Vec3& collarOverrideColor
) const {
    const int breedIdx = breedToAssetIndex(breed);
    if (breedIdx < 0 || breedIdx >= static_cast<int>(dogModels_.size())) {
        return;
    }
    const DogModelAsset& model = dogModels_[static_cast<std::size_t>(breedIdx)];
    if (!model.loaded) {
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(part);
    if (idx >= model.parts.size()) {
        return;
    }

    const CharacterPartAsset& asset = model.parts[idx];
    for (std::size_t i = 0; i < asset.subMeshes.size(); ++i) {
        const CharacterMaterialSubMesh& sub = asset.subMeshes[i];
        if (sub.displayList == 0u) {
            continue;
        }

        const GLfloat spec[4] = {sub.specularColor.x, sub.specularColor.y, sub.specularColor.z, 1.0f};
        glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
        glMaterialf(GL_FRONT, GL_SHININESS, sub.shininess);

        const bool useTexture = (sub.textureId != 0u) && !(sub.isCollar && overrideCollarColor);
        if (useTexture) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, sub.textureId);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        } else {
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        }

        Vec3 c = sub.diffuseColor;
        if (sub.isCollar && overrideCollarColor) {
            c = collarOverrideColor;
        } else if (sub.isFur) {
            c = Vec3(
                clamp(c.x * furTint.x, 0.0f, 1.0f),
                clamp(c.y * furTint.y, 0.0f, 1.0f),
                clamp(c.z * furTint.z, 0.0f, 1.0f)
            );
        }
        glColor3f(c.x, c.y, c.z);

        glCallList(sub.displayList);
    }

    // Restaura estado padrao do Renderer para nao vazar brilho/textura ao restante da cena
    glBindTexture(GL_TEXTURE_2D, 0u);
    glDisable(GL_TEXTURE_2D);
    const GLfloat defaultSpecular[4] = {0.18f, 0.18f, 0.18f, 1.0f};
    glMaterialfv(GL_FRONT, GL_SPECULAR, defaultSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, 18.0f);
}

bool AssetManager::hasOwnerModel(OwnerAvatar avatar) const {
    const int idx = ownerToAssetIndex(avatar);
    if (idx < 0 || idx >= static_cast<int>(ownerModels_.size())) {
        return false;
    }
    return ownerModels_[static_cast<std::size_t>(idx)].loaded;
}

bool AssetManager::hasAnyOwnerModel() const {
    for (std::size_t i = 0; i < ownerModels_.size(); ++i) {
        if (ownerModels_[i].loaded) {
            return true;
        }
    }
    return false;
}

int AssetManager::ownerTriangleCount(OwnerAvatar avatar) const {
    const int idx = ownerToAssetIndex(avatar);
    if (idx < 0 || idx >= static_cast<int>(ownerModels_.size())) {
        return 0;
    }
    return ownerModels_[static_cast<std::size_t>(idx)].triangleCount;
}

Vec3 AssetManager::ownerPartLocalPivot(OwnerAvatar avatar, OwnerPart part) const {
    const int avatarIdx = ownerToAssetIndex(avatar);
    const std::size_t idx = static_cast<std::size_t>(part);
    if (avatarIdx < 0 || avatarIdx >= static_cast<int>(kOwnerAvatarAssetCount) ||
        idx >= static_cast<std::size_t>(OwnerPart::Count)) {
        return Vec3(0.0f, 0.0f, 0.0f);
    }
    const OwnerModelAsset& model = ownerModels_[static_cast<std::size_t>(avatarIdx)];
    if (model.loaded) {
        return model.parts[idx].localPivot;
    }
    const OwnerPartSpec& spec = kOwnerAvatarAssetSpecs[static_cast<std::size_t>(avatarIdx)].parts[idx];
    return Vec3(spec.localPivotX, spec.localPivotY, spec.localPivotZ);
}

void AssetManager::drawOwnerPart(
    OwnerAvatar avatar,
    OwnerPart part,
    const Vec3& topTint
) const {
    const int avatarIdx = ownerToAssetIndex(avatar);
    if (avatarIdx < 0 || avatarIdx >= static_cast<int>(ownerModels_.size())) {
        return;
    }
    const OwnerModelAsset& model = ownerModels_[static_cast<std::size_t>(avatarIdx)];
    if (!model.loaded) {
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(part);
    if (idx >= model.parts.size()) {
        return;
    }

    const CharacterPartAsset& asset = model.parts[idx];
    for (std::size_t i = 0; i < asset.subMeshes.size(); ++i) {
        const CharacterMaterialSubMesh& sub = asset.subMeshes[i];
        if (sub.displayList == 0u) {
            continue;
        }

        const GLfloat spec[4] = {sub.specularColor.x, sub.specularColor.y, sub.specularColor.z, 1.0f};
        glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
        glMaterialf(GL_FRONT, GL_SHININESS, sub.shininess);

        if (sub.textureId != 0u) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, sub.textureId);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        } else {
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        }

        Vec3 c = sub.diffuseColor;
        if (sub.isFur) {
            c = Vec3(
                clamp(c.x * topTint.x, 0.0f, 1.0f),
                clamp(c.y * topTint.y, 0.0f, 1.0f),
                clamp(c.z * topTint.z, 0.0f, 1.0f)
            );
        }
        glColor3f(c.x, c.y, c.z);

        glCallList(sub.displayList);
    }

    glBindTexture(GL_TEXTURE_2D, 0u);
    glDisable(GL_TEXTURE_2D);
    const GLfloat defaultSpecular[4] = {0.18f, 0.18f, 0.18f, 1.0f};
    glMaterialfv(GL_FRONT, GL_SPECULAR, defaultSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, 18.0f);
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

void AssetManager::clearBiscuitModel() {
    for (std::size_t i = 0; i < biscuitModel_.subMeshes.size(); ++i) {
        if (biscuitModel_.subMeshes[i].displayList != 0u) {
            glDeleteLists(biscuitModel_.subMeshes[i].displayList, 1);
            biscuitModel_.subMeshes[i].displayList = 0u;
        }
    }
    biscuitModel_.subMeshes.clear();
    biscuitModel_.triangleCount = 0;
    biscuitModelLoaded_ = false;
}

void AssetManager::loadBiscuitModel() {
    clearBiscuitModel();

    const std::string resolvedObj = resolveRelativeAssetPath("assets/models/items/biscuit.obj");
    ObjMesh mesh;
    std::vector<ObjMaterialGroup> groups;
    std::vector<MtlMaterial> materials;
    std::string objErr;
    if (!loadObjMeshWithMaterials(resolvedObj, mesh, groups, materials, &objErr) || mesh.empty()) {
        std::fprintf(
            stderr,
            "[AssetManager] Aviso: falha ao carregar biscoito 3D (%s). Usando Display List procedural.\n",
            objErr.c_str()
        );
        return;
    }

    if (groups.empty()) {
        ObjMaterialGroup fallbackGrp;
        fallbackGrp.materialName = "Mat_Biscuit";
        fallbackGrp.startVertex = 0u;
        fallbackGrp.vertexCount = mesh.vertexCount();
        groups.push_back(fallbackGrp);
    }

    biscuitModel_.id = "biscuit";
    biscuitModel_.subMeshes.reserve(groups.size());
    int totalTris = 0;
    for (std::size_t g = 0; g < groups.size(); ++g) {
        const ObjMaterialGroup& grp = groups[g];
        const GLuint listId = compileMeshRangeToDisplayList(mesh, grp.startVertex, grp.vertexCount);
        if (listId == 0u) {
            clearBiscuitModel();
            return;
        }

        CharacterMaterialSubMesh sub;
        sub.displayList = listId;
        sub.triangleCount = static_cast<int>(grp.vertexCount / 3u);
        sub.isFur = false;
        sub.isCollar = false;

        const MtlMaterial* mtl = findMtlByName(materials, grp.materialName);
        if (mtl != nullptr && !mtl->mapKd.empty()) {
            const std::string bmpFile = replaceExtensionWithBmp(extractFileBaseName(mtl->mapKd));
            sub.textureId = loadOrGetCharacterTexture("assets/models/items/textures/" + bmpFile);
        }

        if (sub.textureId != 0u) {
            sub.diffuseColor = Vec3(1.0f, 1.0f, 1.0f);
            sub.specularColor = Vec3(0.14f, 0.12f, 0.08f);
            sub.shininess = 18.0f;
        } else if (mtl != nullptr && mtl->hasDiffuse) {
            sub.diffuseColor = linearToSrgbColor(mtl->diffuse);
            sub.specularColor = Vec3(0.12f, 0.10f, 0.08f);
            sub.shininess = 14.0f;
        } else {
            sub.diffuseColor = Vec3(0.96f, 0.78f, 0.30f);
            sub.specularColor = Vec3(0.12f, 0.10f, 0.08f);
            sub.shininess = 14.0f;
        }

        totalTris += sub.triangleCount;
        biscuitModel_.subMeshes.push_back(sub);
    }

    biscuitModel_.triangleCount = totalTris;
    biscuitModelLoaded_ = true;
    totalCompiledTriangles_ += totalTris;
}

void AssetManager::drawBiscuitModel() const {
    if (!biscuitModelLoaded_) {
        return;
    }
    for (std::size_t i = 0; i < biscuitModel_.subMeshes.size(); ++i) {
        const CharacterMaterialSubMesh& sub = biscuitModel_.subMeshes[i];
        if (sub.displayList == 0u) {
            continue;
        }
        const GLfloat spec[4] = {sub.specularColor.x, sub.specularColor.y, sub.specularColor.z, 1.0f};
        glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
        glMaterialf(GL_FRONT, GL_SHININESS, sub.shininess);
        if (sub.textureId != 0u) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, sub.textureId);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        } else {
            glBindTexture(GL_TEXTURE_2D, 0u);
            glDisable(GL_TEXTURE_2D);
        }
        glColor3f(sub.diffuseColor.x, sub.diffuseColor.y, sub.diffuseColor.z);
        glCallList(sub.displayList);
    }
    glBindTexture(GL_TEXTURE_2D, 0u);
    glDisable(GL_TEXTURE_2D);
}

} // namespace paw
