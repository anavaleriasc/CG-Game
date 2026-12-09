#include "assets/ImageLoader.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

#define STBI_ONLY_JPEG
#define STBI_FAILURE_USERMSG
#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"

namespace paw {

namespace {

std::uint16_t readU16LE(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(p[0]) |
        (static_cast<std::uint16_t>(p[1]) << 8u)
    );
}

std::uint32_t readU32LE(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8u) |
           (static_cast<std::uint32_t>(p[2]) << 16u) |
           (static_cast<std::uint32_t>(p[3]) << 24u);
}

std::int32_t readI32LE(const std::uint8_t* p) {
    return static_cast<std::int32_t>(readU32LE(p));
}

} // namespace

bool loadBmp24(const std::string& path, ImageData& outImage, std::string* outError) {
    outImage = ImageData();

    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open()) {
        if (outError != nullptr) {
            *outError = "Nao foi possivel abrir textura BMP: " + path;
        }
        return false;
    }

    std::uint8_t header[54];
    file.read(reinterpret_cast<char*>(header), 54);
    if (!file || file.gcount() != 54) {
        if (outError != nullptr) {
            *outError = "Cabecalho BMP incompleto em: " + path;
        }
        return false;
    }

    if (header[0] != 'B' || header[1] != 'M') {
        if (outError != nullptr) {
            *outError = "Assinatura BMP invalida em: " + path;
        }
        return false;
    }

    const std::uint32_t pixelOffset = readU32LE(header + 10);
    const std::uint32_t dibSize = readU32LE(header + 14);
    const std::int32_t rawW = readI32LE(header + 18);
    const std::int32_t rawH = readI32LE(header + 22);
    const std::uint16_t planes = readU16LE(header + 26);
    const std::uint16_t bpp = readU16LE(header + 28);
    const std::uint32_t compression = readU32LE(header + 30);

    const bool topDown = (rawH < 0);
    const int width = rawW;
    const int height = topDown ? -rawH : rawH;

    if (dibSize < 40u || planes != 1u || (bpp != 24u && bpp != 32u) || compression != 0u ||
        width <= 0 || height <= 0 || width > 4096 || height > 4096 || pixelOffset < 54u) {
        if (outError != nullptr) {
            *outError = "Formato BMP nao suportado ou corrompido em: " + path;
        }
        return false;
    }

    const std::size_t bytesPerPixel = static_cast<std::size_t>(bpp / 8u);
    const std::size_t rowStride = ((static_cast<std::size_t>(width) * bytesPerPixel + 3u) / 4u) * 4u;

    file.seekg(static_cast<std::streamoff>(pixelOffset), std::ios::beg);
    if (!file) {
        if (outError != nullptr) {
            *outError = "Offset de pixels BMP invalido em: " + path;
        }
        return false;
    }

    std::vector<std::uint8_t> rowBuf(rowStride);
    outImage.width = width;
    outImage.height = height;
    outImage.rgb.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u);

    for (int y = 0; y < height; ++y) {
        file.read(reinterpret_cast<char*>(&rowBuf[0]), static_cast<std::streamsize>(rowStride));
        if (!file || static_cast<std::size_t>(file.gcount()) != rowStride) {
            outImage = ImageData();
            if (outError != nullptr) {
                *outError = "Dados de pixels BMP truncados em: " + path;
            }
            return false;
        }

        const int dstRow = topDown ? (height - 1 - y) : y;
        std::uint8_t* dst = &outImage.rgb[static_cast<std::size_t>(dstRow) * static_cast<std::size_t>(width) * 3u];
        for (int x = 0; x < width; ++x) {
            const std::size_t s = static_cast<std::size_t>(x) * bytesPerPixel;
            dst[static_cast<std::size_t>(x) * 3u + 0u] = rowBuf[s + 2u]; // R
            dst[static_cast<std::size_t>(x) * 3u + 1u] = rowBuf[s + 1u]; // G
            dst[static_cast<std::size_t>(x) * 3u + 2u] = rowBuf[s + 0u]; // B
        }
    }

    return true;
}

