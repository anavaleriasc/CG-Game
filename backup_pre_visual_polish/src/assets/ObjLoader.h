#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "math/MathTypes.h"

namespace paw {

// Malha triangular pura em CPU (ZERO dependencia de OpenGL/Windows).
// Pronta para compilacao em Display Lists ou Vertex Arrays OpenGL 1.1.
struct ObjMesh {
    std::string name;
    std::vector<float> positions; // 3 floats por vertice (x, y, z)
    std::vector<float> normals;   // 3 floats por vertice (nx, ny, nz)
    std::vector<float> texCoords; // 2 floats por vertice (u, v)
    Vec3 boundsMin;
    Vec3 boundsMax;

    ObjMesh()
        : name(),
          positions(),
          normals(),
          texCoords(),
          boundsMin(0.0f, 0.0f, 0.0f),
          boundsMax(0.0f, 0.0f, 0.0f) {}

    std::size_t vertexCount() const { return positions.size() / 3u; }
    std::size_t triangleCount() const { return positions.size() / 9u; }
    Vec3 size() const { return boundsMax - boundsMin; }
    bool empty() const { return positions.empty(); }
};

struct ObjPack {
    std::vector<ObjMesh> meshes;

    bool empty() const { return meshes.empty(); }
};

// Material Wavefront (.mtl) puro em CPU (ZERO dependencia de OpenGL/Windows).
struct MtlMaterial {
    std::string name;
    Vec3 diffuse;     // Kd
    Vec3 specular;    // Ks
    float shininess;  // Ns (escala Wavefront 0..1000)
    std::string mapKd;
    bool hasDiffuse;

    MtlMaterial()
        : name(),
          diffuse(0.92f, 0.88f, 0.80f),
          specular(0.08f, 0.08f, 0.08f),
          shininess(12.0f),
          mapKd(),
          hasDiffuse(false) {}
};

// Intervalo contiguo de vertices dentro de um ObjMesh associado a um `usemtl`.
struct ObjMaterialGroup {
    std::string materialName;
    std::size_t startVertex;
    std::size_t vertexCount;

    ObjMaterialGroup()
        : materialName(),
          startVertex(0u),
          vertexCount(0u) {}
};

// Carrega uma biblioteca Wavefront .mtl (newmtl, Kd, Ks, Ns, map_Kd).
bool loadMtlLibrary(
    const std::string& mtlPath,
    std::vector<MtlMaterial>& outMaterials,
    std::string* outError = nullptr
);

// Carrega um arquivo .obj preservando exatamente o pivo local original (sem recentralizar)
// e separando os grupos de material (`usemtl`) + biblioteca `mtllib` associada.
bool loadObjMeshWithMaterials(
    const std::string& objPath,
    ObjMesh& outMesh,
    std::vector<ObjMaterialGroup>& outGroups,
    std::vector<MtlMaterial>& outMaterials,
    std::string* outError = nullptr
);

// Carrega um arquivo Wavefront .obj contendo um ou varios objetos ('o' / 'g').
// Suporta triangulos, quads e n-gonos (incluindo poligonos concavos via ear-clipping 2D).
// Quando recenterEachObjectToBase == true, translada cada objeto para que sua base fique
// exatamente em Y = 0 e seu centro horizontal em X = 0, Z = 0.
bool loadObjPack(
    const std::string& path,
    ObjPack& outPack,
    bool recenterEachObjectToBase = true,
    std::string* outError = nullptr
);

// Verifica se todas as coordenadas UV da malha estao dentro de [-margin, 1 + margin].
// Util para descartar submalhas com UVs corrompidos em packs de multiplos objetos.
bool hasValidNormalizedUVs(const ObjMesh& mesh, float margin = 0.25f);

// Agrupa objetos cujas projecoes horizontais (X, Z) se sobrepoem (Union-Find com folga xzPadding),
// reconstruindo modelos multi-partes (ex.: caminhoes e vans com rodas/cabine/bau separados).
void mergeOverlappingObjMeshes(
    ObjPack& pack,
    float xzPadding = 0.35f,
    bool recenterEachToBase = true
);

} // namespace paw
