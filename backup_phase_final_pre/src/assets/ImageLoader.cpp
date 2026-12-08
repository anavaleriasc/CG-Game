#include "assets/ImageLoader.h"

#include <cstdlib>
#include <fstream>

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

} // namespace paw
