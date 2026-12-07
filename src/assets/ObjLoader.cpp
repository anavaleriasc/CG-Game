#include "assets/ObjLoader.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace paw {

namespace {

struct FaceVertexRef {
    int vIndex;
    int vtIndex;
    int vnIndex;

    FaceVertexRef() : vIndex(-1), vtIndex(-1), vnIndex(-1) {}
};

struct Vec2D {
    float x;
    float y;
    Vec2D(float px = 0.0f, float py = 0.0f) : x(px), y(py) {}
};

int resolveObjIndex(int rawIndex, std::size_t poolSize) {
    if (rawIndex > 0) {
        const std::size_t idx = static_cast<std::size_t>(rawIndex - 1);
        return (idx < poolSize) ? static_cast<int>(idx) : -1;
    }
    if (rawIndex < 0) {
        const int resolved = static_cast<int>(poolSize) + rawIndex;
        return (resolved >= 0 && static_cast<std::size_t>(resolved) < poolSize) ? resolved : -1;
    }
    return -1;
}

bool parseFaceToken(
    const char* tokenStart,
    const char* tokenEnd,
    std::size_t vCount,
    std::size_t vtCount,
    std::size_t vnCount,
    FaceVertexRef& outRef
) {
    outRef = FaceVertexRef();
    if (tokenStart >= tokenEnd) {
        return false;
    }

    char buf[64];
    const std::size_t len = static_cast<std::size_t>(tokenEnd - tokenStart);
    if (len == 0u || len >= sizeof(buf)) {
        return false;
    }
    std::memcpy(buf, tokenStart, len);
    buf[len] = '\0';

    char* slash1 = std::strchr(buf, '/');
    if (slash1 == nullptr) {
        const int rv = static_cast<int>(std::strtol(buf, nullptr, 10));
        outRef.vIndex = resolveObjIndex(rv, vCount);
        return outRef.vIndex >= 0;
    }

    *slash1 = '\0';
    const int rv = static_cast<int>(std::strtol(buf, nullptr, 10));
    outRef.vIndex = resolveObjIndex(rv, vCount);
    if (outRef.vIndex < 0) {
        return false;
    }

    char* part2 = slash1 + 1;
    char* slash2 = std::strchr(part2, '/');
    if (slash2 == nullptr) {
        if (*part2 != '\0') {
            const int rvt = static_cast<int>(std::strtol(part2, nullptr, 10));
            outRef.vtIndex = resolveObjIndex(rvt, vtCount);
        }
        return true;
    }

    *slash2 = '\0';
    if (*part2 != '\0') {
        const int rvt = static_cast<int>(std::strtol(part2, nullptr, 10));
        outRef.vtIndex = resolveObjIndex(rvt, vtCount);
    }
    char* part3 = slash2 + 1;
    if (*part3 != '\0') {
        const int rvn = static_cast<int>(std::strtol(part3, nullptr, 10));
        outRef.vnIndex = resolveObjIndex(rvn, vnCount);
    }
    return true;
}

void emitTriangle(
    ObjMesh& mesh,
    const FaceVertexRef& a,
    const FaceVertexRef& b,
    const FaceVertexRef& c,
    const std::vector<Vec3>& positions,
    const std::vector<Vec2>& texCoords,
    const std::vector<Vec3>& normals
) {
    const Vec3& p0 = positions[static_cast<std::size_t>(a.vIndex)];
    const Vec3& p1 = positions[static_cast<std::size_t>(b.vIndex)];
    const Vec3& p2 = positions[static_cast<std::size_t>(c.vIndex)];

    Vec3 fallbackNormal = cross(p1 - p0, p2 - p0);
    if (fallbackNormal.lengthSquared() > 1e-12f) {
        fallbackNormal = fallbackNormal.normalized();
    } else {
        fallbackNormal = Vec3(0.0f, 1.0f, 0.0f);
    }

    const FaceVertexRef verts[3] = {a, b, c};
    for (int i = 0; i < 3; ++i) {
        const Vec3& p = positions[static_cast<std::size_t>(verts[i].vIndex)];
        const Vec3 n = (verts[i].vnIndex >= 0)
            ? normals[static_cast<std::size_t>(verts[i].vnIndex)]
            : fallbackNormal;
        const Vec2 uv = (verts[i].vtIndex >= 0)
            ? texCoords[static_cast<std::size_t>(verts[i].vtIndex)]
            : Vec2(0.0f, 0.0f);

        mesh.positions.push_back(p.x);
        mesh.positions.push_back(p.y);
        mesh.positions.push_back(p.z);

        mesh.normals.push_back(n.x);
        mesh.normals.push_back(n.y);
        mesh.normals.push_back(n.z);

        mesh.texCoords.push_back(uv.x);
        mesh.texCoords.push_back(uv.y);
    }
}

float cross2D(const Vec2D& a, const Vec2D& b, const Vec2D& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool pointInTriangle2D(const Vec2D& p, const Vec2D& a, const Vec2D& b, const Vec2D& c) {
    const float c1 = cross2D(a, b, p);
    const float c2 = cross2D(b, c, p);
    const float c3 = cross2D(c, a, p);
    const float eps = -1e-6f;
    return (c1 >= eps && c2 >= eps && c3 >= eps);
}

// Triangulacao ear-clipping em 2D projetada no plano ortogonal ao eixo dominante da normal de Newell.
// Trata corretamente n-gonos concavos (paredes com janelas/arcos) preservando winding CCW original.
void triangulatePolygon(
    ObjMesh& mesh,
    const std::vector<FaceVertexRef>& poly,
    const std::vector<Vec3>& positions,
    const std::vector<Vec2>& texCoords,
    const std::vector<Vec3>& normals
) {
    const std::size_t n = poly.size();
    if (n < 3u) {
        return;
    }
    if (n == 3u) {
        emitTriangle(mesh, poly[0], poly[1], poly[2], positions, texCoords, normals);
        return;
    }
    if (n == 4u) {
        emitTriangle(mesh, poly[0], poly[1], poly[2], positions, texCoords, normals);
        emitTriangle(mesh, poly[0], poly[2], poly[3], positions, texCoords, normals);
        return;
    }

    // Normal media do poligono pelo metodo de Newell
    Vec3 polyNormal(0.0f, 0.0f, 0.0f);
    for (std::size_t i = 0; i < n; ++i) {
        const Vec3& curr = positions[static_cast<std::size_t>(poly[i].vIndex)];
        const Vec3& next = positions[static_cast<std::size_t>(poly[(i + 1u) % n].vIndex)];
        polyNormal.x += (curr.y - next.y) * (curr.z + next.z);
        polyNormal.y += (curr.z - next.z) * (curr.x + next.x);
        polyNormal.z += (curr.x - next.x) * (curr.y + next.y);
    }

    const float ax = std::fabs(polyNormal.x);
    const float ay = std::fabs(polyNormal.y);
    const float az = std::fabs(polyNormal.z);

    std::vector<Vec2D> proj(n);
    for (std::size_t i = 0; i < n; ++i) {
        const Vec3& p = positions[static_cast<std::size_t>(poly[i].vIndex)];
        if (ax >= ay && ax >= az) {
            proj[i] = Vec2D(p.y, p.z);
        } else if (ay >= ax && ay >= az) {
            proj[i] = Vec2D(p.z, p.x);
        } else {
            proj[i] = Vec2D(p.x, p.y);
        }
    }

    // Determina orientacao 2D (area assinada) para garantir orelhas convexas consistentes
    float signedArea2 = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        const Vec2D& p0 = proj[i];
        const Vec2D& p1 = proj[(i + 1u) % n];
        signedArea2 += (p0.x * p1.y - p1.x * p0.y);
    }
    if (std::fabs(signedArea2) < 1e-8f) {
        // Poligono degenerado: fallback seguro em leque
        for (std::size_t i = 1u; i + 1u < n; ++i) {
            emitTriangle(mesh, poly[0], poly[i], poly[i + 1u], positions, texCoords, normals);
        }
        return;
    }

    const bool flip2D = (signedArea2 < 0.0f);
    if (flip2D) {
        for (std::size_t i = 0; i < n; ++i) {
            proj[i].x = -proj[i].x;
        }
    }

    std::vector<std::size_t> remaining(n);
    for (std::size_t i = 0; i < n; ++i) {
        remaining[i] = i;
    }

    std::size_t guard = n * n;
    while (remaining.size() > 3u && guard > 0u) {
        --guard;
        bool earFound = false;
        const std::size_t m = remaining.size();

        for (std::size_t i = 0; i < m; ++i) {
            const std::size_t idxPrev = remaining[(i + m - 1u) % m];
            const std::size_t idxCurr = remaining[i];
            const std::size_t idxNext = remaining[(i + 1u) % m];

            const Vec2D& a = proj[idxPrev];
            const Vec2D& b = proj[idxCurr];
            const Vec2D& c = proj[idxNext];

            // Orelha precisa ser estritamente convexa em 2D
            if (cross2D(a, b, c) <= 1e-7f) {
                continue;
            }

            bool containsOther = false;
            for (std::size_t j = 0; j < m; ++j) {
                const std::size_t idxTest = remaining[j];
                if (idxTest == idxPrev || idxTest == idxCurr || idxTest == idxNext) {
                    continue;
                }
                const Vec2D& pt = proj[idxTest];
                // Ignora vertices coincidentes em 2D
                const float dA = (pt.x - a.x) * (pt.x - a.x) + (pt.y - a.y) * (pt.y - a.y);
                const float dB = (pt.x - b.x) * (pt.x - b.x) + (pt.y - b.y) * (pt.y - b.y);
                const float dC = (pt.x - c.x) * (pt.x - c.x) + (pt.y - c.y) * (pt.y - c.y);
                if (dA < 1e-10f || dB < 1e-10f || dC < 1e-10f) {
                    continue;
                }
                if (pointInTriangle2D(pt, a, b, c)) {
                    containsOther = true;
                    break;
                }
            }

            if (!containsOther) {
                // Emite preservando a ordem original (idxPrev, idxCurr, idxNext) do OBJ
                emitTriangle(mesh, poly[idxPrev], poly[idxCurr], poly[idxNext], positions, texCoords, normals);
                remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(i));
                earFound = true;
                break;
            }
        }

        if (!earFound) {
            // Fallback seguro caso a geometria tenha auto-intersecao/colinearidade extrema
            for (std::size_t i = 1u; i + 1u < remaining.size(); ++i) {
                emitTriangle(
                    mesh,
                    poly[remaining[0]],
                    poly[remaining[i]],
                    poly[remaining[i + 1u]],
                    positions,
                    texCoords,
                    normals
                );
            }
            return;
        }
    }

