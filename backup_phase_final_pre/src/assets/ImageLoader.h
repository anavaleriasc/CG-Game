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

// Carrega arquivos BMP sem compressao (24-bit BGR ou 32-bit BGRA), convertendo para RGB
// em ordem bottom-up pronta para glTexImage2D. Valida limites contra arquivos corrompidos.
bool loadBmp24(const std::string& path, ImageData& outImage, std::string* outError = nullptr);

// Gera uma paleta cozy procedural de fallback (64x64) caso o arquivo de textura esteja ausente.
ImageData createFallbackHousePalette();

} // namespace paw
