#include "assets/TrueTypeFont.h"

#include <cstdio>
#include <fstream>
#include <iterator>

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"

namespace paw {

TrueTypeFont::TrueTypeFont()
    : glyphs_(), atlasPixels_(), ascent_(0.0f), descent_(0.0f),
      lineHeight_(0.0f), loaded_(false) {
    setFallbackMetrics();
}

void TrueTypeFont::reset() {
    glyphs_.fill(TrueTypeGlyph());
    atlasPixels_.clear();
    loaded_ = false;
    setFallbackMetrics();
}

void TrueTypeFont::setFallbackMetrics() {
    ascent_ = 36.0f;
    descent_ = -12.0f;
    lineHeight_ = 56.0f;
    for (int i = 0; i < kGlyphCount; ++i) {
        glyphs_[static_cast<std::size_t>(i)].advance =
            (i == (' ' - kFirstCodepoint)) ? 15.0f : 28.0f;
    }
}

bool TrueTypeFont::loadFile(const std::string& path) {
    reset();

    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input) {
        return false;
    }
    const std::vector<unsigned char> data(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (data.empty()) {
        return false;
    }

    atlasPixels_.assign(static_cast<std::size_t>(kAtlasWidth) *
                            static_cast<std::size_t>(kAtlasHeight),
                        0u);
    std::array<stbtt_bakedchar, kGlyphCount> baked;
    baked.fill(stbtt_bakedchar());
    const int rows = stbtt_BakeFontBitmap(
        &data[0], 0, static_cast<float>(kBakePixelHeight), &atlasPixels_[0],
        kAtlasWidth, kAtlasHeight, kFirstCodepoint, kGlyphCount, &baked[0]);
    if (rows <= 0) {
        reset();
        return false;
    }

    stbtt_fontinfo fontInfo;
    if (!stbtt_InitFont(&fontInfo, &data[0],
                        stbtt_GetFontOffsetForIndex(&data[0], 0))) {
        reset();
        return false;
    }
    int ascent = 0;
    int descent = 0;
    int lineGap = 0;
    stbtt_GetFontVMetrics(&fontInfo, &ascent, &descent, &lineGap);
    const float scale = stbtt_ScaleForPixelHeight(
        &fontInfo, static_cast<float>(kBakePixelHeight));
    ascent_ = static_cast<float>(ascent) * scale;
    descent_ = static_cast<float>(descent) * scale;
    lineHeight_ = static_cast<float>(ascent - descent + lineGap) * scale;
    if (lineHeight_ <= 0.0f) {
        lineHeight_ = static_cast<float>(kBakePixelHeight);
    }

    for (int i = 0; i < kGlyphCount; ++i) {
        const stbtt_bakedchar& src = baked[static_cast<std::size_t>(i)];
        TrueTypeGlyph& dst = glyphs_[static_cast<std::size_t>(i)];
        dst.x0 = static_cast<int>(src.x0);
        dst.y0 = static_cast<int>(src.y0);
        dst.x1 = static_cast<int>(src.x1);
        dst.y1 = static_cast<int>(src.y1);
        dst.xOffset = src.xoff;
        dst.yOffset = src.yoff;
        dst.advance = src.xadvance;
    }
    loaded_ = true;
    return true;
}

bool TrueTypeFont::loadDefault() {
    static const char* const kFontPaths[] = {
        "assets/fonts/NotoSans-Regular.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Verdana.ttf"
    };
    for (std::size_t i = 0; i < sizeof(kFontPaths) / sizeof(kFontPaths[0]); ++i) {
        if (loadFile(kFontPaths[i])) {
            return true;
        }
    }
    std::fprintf(stderr,
                 "[Font] Aviso: nenhuma fonte TrueType legivel foi encontrada; "
                 "usando metricas seguras de fallback.\n");
    reset();
    return false;
}

std::uint32_t TrueTypeFont::nextCodepoint(const char*& text) {
    const unsigned char first = static_cast<unsigned char>(*text);
    if (first < 0x80u) {
        ++text;
        return first;
    }
    if ((first & 0xE0u) == 0xC0u && text[1] != '\0') {
        const unsigned char second = static_cast<unsigned char>(text[1]);
        text += 2;
        return ((first & 0x1Fu) << 6) | (second & 0x3Fu);
    }
    if ((first & 0xF0u) == 0xE0u && text[1] != '\0' && text[2] != '\0') {
        const unsigned char second = static_cast<unsigned char>(text[1]);
        const unsigned char third = static_cast<unsigned char>(text[2]);
        text += 3;
        return ((first & 0x0Fu) << 12) | ((second & 0x3Fu) << 6) |
               (third & 0x3Fu);
    }
    ++text;
    return static_cast<std::uint32_t>('?');
}

const TrueTypeGlyph& TrueTypeFont::glyph(std::uint32_t codepoint) const {
    if (codepoint < static_cast<std::uint32_t>(kFirstCodepoint) ||
        codepoint >= static_cast<std::uint32_t>(kFirstCodepoint + kGlyphCount)) {
        codepoint = static_cast<std::uint32_t>('?');
    }
    return glyphs_[static_cast<std::size_t>(codepoint - kFirstCodepoint)];
}

float TrueTypeFont::measure(const char* utf8Text, float pixelHeight) const {
    if (utf8Text == nullptr || pixelHeight <= 0.0f) {
        return 0.0f;
    }
    const float scale = pixelHeight / static_cast<float>(kBakePixelHeight);
    float width = 0.0f;
    const char* cursor = utf8Text;
    while (*cursor != '\0') {
        width += glyph(nextCodepoint(cursor)).advance * scale;
    }
    return width;
}

} // namespace paw