    if (remaining.size() == 3u) {
        emitTriangle(
            mesh,
            poly[remaining[0]],
            poly[remaining[1]],
            poly[remaining[2]],
            positions,
            texCoords,
            normals
        );
    }
}

void finalizeMeshBounds(ObjMesh& mesh, bool recenterToBase) {
    if (mesh.positions.size() < 3u) {
        mesh.boundsMin = Vec3(0.0f, 0.0f, 0.0f);
        mesh.boundsMax = Vec3(0.0f, 0.0f, 0.0f);
        return;
    }

    Vec3 minP(mesh.positions[0], mesh.positions[1], mesh.positions[2]);
    Vec3 maxP = minP;
    for (std::size_t i = 3u; i + 2u < mesh.positions.size(); i += 3u) {
        const float x = mesh.positions[i];
        const float y = mesh.positions[i + 1u];
        const float z = mesh.positions[i + 2u];
        if (x < minP.x) minP.x = x;
        if (y < minP.y) minP.y = y;
        if (z < minP.z) minP.z = z;
        if (x > maxP.x) maxP.x = x;
        if (y > maxP.y) maxP.y = y;
        if (z > maxP.z) maxP.z = z;
    }

    if (recenterToBase) {
        const float cx = 0.5f * (minP.x + maxP.x);
        const float baseY = minP.y;
        const float cz = 0.5f * (minP.z + maxP.z);
        for (std::size_t i = 0u; i + 2u < mesh.positions.size(); i += 3u) {
            mesh.positions[i] -= cx;
            mesh.positions[i + 1u] -= baseY;
            mesh.positions[i + 2u] -= cz;
        }
        minP.x -= cx;
        maxP.x -= cx;
        minP.y -= baseY;
        maxP.y -= baseY;
        minP.z -= cz;
        maxP.z -= cz;
    }

    mesh.boundsMin = minP;
    mesh.boundsMax = maxP;
}

} // namespace

