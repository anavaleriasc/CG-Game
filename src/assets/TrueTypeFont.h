#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace paw {

struct TrueTypeGlyph {
    int x0;
    int y0;
    int x1;
    int y1;
    float xOffset;
    float yOffset;
    float advance;

    TrueTypeGlyph()
        : x0(0), y0(0), x1(0), y1(0), xOffset(0.0f), yOffset(0.0f),
          advance(0.0f) {}
};

class TrueTypeFont {
public:
    static const int kFirstCodepoint = 32;
    static const int kGlyphCount = 224;
    static const int kAtlasWidth = 1024;
    static const int kAtlasHeight = 1024;
    static const int kBakePixelHeight = 48;

    TrueTypeFont();

    bool loadFile(const std::string& path);
    bool loadDefault();
    void reset();

    bool isLoaded() const { return loaded_; }
    float ascent() const { return ascent_; }
    float descent() const { return descent_; }
    float lineHeight() const { return lineHeight_; }
    float measure(const char* utf8Text, float pixelHeight) const;
    const TrueTypeGlyph& glyph(std::uint32_t codepoint) const;
    const std::vector<std::uint8_t>& atlasPixels() const { return atlasPixels_; }

private:
    static std::uint32_t nextCodepoint(const char*& text);
    void setFallbackMetrics();

    std::array<TrueTypeGlyph, kGlyphCount> glyphs_;
    std::vector<std::uint8_t> atlasPixels_;
    float ascent_;
    float descent_;
    float lineHeight_;
    bool loaded_;
};

} // namespace paw
