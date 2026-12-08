#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "TestFramework.h"
#include "assets/ImageLoader.h"
#include "assets/ObjLoader.h"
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

} // namespace