bool loadObjPack(
    const std::string& path,
    ObjPack& outPack,
    bool recenterEachObjectToBase,
    std::string* outError
) {
    outPack.meshes.clear();

    std::ifstream file(path.c_str(), std::ios::in);
    if (!file.is_open()) {
        if (outError != nullptr) {
            *outError = "Nao foi possivel abrir o arquivo OBJ: " + path;
        }
        return false;
    }

    std::vector<Vec3> positions;
    std::vector<Vec2> texCoords;
    std::vector<Vec3> normals;
    positions.reserve(16384u);
    texCoords.reserve(16384u);
    normals.reserve(4096u);

    ObjMesh currentMesh;
    currentMesh.name = "default";
    std::vector<FaceVertexRef> facePoly;
    facePoly.reserve(36u);

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        // Remove \r de finais CRLF
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const char* p = line.c_str();
        while (*p == ' ' || *p == '\t') {
            ++p;
        }
        if (*p == '\0' || *p == '#') {
            continue;
        }

        if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
            char* end1 = nullptr;
            char* end2 = nullptr;
            char* end3 = nullptr;
            const float x = std::strtof(p + 2, &end1);
            const float y = std::strtof(end1, &end2);
            const float z = std::strtof(end2, &end3);
            if (end3 != end2 && isFiniteFloat(x) && isFiniteFloat(y) && isFiniteFloat(z)) {
                positions.push_back(Vec3(x, y, z));
            }
        } else if (p[0] == 'v' && p[1] == 't' && (p[2] == ' ' || p[2] == '\t')) {
            char* end1 = nullptr;
            char* end2 = nullptr;
            const float u = std::strtof(p + 3, &end1);
            const float v = std::strtof(end1, &end2);
            if (end2 != end1 && isFiniteFloat(u) && isFiniteFloat(v)) {
                texCoords.push_back(Vec2(u, v));
            }
        } else if (p[0] == 'v' && p[1] == 'n' && (p[2] == ' ' || p[2] == '\t')) {
            char* end1 = nullptr;
            char* end2 = nullptr;
            char* end3 = nullptr;
            const float nx = std::strtof(p + 3, &end1);
            const float ny = std::strtof(end1, &end2);
            const float nz = std::strtof(end2, &end3);
            if (end3 != end2 && isFiniteFloat(nx) && isFiniteFloat(ny) && isFiniteFloat(nz)) {
                Vec3 n(nx, ny, nz);
                if (n.lengthSquared() > 1e-12f) {
                    n = n.normalized();
                } else {
                    n = Vec3(0.0f, 1.0f, 0.0f);
                }
                normals.push_back(n);
            }
        } else if (p[0] == 'o' && (p[1] == ' ' || p[1] == '\t')) {
            if (!currentMesh.empty()) {
                finalizeMeshBounds(currentMesh, recenterEachObjectToBase);
                outPack.meshes.push_back(std::move(currentMesh));
                currentMesh = ObjMesh();
            }
            const char* nameStart = p + 2;
            while (*nameStart == ' ' || *nameStart == '\t') {
                ++nameStart;
            }
            currentMesh.name = (*nameStart != '\0') ? std::string(nameStart) : std::string("object");
        } else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            facePoly.clear();
            const char* cur = p + 2;
            while (*cur != '\0') {
                while (*cur == ' ' || *cur == '\t') {
                    ++cur;
                }
                if (*cur == '\0') {
                    break;
                }
                const char* tokStart = cur;
                while (*cur != '\0' && *cur != ' ' && *cur != '\t') {
                    ++cur;
                }
                FaceVertexRef ref;
                if (parseFaceToken(tokStart, cur, positions.size(), texCoords.size(), normals.size(), ref)) {
                    facePoly.push_back(ref);
                }
            }
            if (facePoly.size() >= 3u) {
                triangulatePolygon(currentMesh, facePoly, positions, texCoords, normals);
            }
        }
    }

    if (!currentMesh.empty()) {
        finalizeMeshBounds(currentMesh, recenterEachObjectToBase);
        outPack.meshes.push_back(std::move(currentMesh));
    }

    if (outPack.meshes.empty()) {
        if (outError != nullptr) {
            *outError = "Nenhuma malha triangular valida encontrada em: " + path;
        }
        return false;
    }

    return true;
}