bool loadJpeg24(const std::string& path, ImageData& outImage, std::string* outError) {
    outImage = ImageData();

    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open()) {
        if (outError != nullptr) {
            *outError = "Nao foi possivel abrir textura JPEG: " + path;
        }
        return false;
    }

    std::uint8_t signature[2] = {0u, 0u};
    file.read(reinterpret_cast<char*>(signature), 2);
    if (!file || signature[0] != 0xFFu || signature[1] != 0xD8u) {
        if (outError != nullptr) {
            *outError = "Assinatura JPEG invalida em: " + path;
        }
        return false;
    }

    int width = 0;
    int height = 0;
    int sourceComponents = 0;
    if (stbi_info(path.c_str(), &width, &height, &sourceComponents) == 0) {
        if (outError != nullptr) {
            const char* reason = stbi_failure_reason();
            *outError = "JPEG invalido em " + path + ": " +
                ((reason != nullptr) ? reason : "falha de decodificacao");
        }
        return false;
    }
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) {
        if (outError != nullptr) {
            *outError = "Dimensoes JPEG fora do limite suportado em: " + path;
        }
        return false;
    }

    int decodedWidth = 0;
    int decodedHeight = 0;
    int decodedComponents = 0;
    stbi_uc* decoded = stbi_load(
        path.c_str(), &decodedWidth, &decodedHeight, &decodedComponents, 3
    );
    if (decoded == nullptr || decodedWidth != width || decodedHeight != height) {
        if (decoded != nullptr) {
            stbi_image_free(decoded);
        }
        if (outError != nullptr) {
            const char* reason = stbi_failure_reason();
            *outError = "Falha ao decodificar JPEG " + path + ": " +
                ((reason != nullptr) ? reason : "dimensoes inconsistentes");
        }
        return false;
    }

    const std::size_t rowBytes = static_cast<std::size_t>(width) * 3u;
    outImage.width = width;
    outImage.height = height;
    outImage.rgb.resize(rowBytes * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        const std::size_t sourceOffset = static_cast<std::size_t>(y) * rowBytes;
        const std::size_t destinationOffset =
            static_cast<std::size_t>(height - 1 - y) * rowBytes;
        std::copy(
            decoded + sourceOffset,
            decoded + sourceOffset + rowBytes,
            outImage.rgb.begin() + static_cast<std::ptrdiff_t>(destinationOffset)
        );
    }
    stbi_image_free(decoded);
    if (!outImage.valid()) {
        outImage = ImageData();
        if (outError != nullptr) {
            *outError = "Buffer RGB JPEG inconsistente em: " + path;
        }
        return false;
    }
    return true;
}

ImageData createFallbackHousePalette() {
    ImageData img;
    img.width = 64;
    img.height = 64;
    img.rgb.resize(64u * 64u * 3u);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const std::size_t idx = (static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 3u;
            // Base neutra pastel para fallback seguro caso a textura do pack falte
            const bool bottomLeft = (y < 13 && x < 13);
            img.rgb[idx + 0u] = bottomLeft ? 245u : static_cast<std::uint8_t>(215 + (x / 2));
            img.rgb[idx + 1u] = bottomLeft ? 245u : static_cast<std::uint8_t>(200 + (y / 2));
            img.rgb[idx + 2u] = bottomLeft ? 245u : static_cast<std::uint8_t>(185 + ((x + y) / 4));
        }
    }
    return img;
}

