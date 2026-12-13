#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace paw {

// Buffer de imagem RGB 24-bit puro em CPU (ZERO dependencia de OpenGL/Windows).
// Linhas armazenadas de baixo para cima (padrao nativo de glTexImage2D / UV v=0 na base).
struct ImageData {
    int width;
    int height;
    std::vector<std::uint8_t> rgb;

    ImageData() : width(0), height(0), rgb() {}

    bool valid() const {
        return width > 0 && height > 0 &&
               rgb.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u;
    }
};

// Buffer de imagem RGBA 32-bit puro em CPU (para sombras suaves e nuvens com canal alfa).
struct ImageDataRgba {
    int width;
    int height;
    std::vector<std::uint8_t> rgba;

    ImageDataRgba() : width(0), height(0), rgba() {}

    bool valid() const {
        return width > 0 && height > 0 &&
               rgba.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    }
};

// Carrega arquivos BMP sem compressao (24-bit BGR ou 32-bit BGRA), convertendo para RGB
// em ordem bottom-up pronta para glTexImage2D. Valida limites contra arquivos corrompidos.
bool loadBmp24(const std::string& path, ImageData& outImage, std::string* outError = nullptr);

// Carrega JPEG em RGB bottom-up, pronto para glTexImage2D.
bool loadJpeg24(const std::string& path, ImageData& outImage, std::string* outError = nullptr);

// Carrega arquivos BMP 32-bit BGRA (ou 24-bit com alfa 255) em ordem bottom-up RGBA.
bool loadBmp32Rgba(const std::string& path, ImageDataRgba& outImage, std::string* outError = nullptr);

// Salva buffer RGB bottom-up (ex.: glReadPixels GL_RGB) como BMP 24-bit sem compressao.
bool saveBmp24(
    const std::string& path,
    int width,
    int height,
    const std::uint8_t* rgbBottomUp,
    std::string* outError = nullptr
);

// Gera uma paleta cozy procedural de fallback (64x64) caso o arquivo de textura esteja ausente.
ImageData createFallbackHousePalette();

// Gera texturas procedurais de fallback em CPU (terreno fosco, sombra radial suave e nuvem).
ImageData createFallbackTerrainTexture(int kind);
ImageDataRgba createSoftBlobShadowTexture(int size = 128);
ImageDataRgba createStylizedCloudTexture(int width = 256, int height = 128);

} // namespace paw