bool hasValidNormalizedUVs(const ObjMesh& mesh, float margin) {
    if (mesh.texCoords.empty()) {
        return false;
    }
    const float lo = -margin;
    const float hi = 1.0f + margin;
    for (std::size_t i = 0; i < mesh.texCoords.size(); ++i) {
        const float v = mesh.texCoords[i];
        if (!isFiniteFloat(v) || v < lo || v > hi) {
            return false;
        }
    }
    return true;
}

void mergeOverlappingObjMeshes(
    ObjPack& pack,
    float xzPadding,
    bool recenterEachToBase
) {
    const std::size_t n = pack.meshes.size();
    if (n <= 1u) {
        if (n == 1u && recenterEachToBase) {
            finalizeMeshBounds(pack.meshes[0], true);
        }
        return;
    }

    std::vector<std::size_t> parent(n);
    for (std::size_t i = 0; i < n; ++i) {
        parent[i] = i;
    }

    auto findRoot = [&parent](std::size_t a) {
        while (parent[a] != a) {
            parent[a] = parent[parent[a]];
            a = parent[a];
        }
        return a;
    };

    const float pad = (xzPadding > 0.0f) ? xzPadding : 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        const ObjMesh& a = pack.meshes[i];
        if (a.empty()) {
            continue;
        }
        for (std::size_t j = i + 1u; j < n; ++j) {
            const ObjMesh& b = pack.meshes[j];
            if (b.empty()) {
                continue;
            }
            const bool overlapX = (a.boundsMin.x <= b.boundsMax.x + pad) && (a.boundsMax.x + pad >= b.boundsMin.x);
            const bool overlapZ = (a.boundsMin.z <= b.boundsMax.z + pad) && (a.boundsMax.z + pad >= b.boundsMin.z);
            if (overlapX && overlapZ) {
                const std::size_t ra = findRoot(i);
                const std::size_t rb = findRoot(j);
                if (ra != rb) {
                    parent[rb] = ra;
                }
            }
        }
    }

    // Mapeia cada raiz para um indice sequencial de malha unificada
    std::vector<int> rootToOut(n, -1);
    std::vector<ObjMesh> merged;
    merged.reserve(n);

    for (std::size_t i = 0; i < n; ++i) {
        if (pack.meshes[i].empty()) {
            continue;
        }
        const std::size_t r = findRoot(i);
        if (rootToOut[r] < 0) {
            rootToOut[r] = static_cast<int>(merged.size());
            ObjMesh m;
            m.name = pack.meshes[r].name;
            merged.push_back(std::move(m));
        }
        ObjMesh& dst = merged[static_cast<std::size_t>(rootToOut[r])];
        const ObjMesh& src = pack.meshes[i];
        dst.positions.insert(dst.positions.end(), src.positions.begin(), src.positions.end());
        dst.normals.insert(dst.normals.end(), src.normals.begin(), src.normals.end());
        dst.texCoords.insert(dst.texCoords.end(), src.texCoords.begin(), src.texCoords.end());
    }

    for (std::size_t i = 0; i < merged.size(); ++i) {
        finalizeMeshBounds(merged[i], recenterEachToBase);
    }

    pack.meshes.swap(merged);
}

} // namespace paw