bool loadBmp32Rgba(const std::string& path, ImageDataRgba& outImage, std::string* outError) {
    outImage = ImageDataRgba();

    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open()) {
        if (outError != nullptr) {
            *outError = "Nao foi possivel abrir textura BMP RGBA: " + path;
        }
        return false;
    }

    std::uint8_t header[54];
    file.read(reinterpret_cast<char*>(header), 54);
    if (!file || file.gcount() != 54) {
        if (outError != nullptr) {
            *outError = "Cabecalho BMP incompleto em: " + path;
        }
        return false;
    }

    if (header[0] != 'B' || header[1] != 'M') {
        if (outError != nullptr) {
            *outError = "Assinatura BMP invalida em: " + path;
        }
        return false;
    }

    const std::uint32_t pixelOffset = readU32LE(header + 10);
    const std::uint32_t dibSize = readU32LE(header + 14);
    const std::int32_t rawW = readI32LE(header + 18);
    const std::int32_t rawH = readI32LE(header + 22);
    const std::uint16_t planes = readU16LE(header + 26);
    const std::uint16_t bpp = readU16LE(header + 28);
    const std::uint32_t compression = readU32LE(header + 30);

    const bool topDown = (rawH < 0);
    const int width = rawW;
    const int height = topDown ? -rawH : rawH;

    if (dibSize < 40u || planes != 1u || (bpp != 24u && bpp != 32u) || compression != 0u ||
        width <= 0 || height <= 0 || width > 4096 || height > 4096 || pixelOffset < 54u) {
        if (outError != nullptr) {
            *outError = "Formato BMP RGBA nao suportado ou corrompido em: " + path;
        }
        return false;
    }

    const std::size_t bytesPerPixel = static_cast<std::size_t>(bpp / 8u);
    const std::size_t rowStride = ((static_cast<std::size_t>(width) * bytesPerPixel + 3u) / 4u) * 4u;

    file.seekg(static_cast<std::streamoff>(pixelOffset), std::ios::beg);
    if (!file) {
        if (outError != nullptr) {
            *outError = "Offset de pixels BMP invalido em: " + path;
        }
        return false;
    }

    std::vector<std::uint8_t> rowBuf(rowStride);
    outImage.width = width;
    outImage.height = height;
    outImage.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);

    for (int y = 0; y < height; ++y) {
        file.read(reinterpret_cast<char*>(&rowBuf[0]), static_cast<std::streamsize>(rowStride));
        if (!file || static_cast<std::size_t>(file.gcount()) != rowStride) {
            outImage = ImageDataRgba();
            if (outError != nullptr) {
                *outError = "Dados de pixels BMP truncados em: " + path;
            }
            return false;
        }

        const int dstRow = topDown ? (height - 1 - y) : y;
        std::uint8_t* dst = &outImage.rgba[static_cast<std::size_t>(dstRow) * static_cast<std::size_t>(width) * 4u];
        for (int x = 0; x < width; ++x) {
            const std::size_t s = static_cast<std::size_t>(x) * bytesPerPixel;
            dst[static_cast<std::size_t>(x) * 4u + 0u] = rowBuf[s + 2u]; // R
            dst[static_cast<std::size_t>(x) * 4u + 1u] = rowBuf[s + 1u]; // G
            dst[static_cast<std::size_t>(x) * 4u + 2u] = rowBuf[s + 0u]; // B
            dst[static_cast<std::size_t>(x) * 4u + 3u] = (bpp == 32u) ? rowBuf[s + 3u] : 255u;
        }
    }

    return true;
}

