#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "TestFramework.h"
#include "assets/ImageLoader.h"
#include "assets/ObjLoader.h"
#include "gameplay/Camera.h"
#include "gameplay/World.h"
#include "graphics/EnvironmentPalette.h"
#include "math/MathTypes.h"

namespace {

using namespace paw;

PAW_TEST(Assets_LoadHouseObjPackAll20MeshesCenteredAndValid) {
    ObjPack pack;
    std::string err;
    PAW_EXPECT_TRUE(loadObjPack("assets/models/LowPoly_House_20_Pack_obj.obj", pack, true, &err));
    PAW_EXPECT_EQ(static_cast<int>(pack.meshes.size()), 20);

    std::size_t totalTriangles = 0u;
    for (std::size_t i = 0; i < pack.meshes.size(); ++i) {
        const ObjMesh& mesh = pack.meshes[i];
        PAW_EXPECT_FALSE(mesh.empty());
        PAW_EXPECT_TRUE(mesh.triangleCount() >= 500u);
        PAW_EXPECT_EQ(mesh.positions.size(), mesh.normals.size());
        PAW_EXPECT_EQ(mesh.vertexCount() * 2u, mesh.texCoords.size());

        // Base alinhada exatamente em Y = 0 e centralizada em X/Z
        PAW_EXPECT_NEAR(mesh.boundsMin.y, 0.0f, 1e-4f);
        PAW_EXPECT_NEAR(0.5f * (mesh.boundsMin.x + mesh.boundsMax.x), 0.0f, 1e-3f);
        PAW_EXPECT_NEAR(0.5f * (mesh.boundsMin.z + mesh.boundsMax.z), 0.0f, 1e-3f);

        const Vec3 sz = mesh.size();
        PAW_EXPECT_TRUE(sz.x > 8.0f && sz.x < 30.0f);
        PAW_EXPECT_TRUE(sz.y > 5.0f && sz.y < 15.0f);
        PAW_EXPECT_TRUE(sz.z > 6.0f && sz.z < 20.0f);

        // Todos os dados finitos
        for (std::size_t k = 0; k < mesh.positions.size(); k += 97u) {
            PAW_EXPECT_TRUE(isFiniteFloat(mesh.positions[k]));
            PAW_EXPECT_TRUE(isFiniteFloat(mesh.normals[k]));
        }
        totalTriangles += mesh.triangleCount();
    }
    PAW_EXPECT_TRUE(totalTriangles > 100000u);
}

PAW_TEST(Assets_ConcavePolygonEarClippingPreservesExactArea) {
    // Poligono concavo em forma de 'L' (6 vertices) com area exata = 2*2 - 1*1 = 3.0
    const std::string tmpPath = "build/test_concave_l.obj";
    {
        std::ofstream out(tmpPath.c_str(), std::ios::out);
        PAW_EXPECT_TRUE(out.is_open());
        out << "o concave_L\n"
            << "v 0 0 0\n"
            << "v 2 0 0\n"
            << "v 2 1 0\n"
            << "v 1 1 0\n"
            << "v 1 2 0\n"
            << "v 0 2 0\n"
            << "vn 0 0 1\n"
            << "vt 0.1 0.1\n"
            << "f 1/1/1 2/1/1 3/1/1 4/1/1 5/1/1 6/1/1\n";
    }

    ObjPack pack;
    std::string err;
    PAW_EXPECT_TRUE(loadObjPack(tmpPath, pack, false, &err));
    PAW_EXPECT_EQ(static_cast<int>(pack.meshes.size()), 1);
    const ObjMesh& mesh = pack.meshes[0];
    // 6 vertices -> exatamente 4 triangulos
    PAW_EXPECT_EQ(static_cast<int>(mesh.triangleCount()), 4);

    // Soma das areas absolutas dos triangulos deve ser exatamente 3.0 (um leque ingenuo daria area incorreta/sobreposta)
    float totalArea = 0.0f;
    for (std::size_t t = 0; t < mesh.triangleCount(); ++t) {
        const std::size_t b = t * 9u;
        const Vec3 p0(mesh.positions[b + 0u], mesh.positions[b + 1u], mesh.positions[b + 2u]);
        const Vec3 p1(mesh.positions[b + 3u], mesh.positions[b + 4u], mesh.positions[b + 5u]);
        const Vec3 p2(mesh.positions[b + 6u], mesh.positions[b + 7u], mesh.positions[b + 8u]);
        const Vec3 c = cross(p1 - p0, p2 - p0);
        PAW_EXPECT_TRUE(c.z > 0.0f); // Todos CCW positivos
        totalArea += 0.5f * c.length();
    }
    PAW_EXPECT_NEAR(totalArea, 3.0f, 1e-4f);
    std::remove(tmpPath.c_str());
}

PAW_TEST(Assets_LoadHouseTextureBmpAndFallbackSafety) {
    ImageData img;
    std::string err;
    PAW_EXPECT_TRUE(loadBmp24("assets/textures/houses/color_512x512.bmp", img, &err));
    PAW_EXPECT_TRUE(img.valid());
    PAW_EXPECT_EQ(img.width, 512);
    PAW_EXPECT_EQ(img.height, 512);

    // Canto inferior esquerdo (y = 0, x = 10) da paleta deve ser branco (~255,255,255)
    const std::size_t bottomLeftIdx = static_cast<std::size_t>(10) * 3u;
    PAW_EXPECT_TRUE(img.rgb[bottomLeftIdx + 0u] > 240u);
    PAW_EXPECT_TRUE(img.rgb[bottomLeftIdx + 1u] > 240u);
    PAW_EXPECT_TRUE(img.rgb[bottomLeftIdx + 2u] > 240u);

    // Fallback seguro para arquivos ausentes (OBJ e BMP) sem crash
    ObjPack missingPack;
    PAW_EXPECT_FALSE(loadObjPack("assets/models/arquivo_inexistente.obj", missingPack, true, &err));
    PAW_EXPECT_TRUE(missingPack.empty());

    ImageData missingImg;
    PAW_EXPECT_FALSE(loadBmp24("assets/textures/arquivo_inexistente.bmp", missingImg, &err));
    PAW_EXPECT_FALSE(missingImg.valid());

    const ImageData fallback = createFallbackHousePalette();
    PAW_EXPECT_TRUE(fallback.valid());
    PAW_EXPECT_EQ(fallback.width, 64);
    PAW_EXPECT_EQ(fallback.height, 64);
}

PAW_TEST(Assets_LoadMainMenuBackgroundBmp) {
    ImageData img;
    std::string err;
    PAW_EXPECT_TRUE(
        loadBmp24("assets/textures/main_menu_background.bmp", img, &err));
    PAW_EXPECT_TRUE(img.valid());
    PAW_EXPECT_EQ(img.width, 2720);
    PAW_EXPECT_EQ(img.height, 1530);
}

PAW_TEST(Assets_LoadMenuBackgroundJpegsAndFallbackSafely) {
    ImageData initialImage;
    std::string err;
    PAW_EXPECT_TRUE(
        loadJpeg24("assets/textures/imagem_inicial.jpeg", initialImage, &err));
    PAW_EXPECT_TRUE(initialImage.valid());
    PAW_EXPECT_EQ(initialImage.width, 2720);
    PAW_EXPECT_EQ(initialImage.height, 1530);

    ImageData secondaryImage;
    PAW_EXPECT_TRUE(loadJpeg24("assets/textures/imagem_de_fundo.jpeg",
                               secondaryImage, &err));
    PAW_EXPECT_TRUE(secondaryImage.valid());
    PAW_EXPECT_EQ(secondaryImage.width, 2720);
    PAW_EXPECT_EQ(secondaryImage.height, 1530);
    PAW_EXPECT_TRUE(initialImage.rgb != secondaryImage.rgb);

    ImageData missingImage;
    PAW_EXPECT_FALSE(
        loadJpeg24("imagem_de_fundo_ausente.jpeg", missingImage, &err));
    PAW_EXPECT_FALSE(missingImage.valid());
    PAW_EXPECT_FALSE(err.empty());

    const std::string corruptPath = "build/test_corrupt_image.jpeg";
    {
        std::ofstream out(corruptPath.c_str(), std::ios::binary);
        PAW_EXPECT_TRUE(out.is_open());
        out << "not a JPEG";
    }
    ImageData corruptImage;
    err.clear();
    PAW_EXPECT_FALSE(loadJpeg24(corruptPath, corruptImage, &err));
    PAW_EXPECT_FALSE(corruptImage.valid());
    PAW_EXPECT_FALSE(err.empty());
    std::remove(corruptPath.c_str());
}

PAW_TEST(Assets_BiscuitModelFitsUprightPickupBounds) {
    ObjMesh mesh;
    std::vector<ObjMaterialGroup> groups;
    std::vector<MtlMaterial> materials;
    std::string err;
    PAW_EXPECT_TRUE(loadObjMeshWithMaterials(
        "assets/models/items/biscuit.obj", mesh, groups, materials, &err));
    PAW_EXPECT_FALSE(mesh.empty());

    const Biscuit biscuit = World::createCanonicalBiscuit(91001u, 0, 0.36f, -4.0f);
    const Vec3 pickupHalfExtents = biscuit.bounds.halfExtents();
    const Vec3 modelSize = mesh.size();

    // O OBJ esta no plano XZ; a rotacao de 90 graus do Renderer coloca Z na vertical.
    PAW_EXPECT_TRUE(modelSize.x * 0.5f <= config::kBiscuitHalfSize);
    PAW_EXPECT_TRUE(modelSize.z * 0.5f <= pickupHalfExtents.y);
    PAW_EXPECT_TRUE(modelSize.y * 0.5f <= config::kBiscuitHalfSize);
    PAW_EXPECT_NEAR(
        pickupHalfExtents.x,
        config::kBiscuitHalfSize + config::kBiscuitPickupMargin,
        1e-4f);
}

PAW_TEST(Assets_LoadTreeCollectionAndVehiclesWithClustering) {
    // 1. Pack de arvores (200 modelos completos, centralizados na base Y=0 e UVs validos)
    {
        ObjPack treePack;
        std::string err;
        PAW_EXPECT_TRUE(loadObjPack("assets/models/LowPoly_Tree_Collection_01_obj.obj", treePack, true, &err));
        PAW_EXPECT_EQ(static_cast<int>(treePack.meshes.size()), 200);

        int balancedTrees = 0;
        for (std::size_t i = 0; i < treePack.meshes.size(); ++i) {
            const ObjMesh& mesh = treePack.meshes[i];
            PAW_EXPECT_FALSE(mesh.empty());
            PAW_EXPECT_NEAR(mesh.boundsMin.y, 0.0f, 1e-4f);
            const Vec3 sz = mesh.size();
            const float minW = (sz.x < sz.z) ? sz.x : sz.z;
            const float maxW = (sz.x > sz.z) ? sz.x : sz.z;
            if (hasValidNormalizedUVs(mesh, 0.25f) && minW >= 1.25f && maxW <= 6.50f &&
                (maxW / minW) <= 1.65f && sz.y >= 3.00f && sz.y <= 8.80f &&
                mesh.triangleCount() >= 80u && mesh.triangleCount() <= 1400u) {
                ++balancedTrees;
            }
        }
        PAW_EXPECT_TRUE(balancedTrees >= 40);
    }

    // 2. Pack de veiculos (agrupamento espacial de submalhas -> sedans, vans e caminhoes bau)
    {
        ObjPack carPack;
        std::string err;
        PAW_EXPECT_TRUE(loadObjPack("assets/models/LowPoly_Cars_01_obj.obj", carPack, false, &err));
        PAW_EXPECT_TRUE(carPack.meshes.size() >= 100u);

        mergeOverlappingObjMeshes(carPack, 0.35f, true);

        int sedans = 0;
        int vans = 0;
        int boxTrucks = 0;
        for (std::size_t i = 0; i < carPack.meshes.size(); ++i) {
            const ObjMesh& mesh = carPack.meshes[i];
            if (mesh.empty() || !hasValidNormalizedUVs(mesh, 0.25f)) {
                continue;
            }
            PAW_EXPECT_NEAR(mesh.boundsMin.y, 0.0f, 1e-4f);
            const Vec3 sz = mesh.size();
            const bool orientedX = (sz.x > sz.z * 1.15f);
            const float len = orientedX ? sz.x : sz.z;
            const float wid = orientedX ? sz.z : sz.x;
            if (len < 3.50f || wid < 1.20f) {
                continue;
            }
            if (orientedX && len >= 10.5f && sz.y >= 4.20f) {
                ++boxTrucks;
            } else if (!orientedX && len >= 4.90f && len <= 6.20f && sz.y >= 1.85f && sz.y <= 2.40f) {
                ++vans;
            } else if (!orientedX && len >= 4.20f && len <= 5.20f && sz.y >= 1.20f && sz.y < 1.80f) {
                ++sedans;
            }
        }

        PAW_EXPECT_EQ(sedans, 10);
        PAW_EXPECT_EQ(vans, 9);
        PAW_EXPECT_EQ(boxTrucks, 2);
    }
}

PAW_TEST(Assets_LoadArticulatedToyPoodlePartsMtlAndTextures) {
    // 1. Biblioteca MTL completa do Toy Poodle (8 materiais + map_Kd)
    std::vector<MtlMaterial> completeMtls;
    std::string err;
    PAW_EXPECT_TRUE(loadMtlLibrary("assets/models/characters/poodle/poodle_complete.mtl", completeMtls, &err));
    PAW_EXPECT_EQ(static_cast<int>(completeMtls.size()), 8);

    int mappedCount = 0;
    for (std::size_t i = 0; i < completeMtls.size(); ++i) {
        if (!completeMtls[i].mapKd.empty()) {
            ++mappedCount;
        }
    }
    PAW_EXPECT_EQ(mappedCount, 3);

    // 2. Carregamento de todas as 12 partes articuladas preservando pivos locais + grupos usemtl
    struct PartCheck {
        const char* id;
        int minGroups;
        Vec3 worldPivotGl;
    };
    const PartCheck kParts[12] = {
        {"body",            1, Vec3( 0.000000f, 0.000000f,  0.000000f)},
        {"neck",            1, Vec3( 0.000000f, 0.330945f, -0.119631f)},
        {"head",            4, Vec3( 0.000000f, 0.406711f, -0.137575f)},
        {"ear_left",        2, Vec3(-0.103680f, 0.500422f, -0.143557f)},
        {"ear_right",       2, Vec3( 0.103680f, 0.500422f, -0.143557f)},
        {"front_leg_left",  1, Vec3(-0.063803f, 0.225271f, -0.105674f)},
        {"front_leg_right", 1, Vec3( 0.063803f, 0.225271f, -0.105674f)},
        {"rear_leg_left",   1, Vec3(-0.067791f, 0.229259f,  0.144554f)},
        {"rear_leg_right",  1, Vec3( 0.067791f, 0.229259f,  0.144554f)},
        {"tail",            1, Vec3( 0.000000f, 0.307019f,  0.209354f)},
        {"collar",          1, Vec3( 0.000000f, 0.368828f, -0.131594f)},
        {"collar_tag",      1, Vec3( 0.000000f, 0.335930f, -0.204369f)}
    };

    std::size_t totalTris = 0u;
    float minY = 1e9f;
    float maxY = -1e9f;
    for (int i = 0; i < 12; ++i) {
        const std::string path = std::string("assets/models/characters/poodle/parts/") + kParts[i].id + ".obj";
        ObjMesh mesh;
        std::vector<ObjMaterialGroup> groups;
        std::vector<MtlMaterial> mtls;
        PAW_EXPECT_TRUE(loadObjMeshWithMaterials(path, mesh, groups, mtls, &err));
        PAW_EXPECT_FALSE(mesh.empty());
        PAW_EXPECT_TRUE(hasValidNormalizedUVs(mesh, 0.10f));
        PAW_EXPECT_TRUE(static_cast<int>(groups.size()) >= kParts[i].minGroups);
        PAW_EXPECT_FALSE(mtls.empty());

        std::size_t groupedVerts = 0u;
        for (std::size_t g = 0; g < groups.size(); ++g) {
            groupedVerts += groups[g].vertexCount;
        }
        PAW_EXPECT_EQ(groupedVerts, mesh.vertexCount());

        totalTris += mesh.triangleCount();
        const float partMinY = mesh.boundsMin.y + kParts[i].worldPivotGl.y;
        const float partMaxY = mesh.boundsMax.y + kParts[i].worldPivotGl.y;
        if (partMinY < minY) minY = partMinY;
        if (partMaxY > maxY) maxY = partMaxY;
    }

    PAW_EXPECT_TRUE(totalTris >= 5000u && totalTris <= 15000u);
    PAW_EXPECT_NEAR(minY, 0.0f, 1e-3f);
    PAW_EXPECT_NEAR(maxY, 0.65f, 1e-3f);

    // 3. Texturas difusas BMP 512x512 para OpenGL 1.1
    const char* kTextures[3] = {
        "assets/models/characters/poodle/textures/fur_primary_diffuse.bmp",
        "assets/models/characters/poodle/textures/fur_secondary_diffuse.bmp",
        "assets/models/characters/poodle/textures/collar_diffuse.bmp"
    };
    for (int t = 0; t < 3; ++t) {
        ImageData img;
        PAW_EXPECT_TRUE(loadBmp24(kTextures[t], img, &err));
        PAW_EXPECT_TRUE(img.valid());
        PAW_EXPECT_EQ(img.width, 512);
        PAW_EXPECT_EQ(img.height, 512);
    }

    // 4. Fallback seguro para OBJ/MTL inexistente
    ObjMesh missingMesh;
    std::vector<ObjMaterialGroup> missingGroups;
    std::vector<MtlMaterial> missingMtls;
    PAW_EXPECT_FALSE(loadObjMeshWithMaterials("assets/models/characters/poodle/parts/inexistente.obj", missingMesh, missingGroups, missingMtls, &err));
    PAW_EXPECT_FALSE(loadMtlLibrary("assets/models/characters/poodle/inexistente.mtl", missingMtls, &err));
}

PAW_TEST(Assets_LoadArticulatedCorgiHuskyAndBeaglePartsMtlAndCoatAtlases) {
    struct PartWorldPivot {
        const char* id;
        int minGroups;
        Vec3 worldPivotGl;
    };
    struct BreedAssetCheck {
        const char* slug;
        int expectedMtlCount;
        int expectedMappedMtls;
        PartWorldPivot parts[12];
    };

    const BreedAssetCheck kBreeds[3] = {
        {
            "corgi",
            7,
            2,
            {
                {"body",            1, Vec3( 0.000000f, 0.000000f,  0.000000f)},
                {"neck",            1, Vec3( 0.000000f, 0.299678f, -0.162386f)},
                {"head",            5, Vec3( 0.000000f, 0.385585f, -0.180196f)},
                {"ear_left",        1, Vec3(-0.079622f, 0.500827f, -0.183339f)},
                {"ear_right",       1, Vec3( 0.079622f, 0.500827f, -0.183339f)},
                {"front_leg_left",  1, Vec3(-0.071240f, 0.186531f, -0.136195f)},
                {"front_leg_right", 1, Vec3( 0.071240f, 0.186531f, -0.136195f)},
                {"rear_leg_left",   1, Vec3(-0.075431f, 0.188626f,  0.204292f)},
                {"rear_leg_right",  1, Vec3( 0.075431f, 0.188626f,  0.204292f)},
                {"tail",            1, Vec3( 0.000000f, 0.274534f,  0.276580f)},
                {"collar",          1, Vec3( 0.000000f, 0.341584f, -0.172863f)},
                {"collar_tag",      1, Vec3( 0.000000f, 0.305193f, -0.257722f)}
            }
        },
        {
            "husky",
            8,
            2,
            {
                {"body",            1, Vec3( 0.000000f, 0.000000f,  0.000000f)},
                {"neck",            1, Vec3( 0.000000f, 0.341636f, -0.132459f)},
                {"head",            6, Vec3( 0.000000f, 0.416206f, -0.149139f)},
                {"ear_left",        1, Vec3(-0.060833f, 0.531985f, -0.149139f)},
                {"ear_right",       1, Vec3( 0.060833f, 0.531985f, -0.149139f)},
                {"front_leg_left",  1, Vec3(-0.062795f, 0.235669f, -0.115779f)},
                {"front_leg_right", 1, Vec3( 0.062795f, 0.235669f, -0.115779f)},
                {"rear_leg_left",   1, Vec3(-0.066720f, 0.239594f,  0.152083f)},
                {"rear_leg_right",  1, Vec3( 0.066720f, 0.239594f,  0.152083f)},
                {"tail",            1, Vec3( 0.000000f, 0.310239f,  0.213897f)},
                {"collar",          1, Vec3( 0.000000f, 0.380883f, -0.141290f)},
                {"collar_tag",      1, Vec3( 0.000000f, 0.347402f, -0.218803f)}
            }
        },
        {
            "beagle",
            7,
            2,
            {
                {"body",            1, Vec3( 0.000000f, 0.000000f,  0.000000f)},
                {"neck",            1, Vec3( 0.000000f, 0.354936f, -0.139419f)},
                {"head",            5, Vec3( 0.000000f, 0.437320f, -0.156319f)},
                {"ear_left",        1, Vec3(-0.107733f, 0.545053f, -0.160544f)},
                {"ear_right",       1, Vec3( 0.107733f, 0.545053f, -0.160544f)},
                {"front_leg_left",  1, Vec3(-0.067597f, 0.245090f, -0.121464f)},
                {"front_leg_right", 1, Vec3( 0.067597f, 0.245090f, -0.121464f)},
                {"rear_leg_left",   1, Vec3(-0.071822f, 0.249315f,  0.160544f)},
                {"rear_leg_right",  1, Vec3( 0.071822f, 0.249315f,  0.160544f)},
                {"tail",            1, Vec3( 0.000000f, 0.323249f,  0.227085f)},
                {"collar",          1, Vec3( 0.000000f, 0.392959f, -0.145757f)},
                {"collar_tag",      1, Vec3( 0.000000f, 0.357563f, -0.227085f)}
            }
        }
    };

    for (int b = 0; b < 3; ++b) {
        const BreedAssetCheck& breed = kBreeds[b];
        const std::string baseDir = std::string("assets/models/characters/") + breed.slug + "/";
        std::string err;

        // 1. Biblioteca MTL completa (materiais + map_Kd para atlas de pelagem e coleira)
        std::vector<MtlMaterial> completeMtls;
        PAW_EXPECT_TRUE(loadMtlLibrary(baseDir + breed.slug + "_complete.mtl", completeMtls, &err));
        PAW_EXPECT_EQ(static_cast<int>(completeMtls.size()), breed.expectedMtlCount);

        int mappedCount = 0;
        for (std::size_t i = 0; i < completeMtls.size(); ++i) {
            if (!completeMtls[i].mapKd.empty()) {
                ++mappedCount;
            }
        }
        PAW_EXPECT_EQ(mappedCount, breed.expectedMappedMtls);

        // 2. Todas as 12 partes articuladas com pivos locais, UVs e altura canonica 0.6500 m
        std::size_t totalTris = 0u;
        float minY = 1e9f;
        float maxY = -1e9f;
        for (int i = 0; i < 12; ++i) {
            const std::string path = baseDir + "parts/" + breed.parts[i].id + ".obj";
            ObjMesh mesh;
            std::vector<ObjMaterialGroup> groups;
            std::vector<MtlMaterial> mtls;
            PAW_EXPECT_TRUE(loadObjMeshWithMaterials(path, mesh, groups, mtls, &err));
            PAW_EXPECT_FALSE(mesh.empty());
            PAW_EXPECT_TRUE(hasValidNormalizedUVs(mesh, 0.10f));
            PAW_EXPECT_TRUE(static_cast<int>(groups.size()) >= breed.parts[i].minGroups);
            PAW_EXPECT_FALSE(mtls.empty());

            std::size_t groupedVerts = 0u;
            for (std::size_t g = 0; g < groups.size(); ++g) {
                groupedVerts += groups[g].vertexCount;
            }
            PAW_EXPECT_EQ(groupedVerts, mesh.vertexCount());

            totalTris += mesh.triangleCount();
            const float partMinY = mesh.boundsMin.y + breed.parts[i].worldPivotGl.y;
            const float partMaxY = mesh.boundsMax.y + breed.parts[i].worldPivotGl.y;
            if (partMinY < minY) minY = partMinY;
            if (partMaxY > maxY) maxY = partMaxY;
        }

        PAW_EXPECT_TRUE(totalTris >= 5000u && totalTris <= 15000u);
        PAW_EXPECT_NEAR(minY, 0.0f, 1e-3f);
        PAW_EXPECT_NEAR(maxY, 0.65f, 1e-3f);

        // 3. Atlas UV 1024x1024 de pelagem + textura 512x512 da coleira em BMP para OpenGL 1.1
        ImageData coatImg;
        PAW_EXPECT_TRUE(loadBmp24(baseDir + "textures/coat_diffuse.bmp", coatImg, &err));
        PAW_EXPECT_TRUE(coatImg.valid());
        PAW_EXPECT_EQ(coatImg.width, 1024);
        PAW_EXPECT_EQ(coatImg.height, 1024);

        ImageData collarImg;
        PAW_EXPECT_TRUE(loadBmp24(baseDir + "textures/collar_diffuse.bmp", collarImg, &err));
        PAW_EXPECT_TRUE(collarImg.valid());
        PAW_EXPECT_EQ(collarImg.width, 512);
        PAW_EXPECT_EQ(collarImg.height, 512);
    }
}

PAW_TEST(EnvironmentPolish_TexturesFallbacksPaletteLotDeterminismAndCamera) {
    std::string err;

    // 1. Texturas estilizadas 512x512 de terreno (asfalto, calcada, gramado, patio/garagem)
    const char* kTerrainTextures[4] = {
        "assets/textures/environment/asphalt_diffuse.bmp",
        "assets/textures/environment/sidewalk_diffuse.bmp",
        "assets/textures/environment/grass_diffuse.bmp",
        "assets/textures/environment/driveway_diffuse.bmp"
    };
    for (int i = 0; i < 4; ++i) {
        ImageData img;
        PAW_EXPECT_TRUE(loadBmp24(kTerrainTextures[i], img, &err));
        PAW_EXPECT_TRUE(img.valid());
        PAW_EXPECT_EQ(img.width, 512);
        PAW_EXPECT_EQ(img.height, 512);
    }

    // 2. Texturas RGBA 32-bit (blob shadow radial + nuvem estilizada) e fallbacks de seguranca
    ImageDataRgba shadowImg;
    PAW_EXPECT_TRUE(loadBmp32Rgba("assets/textures/environment/blob_shadow_rgba.bmp", shadowImg, &err));
    PAW_EXPECT_TRUE(shadowImg.valid());
    PAW_EXPECT_EQ(shadowImg.width, 256);
    PAW_EXPECT_EQ(shadowImg.height, 256);
    // Centro opaco e cantos completamente transparentes (sem borda dura)
    const std::size_t centerIdx = (128u * 256u + 128u) * 4u;
    PAW_EXPECT_TRUE(shadowImg.rgba[centerIdx + 3u] > 200u);
    PAW_EXPECT_EQ(shadowImg.rgba[3u], static_cast<std::uint8_t>(0u));

    ImageDataRgba cloudImg;
    PAW_EXPECT_TRUE(loadBmp32Rgba("assets/textures/environment/cloud_stylized_rgba.bmp", cloudImg, &err));
    PAW_EXPECT_TRUE(cloudImg.valid());
    PAW_EXPECT_EQ(cloudImg.width, 256);
    PAW_EXPECT_EQ(cloudImg.height, 128);

    ImageDataRgba missingRgba;
    PAW_EXPECT_FALSE(loadBmp32Rgba("assets/textures/environment/nao_existe.bmp", missingRgba, &err));
    PAW_EXPECT_FALSE(missingRgba.valid());

    for (int k = 0; k < 4; ++k) {
        const ImageData fb = createFallbackTerrainTexture(k);
        PAW_EXPECT_TRUE(fb.valid());
    }
    PAW_EXPECT_TRUE(createSoftBlobShadowTexture(128).valid());
    PAW_EXPECT_TRUE(createStylizedCloudTexture(256, 128).valid());

    // 3. Paleta centralizada sem verde fluorescente, branco puro ou preto absoluto
    const EnvironmentPalette pal = makeCozyAfternoonPalette();
    PAW_EXPECT_TRUE(pal.grassPrimary.y < 0.62f && pal.grassPrimary.x > 0.28f && pal.grassPrimary.y > pal.grassPrimary.x);
    PAW_EXPECT_TRUE(pal.sidewalk.x < 0.92f && pal.sidewalk.y < 0.90f);
    PAW_EXPECT_TRUE(pal.shadowTint.x > 0.05f && pal.shadowTint.z > pal.shadowTint.x);
    PAW_EXPECT_TRUE(pal.skyTop.z > pal.skyTop.x && pal.skyHorizon.x > pal.skyHorizon.z);

    // 4. Determinismo dos lotes residenciais, continuidade e reciclagem prolongada sem vazamento
    World wA;
    World wB;
    wA.init(config::kSegmentCount, config::kSegmentLength, config::kInitialRearSegments,
            config::kRecycleBehindMargin, config::kMinForwardRunway, 20261208u, GameMode::Escape);
    wB.init(config::kSegmentCount, config::kSegmentLength, config::kInitialRearSegments,
            config::kRecycleBehindMargin, config::kMinForwardRunway, 20261208u, GameMode::Escape);
    for (int i = 0; i < wA.segmentCount(); ++i) {
        const Segment& sA = wA.segmentAtOrder(i);
        const Segment& sB = wB.segmentAtOrder(i);
        PAW_EXPECT_NEAR(sA.leftHouse.yardSetback, sB.leftHouse.yardSetback, 1e-6f);
        PAW_EXPECT_EQ(sA.leftHouse.hasDriveway, sB.leftHouse.hasDriveway);
        PAW_EXPECT_EQ(sA.leftHouse.fenceStyle, sB.leftHouse.fenceStyle);
        PAW_EXPECT_EQ(sA.hasCrosswalk, sB.hasCrosswalk);
        PAW_EXPECT_EQ(sA.obstacles.size(), sB.obstacles.size());
        if (i > 0) {
            PAW_EXPECT_NEAR(wA.segmentAtOrder(i - 1).zFront, sA.zBack, 1e-4f);
        }
    }
    // Reciclagem prolongada (500m) preserva pool fixo e continuidade exata
    for (int step = 0; step < 35; ++step) {
        const float z = -static_cast<float>(step) * 16.0f;
        wA.update(z, z + 6.5f, 0.5f, 0u, 0u);
        PAW_EXPECT_EQ(wA.segmentCount(), config::kSegmentCount);
        for (int i = 1; i < wA.segmentCount(); ++i) {
            PAW_EXPECT_NEAR(wA.segmentAtOrder(i - 1).zFront, wA.segmentAtOrder(i).zBack, 1e-4f);
        }
    }

    // 5. Camera com FOV dinamico e shake amortecido que reseta limpo
    Camera cam;
    cam.reset(Vec3(0.0f, 0.0f, 0.0f));
    PAW_EXPECT_NEAR(cam.fovY(), config::kCameraFovY, 1e-4f);
    cam.triggerShake(0.10f, 0.20f);
    for (int i = 0; i < 6; ++i) {
        cam.update(config::kFixedTimeStep, Vec3(0.0f, 0.0f, -static_cast<float>(i)), 0.0f, 0.0f, false, 1.0f);
    }
    PAW_EXPECT_TRUE(cam.fovY() > config::kCameraFovY + 0.5f);
    PAW_EXPECT_TRUE(cam.shakeOffset().length() > 0.0f);
    for (int i = 0; i < 30; ++i) {
        cam.update(config::kFixedTimeStep, Vec3(0.0f, 0.0f, -20.0f), 0.0f, 0.0f, false, 0.0f);
    }
    PAW_EXPECT_NEAR(cam.shakeOffset().length(), 0.0f, 1e-5f);
    cam.reset(Vec3(0.0f, 0.0f, 0.0f));
    PAW_EXPECT_NEAR(cam.fovY(), config::kCameraFovY, 1e-4f);
}

PAW_TEST(Assets_LoadCuratedNonBuildingSceneryPropsAndDeterministicPlacement) {
    ObjPack pack;
    std::string err;
    PAW_EXPECT_TRUE(loadObjPack("assets/models/LowPoly_City_Props_Curated.obj", pack, true, &err));
    PAW_EXPECT_TRUE(pack.meshes.size() >= 12u);

    const char* kExpectedNonBuildingProps[12] = {
        "prop_bench",
        "prop_mailbox_tall",
        "prop_mailbox_post",
        "prop_streetsign",
        "prop_cafe_table",
        "prop_lawnmower",
        "prop_crate",
        "prop_barrel",
        "prop_fence_wood",
        "prop_fence_picket",
        "sky_balloon_a",
        "sky_balloon_b"
    };

    int matchedCount = 0;
    for (int p = 0; p < 12; ++p) {
        const std::string target(kExpectedNonBuildingProps[p]);
        bool found = false;
        for (std::size_t i = 0; i < pack.meshes.size(); ++i) {
            const ObjMesh& mesh = pack.meshes[i];
            if (mesh.name == target) {
                found = true;
                PAW_EXPECT_FALSE(mesh.empty());
                PAW_EXPECT_TRUE(mesh.triangleCount() >= 20u);
                PAW_EXPECT_TRUE(hasValidNormalizedUVs(mesh, 0.25f));
                PAW_EXPECT_NEAR(mesh.boundsMin.y, 0.0f, 1e-4f);
                PAW_EXPECT_NEAR(0.5f * (mesh.boundsMin.x + mesh.boundsMax.x), 0.0f, 1e-3f);
                PAW_EXPECT_NEAR(0.5f * (mesh.boundsMin.z + mesh.boundsMax.z), 0.0f, 1e-3f);
                break;
            }
        }
        PAW_EXPECT_TRUE(found);
        if (found) {
            ++matchedCount;
        }
    }
    PAW_EXPECT_EQ(matchedCount, 12);

    // Determinismo da distribuicao de props de calcada/quintal sem afetar pool nem obstaculos
    World wA;
    World wB;
    wA.init(config::kSegmentCount, config::kSegmentLength, config::kInitialRearSegments,
            config::kRecycleBehindMargin, config::kMinForwardRunway, 20261208u, GameMode::Escape);
    wB.init(config::kSegmentCount, config::kSegmentLength, config::kInitialRearSegments,
            config::kRecycleBehindMargin, config::kMinForwardRunway, 20261208u, GameMode::Escape);

    int activeSidewalkProps = 0;
    int activeYardProps = 0;
    for (int i = 0; i < wA.segmentCount(); ++i) {
        const Segment& sA = wA.segmentAtOrder(i);
        const Segment& sB = wB.segmentAtOrder(i);
        PAW_EXPECT_EQ(sA.leftSidewalkProp.active, sB.leftSidewalkProp.active);
        PAW_EXPECT_EQ(sA.leftSidewalkProp.kind, sB.leftSidewalkProp.kind);
        PAW_EXPECT_NEAR(sA.leftSidewalkProp.localZ, sB.leftSidewalkProp.localZ, 1e-6f);
        PAW_EXPECT_EQ(sA.rightSidewalkProp.active, sB.rightSidewalkProp.active);
        PAW_EXPECT_EQ(sA.rightSidewalkProp.kind, sB.rightSidewalkProp.kind);
        PAW_EXPECT_EQ(sA.leftYardProp.active, sB.leftYardProp.active);
        PAW_EXPECT_EQ(sA.leftYardProp.kind, sB.leftYardProp.kind);
        PAW_EXPECT_EQ(sA.rightYardProp.active, sB.rightYardProp.active);
        PAW_EXPECT_EQ(sA.rightYardProp.kind, sB.rightYardProp.kind);

        if (sA.leftSidewalkProp.active) {
            ++activeSidewalkProps;
            PAW_EXPECT_TRUE(sA.leftSidewalkProp.kind >= 0 && sA.leftSidewalkProp.kind <= 3);
        }
        if (sA.rightSidewalkProp.active) {
            ++activeSidewalkProps;
            PAW_EXPECT_TRUE(sA.rightSidewalkProp.kind >= 0 && sA.rightSidewalkProp.kind <= 3);
        }
        if (sA.leftYardProp.active) {
            ++activeYardProps;
            PAW_EXPECT_TRUE(sA.leftYardProp.kind >= 4 && sA.leftYardProp.kind <= 7);
        }
        if (sA.rightYardProp.active) {
            ++activeYardProps;
            PAW_EXPECT_TRUE(sA.rightYardProp.kind >= 4 && sA.rightYardProp.kind <= 7);
        }
    }
    PAW_EXPECT_TRUE(activeSidewalkProps >= 3);
    PAW_EXPECT_TRUE(activeYardProps >= 3);
}

PAW_TEST(Assets_LoadArticulatedFourOwnersPartsMtlAndTextures) {
    struct OwnerCheck {
        const char* slug;
        float hairWorldY;
        float ponytailWorldY;
    };
    // Pivos mundiais Y em OpenGL de metadata.json (base comum para todas as 4 tutoras)
    const OwnerCheck kOwners[4] = {
        {"owner_clara", 1.360992f + 0.179184f, 1.360992f + 0.297969f},
        {"owner_maya",  1.360992f + 0.179184f, 1.360992f + 0.251663f},
        {"owner_sofia", 1.360992f + 0.179184f, 1.360992f + 0.214417f},
        {"owner_lia",   1.360992f + 0.189250f, 1.360992f + 0.259716f}
    };

    struct OwnerPartCheck {
        const char* id;
        float worldPivotY; // -1.0f sinaliza uso do campo especifico do avatar (hair/ponytail)
    };
    const OwnerPartCheck kParts[20] = {
        {"pelvis",      0.790221f},
        {"treat_bag",   0.936185f},
        {"torso",       0.931152f},
        {"neck",        1.286500f},
        {"head",        1.360992f},
        {"eyes",        1.495883f},
        {"hair",       -1.0f},
        {"ponytail",   -2.0f},
        {"upper_arm_l", 1.224087f},
        {"forearm_l",   0.992389f},
        {"hand_l",      0.779079f},
        {"upper_arm_r", 1.224087f},
        {"forearm_r",   0.992389f},
        {"hand_r",      0.779079f},
        {"thigh_l",     0.790221f},
        {"shin_l",      0.488226f},
        {"foot_l",      0.125831f},
        {"thigh_r",     0.790221f},
        {"shin_r",      0.488226f},
        {"foot_r",      0.125831f}
    };

    const char* kTextures[7] = {
        "shirt_diffuse.bmp",
        "jeans_diffuse.bmp",
        "hair_diffuse.bmp",
        "skin_diffuse.bmp",
        "head_skin_diffuse.bmp",
        "sneaker_diffuse.bmp",
        "treat_bag_diffuse.bmp"
    };

    for (int o = 0; o < 4; ++o) {
        const OwnerCheck& owner = kOwners[o];
        const std::string baseDir = std::string("assets/models/characters/") + owner.slug + "/";
        std::string err;

        // 1. Biblioteca MTL completa (15 materiais, 7 mapeados com textura difusa)
        std::vector<MtlMaterial> completeMtls;
        PAW_EXPECT_TRUE(loadMtlLibrary(baseDir + owner.slug + "_complete.mtl", completeMtls, &err));
        PAW_EXPECT_EQ(static_cast<int>(completeMtls.size()), 15);

        int mappedCount = 0;
        for (std::size_t i = 0; i < completeMtls.size(); ++i) {
            if (!completeMtls[i].mapKd.empty()) {
                ++mappedCount;
            }
        }
        PAW_EXPECT_EQ(mappedCount, 7);

        // 2. Carregamento das 20 partes articuladas preservando pivos, UVs e grupos de material
        std::size_t totalTris = 0u;
        float minY = 1e9f;
        float maxY = -1e9f;
        for (int p = 0; p < 20; ++p) {
            const std::string partPath = baseDir + "parts/" + kParts[p].id + ".obj";
            ObjMesh mesh;
            std::vector<ObjMaterialGroup> groups;
            std::vector<MtlMaterial> mtls;
            PAW_EXPECT_TRUE(loadObjMeshWithMaterials(partPath, mesh, groups, mtls, &err));
            PAW_EXPECT_FALSE(mesh.empty());
            PAW_EXPECT_TRUE(hasValidNormalizedUVs(mesh, 0.10f));
            PAW_EXPECT_FALSE(groups.empty());
            PAW_EXPECT_FALSE(mtls.empty());

            std::size_t groupedVerts = 0u;
            for (std::size_t g = 0; g < groups.size(); ++g) {
                groupedVerts += groups[g].vertexCount;
            }
            PAW_EXPECT_EQ(groupedVerts, mesh.vertexCount());

            totalTris += mesh.triangleCount();
            float worldY = kParts[p].worldPivotY;
            if (worldY < -1.5f) {
                worldY = owner.ponytailWorldY;
            } else if (worldY < -0.5f) {
                worldY = owner.hairWorldY;
            }
            const float partMinY = mesh.boundsMin.y + worldY;
            const float partMaxY = mesh.boundsMax.y + worldY;
            if (partMinY < minY) minY = partMinY;
            if (partMaxY > maxY) maxY = partMaxY;
        }

        PAW_EXPECT_TRUE(totalTris >= 12000u && totalTris <= 20000u);
        PAW_EXPECT_NEAR(minY, 0.0f, 1e-3f);
        PAW_EXPECT_TRUE(maxY >= 1.68f && maxY <= 1.82f);

        // 3. Todas as 7 texturas BMP 512x512 difusas para OpenGL 1.1
        for (int t = 0; t < 7; ++t) {
            ImageData img;
            PAW_EXPECT_TRUE(loadBmp24(baseDir + "textures/" + kTextures[t], img, &err));
            PAW_EXPECT_TRUE(img.valid());
            PAW_EXPECT_EQ(img.width, 512);
            PAW_EXPECT_EQ(img.height, 512);
        }
    }
}

PAW_TEST(Assets_LoadGameplayExpansionMeshesForRenderer) {
    ObjPack pack;
    std::string err;
    PAW_EXPECT_TRUE(loadObjPack("assets/models/Gameplay_Expansion_Props.obj", pack, true, &err));

    const char* requiredNames[] = {
        "protective_collar",
        "super_jump_boots",
        "super_scent",
        "butterfly_wing",
        "timed_gate"
    };
    for (std::size_t n = 0; n < sizeof(requiredNames) / sizeof(requiredNames[0]); ++n) {
        bool found = false;
        for (std::size_t m = 0; m < pack.meshes.size(); ++m) {
            if (pack.meshes[m].name == requiredNames[n] && !pack.meshes[m].empty()) {
                found = true;
                break;
            }
        }
        PAW_EXPECT_TRUE(found);
    }
}

PAW_TEST(Assets_LoadBlenderDogBiscuitModelAndTexture) {
    ObjMesh mesh;
    std::vector<ObjMaterialGroup> groups;
    std::vector<MtlMaterial> mtls;
    std::string err;
    PAW_EXPECT_TRUE(loadObjMeshWithMaterials("assets/models/items/biscuit.obj", mesh, groups, mtls, &err));
    PAW_EXPECT_FALSE(mesh.empty());
    PAW_EXPECT_TRUE(hasValidNormalizedUVs(mesh, 0.10f));
    PAW_EXPECT_TRUE(groups.size() >= 1u);
    PAW_EXPECT_TRUE(mesh.triangleCount() >= 500u && mesh.triangleCount() <= 3000u);

    ImageData tex;
    PAW_EXPECT_TRUE(loadBmp24("assets/models/items/textures/biscuit_diffuse.bmp", tex, &err));
    PAW_EXPECT_TRUE(tex.valid());
    PAW_EXPECT_EQ(tex.width, 512);
    PAW_EXPECT_EQ(tex.height, 512);
}

} // namespace
