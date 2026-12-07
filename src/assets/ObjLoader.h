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