bool saveBmp24(
    const std::string& path,
    int width,
    int height,
    const std::uint8_t* rgbBottomUp,
    std::string* outError
) {
    if (width <= 0 || height <= 0 || rgbBottomUp == nullptr) {
        if (outError != nullptr) {
            *outError = "Parametros invalidos ao salvar BMP: " + path;
        }
        return false;
    }

    std::ofstream file(path.c_str(), std::ios::binary | std::ios::out);
    if (!file.is_open()) {
        if (outError != nullptr) {
            *outError = "Nao foi possivel criar arquivo BMP: " + path;
        }
        return false;
    }

    const std::uint32_t rowStride = (static_cast<std::uint32_t>(width) * 3u + 3u) & ~3u;
    const std::uint32_t pixelBytes = rowStride * static_cast<std::uint32_t>(height);
    const std::uint32_t fileSize = 54u + pixelBytes;

    std::uint8_t header[54];
    for (int i = 0; i < 54; ++i) {
        header[i] = 0u;
    }
    header[0] = 'B';
    header[1] = 'M';
    header[2] = static_cast<std::uint8_t>(fileSize & 0xFFu);
    header[3] = static_cast<std::uint8_t>((fileSize >> 8u) & 0xFFu);
    header[4] = static_cast<std::uint8_t>((fileSize >> 16u) & 0xFFu);
    header[5] = static_cast<std::uint8_t>((fileSize >> 24u) & 0xFFu);
    header[10] = 54u;
    header[14] = 40u;
    header[18] = static_cast<std::uint8_t>(width & 0xFF);
    header[19] = static_cast<std::uint8_t>((width >> 8) & 0xFF);
    header[20] = static_cast<std::uint8_t>((width >> 16) & 0xFF);
    header[21] = static_cast<std::uint8_t>((width >> 24) & 0xFF);
    header[22] = static_cast<std::uint8_t>(height & 0xFF);
    header[23] = static_cast<std::uint8_t>((height >> 8) & 0xFF);
    header[24] = static_cast<std::uint8_t>((height >> 16) & 0xFF);
    header[25] = static_cast<std::uint8_t>((height >> 24) & 0xFF);
    header[26] = 1u;
    header[28] = 24u;
    header[34] = static_cast<std::uint8_t>(pixelBytes & 0xFFu);
    header[35] = static_cast<std::uint8_t>((pixelBytes >> 8u) & 0xFFu);
    header[36] = static_cast<std::uint8_t>((pixelBytes >> 16u) & 0xFFu);
    header[37] = static_cast<std::uint8_t>((pixelBytes >> 24u) & 0xFFu);

    file.write(reinterpret_cast<const char*>(header), 54);
    std::vector<std::uint8_t> row(rowStride, 0u);
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* src = rgbBottomUp + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 3u;
        for (int x = 0; x < width; ++x) {
            row[static_cast<std::size_t>(x) * 3u + 0u] = src[static_cast<std::size_t>(x) * 3u + 2u];
            row[static_cast<std::size_t>(x) * 3u + 1u] = src[static_cast<std::size_t>(x) * 3u + 1u];
            row[static_cast<std::size_t>(x) * 3u + 2u] = src[static_cast<std::size_t>(x) * 3u + 0u];
        }
        file.write(reinterpret_cast<const char*>(&row[0]), static_cast<std::streamsize>(rowStride));
    }

    if (!file) {
        if (outError != nullptr) {
            *outError = "Erro ao gravar dados do arquivo BMP: " + path;
        }
        return false;
    }
    return true;
}

ImageData createFallbackTerrainTexture(int kind) {
    ImageData img;
    img.width = 64;
    img.height = 64;
    img.rgb.resize(64u * 64u * 3u);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const unsigned int h = (static_cast<unsigned int>(x * 73 + y * 151) ^ static_cast<unsigned int>(x * y * 17)) & 31u;
            const int jitter = static_cast<int>(h) - 16;
            int r = 145;
            int g = 179;
            int b = 107;
            if (kind == 0) { // Asphalt #64666F
                r = 100 + jitter / 3;
                g = 102 + jitter / 3;
                b = 111 + jitter / 3;
            } else if (kind == 1) { // Sidewalk #D7CEC0 with subtle joint
                const bool seam = (y == 0 || y == 32 || x == 0);
                r = (seam ? 182 : 215) + jitter / 4;
                g = (seam ? 174 : 206) + jitter / 4;
                b = (seam ? 162 : 192) + jitter / 4;
            } else if (kind == 2) { // Grass #5B8043 (gramado mais escuro)
                r = 91 + jitter / 3;
                g = 128 + jitter / 3;
                b = 67 + jitter / 4;
            } else { // Driveway / patio stone #C6BCB0
                const bool seam = (y % 16 == 0 || ((x + (y / 16) * 8) % 32 == 0));
                r = (seam ? 166 : 198) + jitter / 4;
                g = (seam ? 156 : 188) + jitter / 4;
                b = (seam ? 144 : 176) + jitter / 4;
            }
            const std::size_t idx = (static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 3u;
            img.rgb[idx + 0u] = static_cast<std::uint8_t>((r < 0) ? 0 : ((r > 255) ? 255 : r));
            img.rgb[idx + 1u] = static_cast<std::uint8_t>((g < 0) ? 0 : ((g > 255) ? 255 : g));
            img.rgb[idx + 2u] = static_cast<std::uint8_t>((b < 0) ? 0 : ((b > 255) ? 255 : b));
        }
    }
    return img;
}

ImageDataRgba createSoftBlobShadowTexture(int size) {
    ImageDataRgba img;
    const int safeSize = (size >= 32 && size <= 512) ? size : 128;
    img.width = safeSize;
    img.height = safeSize;
    img.rgba.resize(static_cast<std::size_t>(safeSize) * static_cast<std::size_t>(safeSize) * 4u);
    const float half = 0.5f * static_cast<float>(safeSize - 1);
    for (int y = 0; y < safeSize; ++y) {
        const float dy = (static_cast<float>(y) - half) / half;
        for (int x = 0; x < safeSize; ++x) {
            const float dx = (static_cast<float>(x) - half) / half;
            const float r = std::sqrt(dx * dx + dy * dy);
            float alpha = 0.0f;
            if (r < 1.0f) {
                const float t = 1.0f - r;
                // Smooth core + soft feathered cartoon rim (zero harsh circular edge)
                alpha = t * t * (3.0f - 2.0f * t);
                alpha = 0.25f * alpha + 0.75f * (alpha * alpha);
            }
            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(safeSize) +
                                     static_cast<std::size_t>(x)) * 4u;
            // Warm cool-navy shadow tint (no pure black!)
            img.rgba[idx + 0u] = 28u;
            img.rgba[idx + 1u] = 34u;
            img.rgba[idx + 2u] = 52u;
            const int aInt = static_cast<int>(alpha * 255.0f + 0.5f);
            img.rgba[idx + 3u] = static_cast<std::uint8_t>((aInt < 0) ? 0 : ((aInt > 255) ? 255 : aInt));
        }
    }
    return img;
}

ImageDataRgba createStylizedCloudTexture(int width, int height) {
    ImageDataRgba img;
    const int w = (width >= 64 && width <= 512) ? width : 256;
    const int h = (height >= 32 && height <= 512) ? height : 128;
    img.width = w;
    img.height = h;
    img.rgba.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u);

    // 5 overlapping cozy cartoon puffs (flat-ish sunlit bottom, fluffy rounded crown)
    struct Puff { float cx, cy, rx, ry; };
    const Puff puffs[5] = {
        {0.26f, 0.42f, 0.19f, 0.26f},
        {0.42f, 0.54f, 0.23f, 0.34f},
        {0.58f, 0.50f, 0.22f, 0.32f},
        {0.74f, 0.41f, 0.18f, 0.24f},
        {0.50f, 0.38f, 0.34f, 0.20f}
    };

    for (int y = 0; y < h; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(h);
        for (int x = 0; x < w; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(w);
            float density = 0.0f;
            for (int i = 0; i < 5; ++i) {
                const float dx = (u - puffs[i].cx) / puffs[i].rx;
                const float dy = (v - puffs[i].cy) / puffs[i].ry;
                const float d2 = dx * dx + dy * dy;
                if (d2 < 1.0f) {
                    const float s = 1.0f - std::sqrt(d2);
                    const float smooth = s * s * (3.0f - 2.0f * s);
                    if (smooth > density) {
                        density = smooth;
                    }
                }
            }
            // Gently flatten cloud base for stylized afternoon look
            if (v < 0.28f) {
                const float baseFade = (v - 0.14f) / 0.14f;
                density *= (baseFade < 0.0f) ? 0.0f : baseFade;
            }
            const float edgeAlpha = (density <= 0.0f) ? 0.0f : ((density > 0.35f) ? 1.0f : (density / 0.35f));
            const float topWarm = (v < 0.25f) ? 0.0f : ((v > 0.85f) ? 1.0f : ((v - 0.25f) / 0.60f));
            // Warm cream top -> soft peach-lavender underbelly
            const int r = static_cast<int>(236.0f + 19.0f * topWarm);
            const int g = static_cast<int>(224.0f + 26.0f * topWarm);
            const int b = static_cast<int>(222.0f + 24.0f * topWarm);
            const int a = static_cast<int>(edgeAlpha * 238.0f + 0.5f);

            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                     static_cast<std::size_t>(x)) * 4u;
            img.rgba[idx + 0u] = static_cast<std::uint8_t>((r > 255) ? 255 : r);
            img.rgba[idx + 1u] = static_cast<std::uint8_t>((g > 255) ? 255 : g);
            img.rgba[idx + 2u] = static_cast<std::uint8_t>((b > 255) ? 255 : b);
            img.rgba[idx + 3u] = static_cast<std::uint8_t>((a < 0) ? 0 : ((a > 255) ? 255 : a));
        }
    }
    return img;
}

} // namespace paw
