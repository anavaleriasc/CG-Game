#include "graphics/HUD.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "graphics/GlPlatform.h"

#include "assets/ImageLoader.h"
#include "assets/TrueTypeFont.h"
#include "core/GameConfig.h"
#include "math/MathTypes.h"

namespace paw {

namespace {

constexpr float kHudPi = 3.14159265f;
char kSmallFontToken;
char kMediumFontToken;
char kSkillBodyFontToken;
char kRecordsSummaryFontToken;

struct HudFontRuntime {
  TrueTypeFont font;
  GLuint fontTexture;
  GLuint initialMenuTexture;
  GLuint secondaryMenuTexture;
  bool initialized;

  HudFontRuntime()
      : font(), fontTexture(0u), initialMenuTexture(0u),
        secondaryMenuTexture(0u), initialized(false) {}
};

HudFontRuntime &fontRuntime() {
  static HudFontRuntime runtime;
  return runtime;
}

float fontPixelHeight(void *font) {
  if (font == &kMediumFontToken) {
    return 24.0f;
  }
  if (font == &kSkillBodyFontToken) {
    return HUD::skillBodyFontPixelHeight();
  }
  if (font == &kRecordsSummaryFontToken) {
    return HUD::recordsSummaryFontPixelHeight();
  }
  return 17.0f;
}

void initializeHudTextures() {
  HudFontRuntime &runtime = fontRuntime();
  if (runtime.initialized || glGetString(GL_VERSION) == nullptr) {
    return;
  }
  runtime.initialized = true;

  if (runtime.font.loadDefault() && runtime.font.isLoaded()) {
    glPushAttrib(GL_TEXTURE_BIT | GL_PIXEL_MODE_BIT);
    glGenTextures(1, &runtime.fontTexture);
    if (runtime.fontTexture != 0u) {
      glBindTexture(GL_TEXTURE_2D, runtime.fontTexture);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, TrueTypeFont::kAtlasWidth,
                   TrueTypeFont::kAtlasHeight, 0, GL_ALPHA, GL_UNSIGNED_BYTE,
                   &runtime.font.atlasPixels()[0]);
    }
    glPopAttrib();
  }

  const auto loadBackdrop = [](const char *path, const char *pageName,
                               GLuint &texture) {
    ImageData image;
    std::string imageError;
    if (!loadJpeg24(path, image, &imageError) || !image.valid()) {
      std::fprintf(stderr,
                   "[HUD] Aviso: fundo %s indisponivel (%s); usando fundo "
                   "solido.\n",
                   pageName, imageError.c_str());
      return;
    }

    glPushAttrib(GL_TEXTURE_BIT | GL_PIXEL_MODE_BIT);
    glGenTextures(1, &texture);
    if (texture != 0u) {
      glBindTexture(GL_TEXTURE_2D, texture);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, image.width, image.height, 0,
                   GL_RGB, GL_UNSIGNED_BYTE, &image.rgb[0]);
    } else {
      std::fprintf(stderr,
                   "[HUD] Aviso: nao foi possivel criar textura do fundo %s; "
                   "usando fundo solido.\n",
                   pageName);
    }
    glPopAttrib();
  };
  loadBackdrop("assets/images/imagem_inicial.jpeg", "inicial",
               runtime.initialMenuTexture);
  loadBackdrop("assets/images/imagem_de_fundo.jpeg", "secundario",
               runtime.secondaryMenuTexture);
}

void shutdownHudTextures() {
  HudFontRuntime &runtime = fontRuntime();
  if (runtime.fontTexture != 0u) {
    glDeleteTextures(1, &runtime.fontTexture);
    runtime.fontTexture = 0u;
  }
  if (runtime.initialMenuTexture != 0u) {
    glDeleteTextures(1, &runtime.initialMenuTexture);
    runtime.initialMenuTexture = 0u;
  }
  if (runtime.secondaryMenuTexture != 0u) {
    glDeleteTextures(1, &runtime.secondaryMenuTexture);
    runtime.secondaryMenuTexture = 0u;
  }
  runtime.initialized = false;
}

void drawTrueTypeStringAtSize(float x, float baselineY, float pixelHeight,
                              const char *text, float r, float g, float b,
                              float alpha = 1.0f) {
  if (text == nullptr || *text == '\0') {
    return;
  }
  HudFontRuntime &runtime = fontRuntime();
  if (runtime.fontTexture == 0u || !runtime.font.isLoaded()) {
    return;
  }

  const float scale =
      pixelHeight / static_cast<float>(TrueTypeFont::kBakePixelHeight);
  const float atlasInvW = 1.0f / static_cast<float>(TrueTypeFont::kAtlasWidth);
  const float atlasInvH = 1.0f / static_cast<float>(TrueTypeFont::kAtlasHeight);
  float penX = x;

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, runtime.fontTexture);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glColor4f(r, g, b, alpha);
  glBegin(GL_QUADS);
  const char *cursor = text;
  while (*cursor != '\0') {
    const unsigned char first = static_cast<unsigned char>(*cursor);
    std::uint32_t codepoint = 0u;
    if (first < 0x80u) {
      codepoint = first;
      ++cursor;
    } else if ((first & 0xE0u) == 0xC0u && cursor[1] != '\0') {
      codepoint = ((first & 0x1Fu) << 6) |
                  (static_cast<unsigned char>(cursor[1]) & 0x3Fu);
      cursor += 2;
    } else if ((first & 0xF0u) == 0xE0u && cursor[1] != '\0' &&
               cursor[2] != '\0') {
      codepoint = ((first & 0x0Fu) << 12) |
                  ((static_cast<unsigned char>(cursor[1]) & 0x3Fu) << 6) |
                  (static_cast<unsigned char>(cursor[2]) & 0x3Fu);
      cursor += 3;
    } else {
      codepoint = static_cast<std::uint32_t>('?');
      ++cursor;
    }

    const TrueTypeGlyph &glyph = runtime.font.glyph(codepoint);
    const float glyphWidth = static_cast<float>(glyph.x1 - glyph.x0) * scale;
    const float glyphHeight = static_cast<float>(glyph.y1 - glyph.y0) * scale;
    if (glyphWidth > 0.0f && glyphHeight > 0.0f) {
      const float x0 = penX + glyph.xOffset * scale;
      const float y1 = baselineY - glyph.yOffset * scale;
      const float x1 = x0 + glyphWidth;
      const float y0 = y1 - glyphHeight;
      const float u0 = static_cast<float>(glyph.x0) * atlasInvW;
      const float u1 = static_cast<float>(glyph.x1) * atlasInvW;
      const float v0 = static_cast<float>(glyph.y1) * atlasInvH;
      const float v1 = static_cast<float>(glyph.y0) * atlasInvH;
      glTexCoord2f(u0, v0);
      glVertex2f(x0, y0);
      glTexCoord2f(u1, v0);
      glVertex2f(x1, y0);
      glTexCoord2f(u1, v1);
      glVertex2f(x1, y1);
      glTexCoord2f(u0, v1);
      glVertex2f(x0, y1);
    }
    penX += glyph.advance * scale;
  }
  glEnd();
  glBindTexture(GL_TEXTURE_2D, 0u);
  glDisable(GL_TEXTURE_2D);
  glDisable(GL_BLEND);
}

void drawTrueTypeString(float x, float baselineY, void *font, const char *text,
                        float r, float g, float b, float alpha = 1.0f) {
  drawTrueTypeStringAtSize(x, baselineY, fontPixelHeight(font), text, r, g, b,
                           alpha);
}

void emitRoundedRectVertices(float x0, float y0, float x1, float y1,
                             float radius, int segmentsPerCorner = 6) {
  const float w = x1 - x0;
  const float h = y1 - y0;
  const float maxR = 0.5f * ((w < h) ? w : h);
  const float r = clamp(radius, 0.0f, maxR > 0.0f ? maxR : 0.0f);

  if (r <= 0.5f) {
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x1, y1);
    glVertex2f(x0, y1);
    return;
  }

  const float cornerCenters[4][2] = {
      {x1 - r, y0 + r}, // Inferior direito
      {x1 - r, y1 - r}, // Superior direito
      {x0 + r, y1 - r}, // Superior esquerdo
      {x0 + r, y0 + r}  // Inferior esquerdo
  };
  const float startAngles[4] = {-kHudPi * 0.5f, 0.0f, kHudPi * 0.5f, kHudPi};

  for (int c = 0; c < 4; ++c) {
    const float cx = cornerCenters[c][0];
    const float cy = cornerCenters[c][1];
    const float a0 = startAngles[c];
    for (int s = 0; s <= segmentsPerCorner; ++s) {
      const float t =
          static_cast<float>(s) / static_cast<float>(segmentsPerCorner);
      const float angle = a0 + t * (kHudPi * 0.5f);
      glVertex2f(cx + std::cos(angle) * r, cy + std::sin(angle) * r);
    }
  }
}

void drawRoundedRect(float x0, float y0, float x1, float y1, float radius,
                     float r, float g, float b, float a) {
  if (x1 <= x0 || y1 <= y0) {
    return;
  }
  const float w = x1 - x0;
  const float h = y1 - y0;
  const float maxR = 0.5f * ((w < h) ? w : h);
  const float clampedR = clamp(radius, 0.0f, maxR > 0.0f ? maxR : 0.0f);

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_TRIANGLE_FAN);
  glVertex2f(0.5f * (x0 + x1), 0.5f * (y0 + y1));
  emitRoundedRectVertices(x0, y0, x1, y1, clampedR);
  // Fecha o fan no primeiro vertice do perimetro
  if (clampedR <= 0.5f) {
    glVertex2f(x0, y0);
  } else {
    glVertex2f(x1 - clampedR, y0);
  }
  glEnd();
  glDisable(GL_BLEND);
}

void drawRoundedRectOutline(float x0, float y0, float x1, float y1,
                            float radius, float r, float g, float b, float a,
                            float lineWidth = 1.5f) {
  if (x1 <= x0 || y1 <= y0) {
    return;
  }
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_LINE_SMOOTH);
  glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
  glColor4f(r, g, b, a);
  glLineWidth(lineWidth);
  glBegin(GL_LINE_LOOP);
  emitRoundedRectVertices(x0, y0, x1, y1, radius);
  glEnd();
  glLineWidth(1.0f);
  glDisable(GL_LINE_SMOOTH);
  glDisable(GL_BLEND);
}

void drawCozyPanel(const HudRect &card, float radius, float bgR, float bgG,
                   float bgB, float bgA, float borderR, float borderG,
                   float borderB, float borderA) {
  drawRoundedRect(card.x0 + 4.0f, card.y0 - 6.0f, card.x1 + 4.0f,
                  card.y1 - 6.0f, radius + 2.0f, 0.02f, 0.03f, 0.06f,
                  0.34f * bgA);
  drawRoundedRect(card.x0, card.y0, card.x1, card.y1, radius, bgR, bgG, bgB,
                  bgA);
  drawRoundedRectOutline(card.x0, card.y0, card.x1, card.y1, radius, borderR,
                         borderG, borderB, borderA, 1.5f);
}

void drawBoldTrueTypeString(float x, float y, void *font, const char *text,
                            float r, float g, float b, bool withShadow = true,
                            float shadowAlpha = 0.45f) {
  if (text == nullptr) {
    return;
  }
  if (withShadow) {
    drawTrueTypeString(x + 1.0f, y - 1.0f, font, text, 0.03f, 0.05f, 0.08f,
                       shadowAlpha);
  }
  drawTrueTypeString(x, y, font, text, r, g, b);
  drawTrueTypeString(x + 0.65f, y, font, text, r, g, b);
}

void drawCenteredBoldString(const HudRect &rect, void *font,
                            float baselineOffsetY, const char *text, float r,
                            float g, float b, bool withShadow = true) {
  if (text == nullptr) {
    return;
  }
  const float pixelWidth =
      fontRuntime().font.measure(text, fontPixelHeight(font));
  const float cx = (rect.x0 + rect.x1) * 0.5f;
  const float cy = (rect.y0 + rect.y1) * 0.5f;
  drawBoldTrueTypeString(cx - pixelWidth * 0.5f, cy + baselineOffsetY, font,
                         text, r, g, b, withShadow);
}

void drawWrappedTrueTypeString(float x, float &ioY, float maxWidth,
                               float lineStep, void *font, const char *text,
                               float continuationIndent = 12.0f,
                               bool centerLines = false) {
  if (text == nullptr || *text == '\0') {
    return;
  }

  char lineBuf[256];
  std::size_t lineLen = 0;
  bool firstLine = true;
  const char *p = text;

  while (*p != '\0') {
    while (*p == ' ') {
      ++p;
    }
    if (*p == '\0') {
      break;
    }

    const char *wordStart = p;
    while (*p != '\0' && *p != ' ') {
      ++p;
    }
    const std::size_t wordLen = static_cast<std::size_t>(p - wordStart);

    const float currentX = firstLine ? x : (x + continuationIndent);
    const float currentMaxW =
        firstLine ? maxWidth : (maxWidth - continuationIndent);

    char candidate[256];
    std::size_t candLen = 0;
    if (lineLen > 0) {
      std::memcpy(candidate, lineBuf, lineLen);
      candLen = lineLen;
      if (candLen + 1 < sizeof(candidate)) {
        candidate[candLen++] = ' ';
      }
    }
    const std::size_t copyLen = (candLen + wordLen < sizeof(candidate))
                                    ? wordLen
                                    : (sizeof(candidate) - 1 - candLen);
    if (copyLen > 0) {
      std::memcpy(candidate + candLen, wordStart, copyLen);
      candLen += copyLen;
    }
    candidate[candLen] = '\0';

    const float candWidth =
        fontRuntime().font.measure(candidate, fontPixelHeight(font));
    if (lineLen > 0 && candWidth > currentMaxW) {
      lineBuf[lineLen] = '\0';
      const float lineX =
          centerLines ? (x + (maxWidth - fontRuntime().font.measure(
                                             lineBuf, fontPixelHeight(font))) *
                                 0.5f)
                      : currentX;
      const int ix = static_cast<int>(std::floor(lineX + 0.5f));
      drawTrueTypeString(static_cast<float>(ix), ioY, font, lineBuf, 0.90f,
                         0.94f, 0.98f);
      ioY -= lineStep;
      firstLine = false;

      const std::size_t resetLen =
          (wordLen < sizeof(lineBuf)) ? wordLen : (sizeof(lineBuf) - 1);
      std::memcpy(lineBuf, wordStart, resetLen);
      lineLen = resetLen;
      lineBuf[lineLen] = '\0';
    } else {
      std::memcpy(lineBuf, candidate, candLen + 1);
      lineLen = candLen;
    }
  }

  if (lineLen > 0) {
    lineBuf[lineLen] = '\0';
    const float currentX = firstLine ? x : (x + continuationIndent);
    const float lineX =
        centerLines ? (x + (maxWidth - fontRuntime().font.measure(
                                           lineBuf, fontPixelHeight(font))) *
                               0.5f)
                    : currentX;
    const int ix = static_cast<int>(std::floor(lineX + 0.5f));
    drawTrueTypeString(static_cast<float>(ix), ioY, font, lineBuf, 0.90f, 0.94f,
                       0.98f);
    ioY -= lineStep;
  }
}

void drawCenteredStrokeTitle(float cx, float y, float targetHeightPx,
                             float /*lineWidth*/, const char *text, float r,
                             float g, float b) {
  if (text == nullptr) {
    return;
  }
  const float totalW = fontRuntime().font.measure(text, targetHeightPx);
  const float startX = cx - totalW * 0.5f;
  drawTrueTypeStringAtSize(startX + 1.5f, y - 2.0f, targetHeightPx, text, 0.02f,
                           0.04f, 0.07f, 0.52f);
  drawTrueTypeStringAtSize(startX, y, targetHeightPx, text, r, g, b);
}

void drawMenuBackdropImage(GLuint texture, float width, float height) {
  if (texture == 0u) {
    return;
  }

  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
  glDisable(GL_LIGHTING);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
  glBegin(GL_QUADS);
  glTexCoord2f(0.0f, 0.0f);
  glVertex2f(0.0f, 0.0f);
  glTexCoord2f(1.0f, 0.0f);
  glVertex2f(width, 0.0f);
  glTexCoord2f(1.0f, 1.0f);
  glVertex2f(width, height);
  glTexCoord2f(0.0f, 1.0f);
  glVertex2f(0.0f, height);
  glEnd();
  glPopAttrib();
}

enum class PillVariant { Primary, Secondary, Ghost, Danger };

void drawPillButton(const HudRect &rect, void *font, const char *label,
                    PillVariant variant, bool selected, bool hovered,
                    bool emeraldTheme = false) {
  const float h = rect.y1 - rect.y0;
  const float radius = clamp(h * 0.46f, 4.0f, 18.0f);
  const float baselineOffsetY = (font == &kMediumFontToken) ? -7.0f : -5.0f;
  const bool active = hovered || selected;
  const float liftY = active ? 1.5f : 0.0f;
  const HudRect btn(rect.x0, rect.y0 + liftY, rect.x1, rect.y1 + liftY);

  if (variant == PillVariant::Primary) {
    const float lipR = emeraldTheme ? 0.10f : 0.62f;
    const float lipG = emeraldTheme ? 0.42f : 0.39f;
    const float lipB = emeraldTheme ? 0.24f : 0.10f;
    drawRoundedRect(btn.x0, btn.y0 - 3.0f, btn.x1, btn.y1 - 3.0f, radius, lipR,
                    lipG, lipB, 0.96f);

    if (emeraldTheme) {
      const float bgR = active ? 0.26f : 0.18f;
      const float bgG = active ? 0.86f : 0.72f;
      const float bgB = active ? 0.54f : 0.44f;
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius, bgR, bgG, bgB,
                      0.98f);
    } else {
      const float bgR = active ? 1.00f : 0.96f;
      const float bgG = active ? 0.78f : 0.68f;
      const float bgB = active ? 0.30f : 0.22f;
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius, bgR, bgG, bgB,
                      0.98f);
    }

    // Brilho sutil superior para profundidade cartoon
    drawRoundedRect(btn.x0 + 4.0f, btn.y0 + h * 0.50f, btn.x1 - 4.0f,
                    btn.y1 - 2.0f, radius * 0.55f, 1.0f, 1.0f, 1.0f,
                    active ? 0.22f : 0.14f);

    if (active) {
      drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius, 1.0f,
                             0.98f, 0.88f, 0.92f, 1.5f);
    }

    const float txtR = emeraldTheme ? 0.05f : 0.08f;
    const float txtG = emeraldTheme ? 0.12f : 0.10f;
    const float txtB = emeraldTheme ? 0.09f : 0.14f;
    drawCenteredBoldString(btn, font, baselineOffsetY, label, txtR, txtG, txtB,
                           false);
    return;
  }

  if (variant == PillVariant::Secondary) {
    if (emeraldTheme) {
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius,
                      active ? 0.20f : 0.13f, active ? 0.38f : 0.24f,
                      active ? 0.31f : 0.21f, active ? 0.96f : 0.88f);
      drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius,
                             active ? 0.52f : 0.42f, active ? 0.98f : 0.78f,
                             active ? 0.72f : 0.58f, active ? 0.95f : 0.45f,
                             1.4f);
      drawCenteredBoldString(btn, font, baselineOffsetY, label, 0.94f, 1.00f,
                             0.92f, true);
    } else {
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius,
                      active ? 0.24f : 0.16f, active ? 0.32f : 0.21f,
                      active ? 0.44f : 0.30f, active ? 0.96f : 0.86f);
      drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius,
                             active ? 1.00f : 0.55f, active ? 0.86f : 0.64f,
                             active ? 0.44f : 0.76f, active ? 0.95f : 0.40f,
                             1.4f);
      drawCenteredBoldString(btn, font, baselineOffsetY, label, 0.96f, 0.97f,
                             0.99f, true);
    }
    return;
  }

  if (variant == PillVariant::Danger) {
    drawRoundedRect(btn.x0, btn.y0 - 3.0f, btn.x1, btn.y1 - 3.0f, radius, 0.28f,
                    0.07f, 0.09f, 0.96f);
    drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius,
                    active ? 0.82f : 0.62f, active ? 0.20f : 0.14f,
                    active ? 0.18f : 0.16f, 0.96f);
    drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius, 1.0f, 0.72f,
                           0.68f, 0.95f, 1.6f);
    drawCenteredBoldString(btn, font, baselineOffsetY, label, 1.0f, 0.96f,
                           0.94f, true);
    return;
  }

  // PillVariant::Ghost: discreto quando ocioso, acende suavemente no foco/hover
  if (active) {
    if (emeraldTheme) {
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius, 0.16f, 0.30f,
                      0.26f, 0.88f);
      drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius, 0.48f,
                             0.96f, 0.68f, 0.92f, 1.4f);
      drawCenteredBoldString(btn, font, baselineOffsetY, label, 0.95f, 1.00f,
                             0.92f, true);
    } else {
      drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius, 0.22f, 0.29f,
                      0.40f, 0.88f);
      drawRoundedRectOutline(btn.x0, btn.y0, btn.x1, btn.y1, radius, 1.00f,
                             0.86f, 0.44f, 0.92f, 1.4f);
      drawCenteredBoldString(btn, font, baselineOffsetY, label, 1.00f, 0.96f,
                             0.84f, true);
    }
  } else {
    drawRoundedRect(btn.x0, btn.y0, btn.x1, btn.y1, radius, 0.15f, 0.20f, 0.29f,
                    0.42f);
    drawCenteredBoldString(btn, font, baselineOffsetY, label, 0.86f, 0.91f,
                           0.96f, true);
  }
}

HudRect computeMenuCardRect(MenuScreen screen, int width, int height) {
  (void)screen;
  const float w = static_cast<float>((width > 0) ? width : 1);
  const float h = static_cast<float>((height > 0) ? height : 1);
  const float margin = clamp(((w < h) ? w : h) * 0.035f, 16.0f, 32.0f);
  return HudRect(margin, margin, w - margin, h - margin);
}

HudRect exitConfirmationRect(int width, int height) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const float boxW = (w < 500.0f) ? w - 32.0f : 468.0f;
  const float boxH = 220.0f;
  return HudRect((w - boxW) * 0.5f, (h - boxH) * 0.5f, (w + boxW) * 0.5f,
                 (h + boxH) * 0.5f);
}

HudRect exitConfirmationButtonRect(int width, int height, int index) {
  const HudRect box = exitConfirmationRect(width, height);
  const float cy = 0.5f * (box.y0 + box.y1);
  const float btnW = 148.0f;
  const float gap = 18.0f;
  const float cx = 0.5f * (box.x0 + box.x1);
  const float x0 =
      cx - btnW - gap * 0.5f + static_cast<float>(index) * (btnW + gap);
  return HudRect(x0, cy - 64.0f, x0 + btnW, cy - 14.0f);
}

HudRect subMenuTopBackRect(const HudRect &card) {
  return HudRect(card.x0 + 18.0f, card.y1 - 44.0f, card.x0 + 102.0f,
                 card.y1 - 16.0f);
}

HudRect instructionsTabRect(const HudRect &card, int index) {
  const float marginX = 24.0f;
  const float gap = 12.0f;
  const float availW = (card.x1 - card.x0) - marginX * 2.0f;
  const float tabW = (availW - gap * 2.0f) / 3.0f;
  const float tx0 =
      card.x0 + marginX + static_cast<float>(index) * (tabW + gap);
  return HudRect(tx0, card.y1 - 194.0f, tx0 + tabW, card.y1 - 160.0f);
}

HudRect introSkipButtonRect(int width) {
  const float w = static_cast<float>(width);
  return HudRect(w - 196.0f, 12.0f, w - 18.0f, 44.0f);
}

HudRect playPauseButtonRect(int width, int height) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  return HudRect(w - 122.0f, h - 46.0f, w - 14.0f, h - 14.0f);
}

HudRect playOnboardingSkipRect(int width, int height) {
  (void)width;
  (void)height;
  return HudRect(350.0f, 24.0f, 466.0f, 52.0f);
}

HudRect playEscapeMischiefRect(int width, int height) {
  (void)height;
  const float w = static_cast<float>(width);
  return HudRect(w - 196.0f, 18.0f, w - 16.0f, 68.0f);
}

HudRect playRescueActionRect(int width, int height, int index) {
  (void)height;
  const float w = static_cast<float>(width);
  const float btnW = 114.0f;
  const float gap = 10.0f;
  const float totalW = btnW * 4.0f + gap * 3.0f;
  const float xStart = w - totalW - 16.0f;
  const float bx0 = xStart + static_cast<float>(index) * (btnW + gap);
  return HudRect(bx0, 16.0f, bx0 + btnW, 74.0f);
}

HudRect modeSelectCardRect(const HudRect &card, int index) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float boxW = 360.0f;
  const float gap = 28.0f;
  const float totalW = boxW * 2.0f + gap;
  const float bx0 =
      (cx - totalW * 0.5f) + static_cast<float>(index) * (boxW + gap);
  return HudRect(bx0, card.y0 + 270.0f, bx0 + boxW, card.y0 + 460.0f);
}

HudRect dogSelectPrevRect(int width, int height) {
  int pvX = 0;
  int pvY = 0;
  int pvW = 0;
  int pvH = 0;
  HUD::dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
  const float px0 = static_cast<float>(pvX);
  const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
  return HudRect(px0 - 40.0f, midY - 17.0f, px0 - 8.0f, midY + 17.0f);
}

HudRect dogSelectNextRect(int width, int height) {
  int pvX = 0;
  int pvY = 0;
  int pvW = 0;
  int pvH = 0;
  HUD::dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
  const float px1 = static_cast<float>(pvX + pvW);
  const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
  return HudRect(px1 + 8.0f, midY - 17.0f, px1 + 40.0f, midY + 17.0f);
}

HudRect ownerSelectPrevRect(int width, int height) {
  int pvX = 0;
  int pvY = 0;
  int pvW = 0;
  int pvH = 0;
  HUD::ownerSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
  const float px0 = static_cast<float>(pvX);
  const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
  return HudRect(px0 - 40.0f, midY - 17.0f, px0 - 8.0f, midY + 17.0f);
}

HudRect ownerSelectNextRect(int width, int height) {
  int pvX = 0;
  int pvY = 0;
  int pvW = 0;
  int pvH = 0;
  HUD::ownerSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
  const float px1 = static_cast<float>(pvX + pvW);
  const float midY = static_cast<float>(pvY) + static_cast<float>(pvH) * 0.5f;
  return HudRect(px1 + 8.0f, midY - 17.0f, px1 + 40.0f, midY + 17.0f);
}

HudRect dogSelectConfirmRect(const HudRect &card) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  return HudRect(cx - 98.0f, card.y0 + 52.0f, cx + 98.0f, card.y0 + 90.0f);
}

HudRect pauseCardRect(int width, int height) {
  const float boxW = 468.0f;
  const float boxH = 232.0f;
  const float cx = static_cast<float>(width) * 0.5f;
  const float cy = static_cast<float>(height) * 0.5f;
  return HudRect(cx - boxW * 0.5f, cy - boxH * 0.5f, cx + boxW * 0.5f,
                 cy + boxH * 0.5f);
}

HudRect pauseButtonRect(int width, int height, int index) {
  const HudRect card = pauseCardRect(width, height);
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float btnW = 122.0f;
  const float gap = 14.0f;
  const float totalW = btnW * 3.0f + gap * 2.0f;
  const float startX = cx - totalW * 0.5f;
  const float bx0 = startX + static_cast<float>(index) * (btnW + gap);
  return HudRect(bx0, card.y0 + 20.0f, bx0 + btnW, card.y0 + 54.0f);
}

bool isEndScreenCutsceneStrip(const DebugHudSnapshot &snapshot) {
  return snapshot.gameOverCaptureCutsceneActive &&
         snapshot.gameOverAnimTime < 1.75f;
}

HudRect endScreenCardRect(const DebugHudSnapshot &snapshot, int width,
                          int height) {
  const float boxW =
      (snapshot.gameState == GameState::Victory) ? 492.0f : 486.0f;
  const float boxH =
      (snapshot.gameState == GameState::Victory) ? 392.0f : 382.0f;
  const bool sideLayout =
      snapshot.gameOverCaptureCutsceneActive && (width >= 960);
  const float cx =
      sideLayout ? (36.0f + boxW * 0.5f) : (static_cast<float>(width) * 0.5f);
  const float cy = static_cast<float>(height) * 0.5f;
  return HudRect(cx - boxW * 0.5f, cy - boxH * 0.5f, cx + boxW * 0.5f,
                 cy + boxH * 0.5f);
}

void endScreenActionRects(const DebugHudSnapshot &snapshot, int width,
                          int height, HudRect &outPlayAgain, HudRect &outMenu) {
  const float playW = 184.0f;
  const float menuW = 124.0f;
  const float gap = 12.0f;
  const float totalW = playW + menuW + gap;

  if (isEndScreenCutsceneStrip(snapshot)) {
    const float cxScreen = static_cast<float>(width) * 0.5f;
    const float startX = cxScreen - totalW * 0.5f;
    outPlayAgain = HudRect(startX, 22.0f, startX + playW, 58.0f);
    outMenu = HudRect(startX + playW + gap, 22.0f, startX + totalW, 58.0f);
    return;
  }

  const HudRect card = endScreenCardRect(snapshot, width, height);
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float startX = cx - totalW * 0.5f;
  outPlayAgain =
      HudRect(startX, card.y0 + 20.0f, startX + playW, card.y0 + 56.0f);
  outMenu = HudRect(startX + playW + gap, card.y0 + 20.0f, startX + totalW,
                    card.y0 + 56.0f);
}

void drawMiniTriangle(float x0, float y0, float x1, float y0b, float x2,
                      float y2, float r, float g, float b, float a) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_TRIANGLES);
  glVertex2f(x0, y0);
  glVertex2f(x1, y0b);
  glVertex2f(x2, y2);
  glEnd();
  glDisable(GL_BLEND);
}

void drawIllustrationEllipse(float cx, float cy, float rx, float ry, float r,
                             float g, float b, float a) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_TRIANGLE_FAN);
  glVertex2f(cx, cy);
  for (int i = 0; i <= 20; ++i) {
    const float angle = 2.0f * kHudPi * static_cast<float>(i) / 20.0f;
    glVertex2f(cx + std::cos(angle) * rx, cy + std::sin(angle) * ry);
  }
  glEnd();
  glDisable(GL_BLEND);
}

void drawInstructionStreetIllustration(HudStreetIllustrationKind kind, float x0,
                                       float y0, float x1, float y1) {
  const float w = x1 - x0;
  const float h = y1 - y0;
  drawRoundedRect(x0 + 4.0f, y0 + 2.0f, x1 - 4.0f, y0 + 10.0f, 4.0f, 0.24f,
                  0.29f, 0.34f, 0.98f);

  if (kind == HudStreetIllustrationKind::RampAndTruck) {
    const float truckX = x0 + w * 0.36f;
    const float deckY = y0 + h * 0.68f;
    drawMiniTriangle(x0 + 14.0f, y0 + 10.0f, truckX + 5.0f, y0 + 10.0f,
                     truckX + 5.0f, deckY, 0.82f, 0.56f, 0.28f, 0.98f);
    drawRoundedRect(truckX, deckY, x1 - 42.0f, deckY + 7.0f, 2.0f, 0.92f, 0.72f,
                    0.34f, 1.0f);
    drawRoundedRect(truckX + 8.0f, y0 + 17.0f, x1 - 48.0f, deckY, 4.0f, 0.34f,
                    0.58f, 0.82f, 0.98f);
    drawRoundedRect(x1 - 60.0f, y0 + 17.0f, x1 - 20.0f, deckY + 1.0f, 5.0f,
                    0.86f, 0.38f, 0.25f, 0.98f);
    drawRoundedRect(x1 - 54.0f, y0 + 37.0f, x1 - 27.0f, y0 + 52.0f, 3.0f, 0.18f,
                    0.30f, 0.40f, 1.0f);
    drawIllustrationEllipse(truckX + 34.0f, y0 + 14.0f, 9.0f, 8.0f, 0.10f,
                            0.13f, 0.17f, 1.0f);
    drawIllustrationEllipse(x1 - 43.0f, y0 + 14.0f, 9.0f, 8.0f, 0.10f, 0.13f,
                            0.17f, 1.0f);
    drawIllustrationEllipse(truckX + 34.0f, y0 + 14.0f, 3.6f, 3.4f, 0.68f,
                            0.74f, 0.78f, 1.0f);
    drawIllustrationEllipse(x1 - 43.0f, y0 + 14.0f, 3.6f, 3.4f, 0.68f, 0.74f,
                            0.78f, 1.0f);
    glColor4f(0.98f, 0.88f, 0.54f, 0.95f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(x0 + 28.0f, y0 + 14.0f);
    glVertex2f(truckX + 1.0f, deckY - 3.0f);
    glEnd();
    glLineWidth(1.0f);
    return;
  }

  if (kind == HudStreetIllustrationKind::TrampolineAndWall) {
    const float wallX = x1 - 70.0f;
    drawRoundedRect(wallX, y0 + 10.0f, wallX + 54.0f, y1 - 5.0f, 3.0f, 0.70f,
                    0.28f, 0.22f, 1.0f);
    glColor4f(0.92f, 0.56f, 0.40f, 0.9f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(wallX, y0 + 28.0f);
    glVertex2f(wallX + 54.0f, y0 + 28.0f);
    glVertex2f(wallX, y0 + 45.0f);
    glVertex2f(wallX + 54.0f, y0 + 45.0f);
    glVertex2f(wallX + 18.0f, y0 + 10.0f);
    glVertex2f(wallX + 18.0f, y0 + 28.0f);
    glVertex2f(wallX + 38.0f, y0 + 28.0f);
    glVertex2f(wallX + 38.0f, y0 + 45.0f);
    glEnd();
    glLineWidth(1.0f);

    const float matX0 = x0 + 28.0f;
    const float matX1 = x0 + w * 0.43f;
    drawRoundedRect(matX0, y0 + 19.0f, matX1, y0 + 29.0f, 4.0f, 0.20f, 0.78f,
                    0.86f, 1.0f);
    drawRoundedRect(matX0 + 8.0f, y0 + 13.0f, matX0 + 13.0f, y0 + 20.0f, 2.0f,
                    0.55f, 0.62f, 0.68f, 1.0f);
    drawRoundedRect(matX1 - 13.0f, y0 + 13.0f, matX1 - 8.0f, y0 + 20.0f, 2.0f,
                    0.55f, 0.62f, 0.68f, 1.0f);
    glColor4f(0.38f, 0.94f, 0.98f, 0.95f);
    glLineWidth(2.4f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(matX0 + 5.0f, y0 + 30.0f);
    glVertex2f(matX0 + 14.0f, y0 + 37.0f);
    glVertex2f(matX0 + 23.0f, y0 + 30.0f);
    glVertex2f(matX0 + 32.0f, y0 + 37.0f);
    glVertex2f(matX0 + 41.0f, y0 + 30.0f);
    glEnd();
    glLineWidth(1.0f);
    drawMiniTriangle(matX1 + 8.0f, y0 + 40.0f, wallX - 10.0f, y0 + 40.0f,
                     wallX - 1.0f, y0 + 53.0f, 0.38f, 0.94f, 0.98f, 0.9f);
    return;
  }

  const float puddleX = x0 + w * 0.22f;
  drawIllustrationEllipse(puddleX, y0 + 14.0f, 26.0f, 8.0f, 0.30f, 0.60f, 0.78f,
                          0.95f);
  drawIllustrationEllipse(puddleX - 4.0f, y0 + 16.0f, 8.0f, 2.2f, 0.64f, 0.84f,
                          0.92f, 0.9f);

  const float sprinklerX = x0 + w * 0.52f;
  drawRoundedRect(sprinklerX - 4.0f, y0 + 10.0f, sprinklerX + 4.0f, y0 + 25.0f,
                  3.0f, 0.46f, 0.68f, 0.82f, 1.0f);
  drawIllustrationEllipse(sprinklerX, y0 + 27.0f, 5.0f, 4.0f, 0.52f, 0.78f,
                          0.92f, 1.0f);
  glColor4f(0.48f, 0.80f, 0.96f, 0.95f);
  glLineWidth(1.8f);
  glBegin(GL_LINES);
  glVertex2f(sprinklerX - 3.0f, y0 + 30.0f);
  glVertex2f(sprinklerX - 18.0f, y0 + 43.0f);
  glVertex2f(sprinklerX + 3.0f, y0 + 30.0f);
  glVertex2f(sprinklerX + 18.0f, y0 + 43.0f);
  glVertex2f(sprinklerX, y0 + 31.0f);
  glVertex2f(sprinklerX, y0 + 49.0f);
  glEnd();
  glLineWidth(1.0f);

  const float gateX = x1 - 54.0f;
  drawRoundedRect(gateX - 18.0f, y0 + 12.0f, gateX + 18.0f, y0 + 18.0f, 2.0f,
                  0.84f, 0.72f, 0.36f, 1.0f);
  drawRoundedRect(gateX - 15.0f, y0 + 18.0f, gateX - 10.0f, y0 + 55.0f, 2.0f,
                  0.72f, 0.76f, 0.78f, 1.0f);
  drawRoundedRect(gateX + 10.0f, y0 + 18.0f, gateX + 15.0f, y0 + 55.0f, 2.0f,
                  0.72f, 0.76f, 0.78f, 1.0f);
  for (int bar = -1; bar <= 1; ++bar) {
    const float bx = gateX + static_cast<float>(bar) * 10.0f;
    drawRoundedRect(bx - 2.0f, y0 + 19.0f, bx + 2.0f, y0 + 43.0f, 1.5f, 0.94f,
                    0.48f, 0.22f, 0.98f);
  }
}

void drawKeyCap(float x0, float y0, float x1, float y1, const char *keyText,
                float accR, float accG, float accB) {
  drawRoundedRect(x0, y0 - 2.0f, x1, y1 - 2.0f, 7.0f, 0.04f, 0.06f, 0.10f,
                  0.92f);
  drawRoundedRect(x0, y0, x1, y1, 7.0f, 0.17f, 0.22f, 0.31f, 0.96f);
  drawRoundedRectOutline(x0, y0, x1, y1, 7.0f, accR, accG, accB, 0.90f, 1.3f);
  const float tw = fontRuntime().font.measure(keyText, 15.0f);
  const float tx = 0.5f * (x0 + x1) - tw * 0.5f;
  const float ty = 0.5f * (y0 + y1) - 4.0f;
  drawTrueTypeString(tx, ty, &kSmallFontToken, keyText, 0.98f, 0.98f, 1.0f);
}

void drawMissionListBox(const DebugHudSnapshot &snapshot, float x0, float y0,
                        float x1, float y1) {
  drawRoundedRect(x0, y0, x1, y1, 10.0f, 0.10f, 0.14f, 0.22f, 0.90f);
  drawRoundedRectOutline(x0, y0, x1, y1, 10.0f, 0.44f, 0.78f, 0.92f, 0.55f,
                         1.2f);
  drawBoldTrueTypeString(x0 + 12.0f, y1 - 16.0f, &kSmallFontToken,
                         "MISSOES DA PARTIDA", 0.52f, 0.92f, 0.98f);
  const int count =
      (snapshot.activeMissionCount < 3) ? snapshot.activeMissionCount : 3;
  float ry = y1 - 35.0f;
  char row[144];
  for (int i = 0; i < count; ++i) {
    const HudMissionSummary &m = snapshot.missions[i];
    if (m.completed) {
      std::snprintf(row, sizeof(row), "[OK] %s", m.title);
      glColor3f(0.44f, 0.98f, 0.64f);
    } else {
      std::snprintf(row, sizeof(row), "[%d/%d] %s", m.progress, m.target,
                    m.title);
      glColor3f(0.90f, 0.93f, 0.97f);
    }
    drawTrueTypeString(x0 + 12.0f, ry, &kSmallFontToken, row, 0.90f, 0.94f,
                       0.98f);
    ry -= 18.0f;
  }
}

} // namespace

HUD::HUD() {}

// APRESENTACAO - O clique usa os mesmos retangulos do layout visual.
// O HUD retorna uma acao; o callback de entrada decide o que pedir ao Game.
// Desenhar um botao e executar sua mecanica permanecem responsabilidades distintas.
HudHitAction HUD::hitTest(const DebugHudSnapshot &snapshot, int viewportWidth,
                          int viewportHeight, float hudX, float hudY) {
  if (viewportWidth <= 0 || viewportHeight <= 0) {
    return HudHitAction::None;
  }

  if (!snapshot.exitConfirmationOpen) {
    if (audioMuteButtonRect(snapshot, viewportWidth, viewportHeight)
            .contains(hudX, hudY)) {
      return HudHitAction::AudioMuteToggle;
    }
    if (audioVolumeDownRect(snapshot, viewportWidth, viewportHeight)
            .contains(hudX, hudY)) {
      return HudHitAction::AudioVolumeDown;
    }
    if (audioVolumeUpRect(snapshot, viewportWidth, viewportHeight)
            .contains(hudX, hudY)) {
      return HudHitAction::AudioVolumeUp;
    }
  }

  if (snapshot.gameState == GameState::Menu) {
    const HudRect card =
        computeMenuCardRect(snapshot.menuScreen, viewportWidth, viewportHeight);
    if (snapshot.exitConfirmationOpen) {
      if (exitConfirmationButtonRect(viewportWidth, viewportHeight, 0)
              .contains(hudX, hudY)) {
        return HudHitAction::ExitConfirm;
      }
      if (exitConfirmationButtonRect(viewportWidth, viewportHeight, 1)
              .contains(hudX, hudY)) {
        return HudHitAction::ExitCancel;
      }
      return HudHitAction::None;
    }
    if (snapshot.menuScreen == MenuScreen::Main) {
      const HudHitAction actions[7] = {
          HudHitAction::MainPlay,         HudHitAction::MainCharacters,
          HudHitAction::MainInstructions, HudHitAction::MainSkills,
          HudHitAction::MainRecords,      HudHitAction::MainAchievements,
          HudHitAction::MainExit};
      for (int i = 0; i < 7; ++i) {
        if (HUD::mainMenuButtonRect(card, i).contains(hudX, hudY)) {
          return actions[i];
        }
      }
      return HudHitAction::None;
    }
    if (snapshot.menuScreen == MenuScreen::ModeSelect) {
      if (modeSelectCardRect(card, 0).contains(hudX, hudY)) {
        return HudHitAction::ModeEscape;
      }
      if (modeSelectCardRect(card, 1).contains(hudX, hudY)) {
        return HudHitAction::ModeRescue;
      }
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      return HudHitAction::None;
    }
    if (snapshot.menuScreen == MenuScreen::DogSelect) {
      if (snapshot.selectableDogCount > 1) {
        if (dogSelectPrevRect(viewportWidth, viewportHeight)
                .contains(hudX, hudY)) {
          return HudHitAction::DogPrev;
        }
        if (dogSelectNextRect(viewportWidth, viewportHeight)
                .contains(hudX, hudY)) {
          return HudHitAction::DogNext;
        }
      }
      if (snapshot.selectableOwnerCount > 1) {
        if (ownerSelectPrevRect(viewportWidth, viewportHeight)
                .contains(hudX, hudY)) {
          return HudHitAction::OwnerPrev;
        }
        if (ownerSelectNextRect(viewportWidth, viewportHeight)
                .contains(hudX, hudY)) {
          return HudHitAction::OwnerNext;
        }
      }
      if (dogSelectConfirmRect(card).contains(hudX, hudY)) {
        return HudHitAction::DogConfirm;
      }
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      return HudHitAction::None;
    }
    if (snapshot.menuScreen == MenuScreen::Instructions) {
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      if (instructionsTabRect(card, 0).contains(hudX, hudY)) {
        return HudHitAction::InstrTab0;
      }
      if (instructionsTabRect(card, 1).contains(hudX, hudY)) {
        return HudHitAction::InstrTab1;
      }
      if (instructionsTabRect(card, 2).contains(hudX, hudY)) {
        return HudHitAction::InstrTab2;
      }
      return HudHitAction::None;
    }
    if (snapshot.menuScreen == MenuScreen::Skills ||
        snapshot.menuScreen == MenuScreen::Records ||
        snapshot.menuScreen == MenuScreen::Achievements) {
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      return HudHitAction::None;
    }
    return HudHitAction::None;
  }

  if (snapshot.gameState == GameState::IntroCutscene) {
    if (introSkipButtonRect(viewportWidth).contains(hudX, hudY)) {
      return HudHitAction::IntroSkip;
    }
    return HudHitAction::None;
  }

  if (snapshot.gameState == GameState::Playing) {
    if (playPauseButtonRect(viewportWidth, viewportHeight)
            .contains(hudX, hudY)) {
      return HudHitAction::PlayPause;
    }
    if (snapshot.onboardingActive &&
        playOnboardingSkipRect(viewportWidth, viewportHeight)
            .contains(hudX, hudY)) {
      return HudHitAction::PlaySkipOnboarding;
    }
    if (snapshot.gameMode == GameMode::Escape) {
      if (playEscapeMischiefRect(viewportWidth, viewportHeight)
              .contains(hudX, hudY)) {
        return HudHitAction::PlayEscapeMischief;
      }
    } else {
      if (playRescueActionRect(viewportWidth, viewportHeight, 0)
              .contains(hudX, hudY)) {
        return HudHitAction::PlayRescueTreat;
      }
      if (playRescueActionRect(viewportWidth, viewportHeight, 1)
              .contains(hudX, hudY)) {
        return HudHitAction::PlayRescueToy;
      }
      if (playRescueActionRect(viewportWidth, viewportHeight, 2)
              .contains(hudX, hudY)) {
        return HudHitAction::PlayRescueCall;
      }
      if (playRescueActionRect(viewportWidth, viewportHeight, 3)
              .contains(hudX, hudY)) {
        return HudHitAction::PlayRescueCapture;
      }
    }
    return HudHitAction::None;
  }

  if (snapshot.gameState == GameState::Paused) {
    if (pauseButtonRect(viewportWidth, viewportHeight, 0)
            .contains(hudX, hudY)) {
      return HudHitAction::PauseResume;
    }
    if (pauseButtonRect(viewportWidth, viewportHeight, 1)
            .contains(hudX, hudY)) {
      return HudHitAction::PauseRestart;
    }
    if (pauseButtonRect(viewportWidth, viewportHeight, 2)
            .contains(hudX, hudY)) {
      return HudHitAction::PauseMenu;
    }
    return HudHitAction::None;
  }

  if (snapshot.gameState == GameState::GameOver ||
      snapshot.gameState == GameState::Victory) {
    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, viewportWidth, viewportHeight, playAgainRect,
                         menuRect);
    if (playAgainRect.contains(hudX, hudY)) {
      return HudHitAction::EndPlayAgain;
    }
    if (menuRect.contains(hudX, hudY)) {
      return HudHitAction::EndMenu;
    }
    return HudHitAction::None;
  }

  return HudHitAction::None;
}

void HUD::dogSelectPreviewRect(int viewportWidth, int viewportHeight, int &outX,
                               int &outY, int &outW, int &outH) {
  const float w = static_cast<float>(viewportWidth);
  const float h = static_cast<float>(viewportHeight);
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;
  const float cardH = 520.0f;
  const float y1 = cy + cardH * 0.5f;

  int previewWidth = 0;
  int previewHeight = 0;
  characterSelectPreviewSize(previewWidth, previewHeight);
  const float previewW = static_cast<float>(previewWidth);
  const float previewH = static_cast<float>(previewHeight);
  const float leftCx = cx - 186.0f;
  const float px0 = leftCx - previewW * 0.5f;
  const float py1 = y1 - 172.0f;
  const float py0 = py1 - previewH;

  outX = static_cast<int>(px0);
  outY = static_cast<int>(py0);
  outW = static_cast<int>(previewW);
  outH = static_cast<int>(previewH);
}

void HUD::ownerSelectPreviewRect(int viewportWidth, int viewportHeight,
                                 int &outX, int &outY, int &outW, int &outH) {
  const float w = static_cast<float>(viewportWidth);
  const float h = static_cast<float>(viewportHeight);
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;
  const float cardH = 520.0f;
  const float y1 = cy + cardH * 0.5f;

  int previewWidth = 0;
  int previewHeight = 0;
  characterSelectPreviewSize(previewWidth, previewHeight);
  const float previewW = static_cast<float>(previewWidth);
  const float previewH = static_cast<float>(previewHeight);
  const float rightCx = cx + 186.0f;
  const float px0 = rightCx - previewW * 0.5f;
  const float py1 = y1 - 172.0f;
  const float py0 = py1 - previewH;

  outX = static_cast<int>(px0);
  outY = static_cast<int>(py0);
  outW = static_cast<int>(previewW);
  outH = static_cast<int>(previewH);
}

void HUD::drawExitConfirmation(int width, int height,
                               HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const HudRect box = exitConfirmationRect(width, height);
  drawFilledRect(0.0f, 0.0f, w, h, 0.02f, 0.03f, 0.06f, 0.72f);
  drawCozyPanel(box, 18.0f, 0.10f, 0.15f, 0.23f, 0.98f, 0.98f, 0.54f, 0.32f,
                0.95f);
  drawCenteredBoldString(
      HudRect(box.x0 + 16.0f, box.y1 - 72.0f, box.x1 - 16.0f, box.y1 - 30.0f),
      &kMediumFontToken, -6.0f, "Sair do jogo?", 1.0f, 0.82f, 0.52f);
  drawCenteredTrueTypeString(
      HudRect(box.x0 + 18.0f, box.y1 - 112.0f, box.x1 - 18.0f, box.y1 - 76.0f),
      &kSmallFontToken, -4.0f, "Tem certeza de que deseja encerrar?");
  const HudRect confirm = exitConfirmationButtonRect(width, height, 0);
  const HudRect cancel = exitConfirmationButtonRect(width, height, 1);
  drawPillButton(confirm, &kSmallFontToken, "Confirmar", PillVariant::Secondary,
                 false, hoveredAction == HudHitAction::ExitConfirm);
  drawPillButton(cancel, &kSmallFontToken, "Cancelar", PillVariant::Primary,
                 true, hoveredAction == HudHitAction::ExitCancel);
}

namespace {

void drawJesterHatGlyph(float cx, float cy, float scale, float r, float g,
                        float b) {
  glColor4f(r, g, b, 0.98f);
  glBegin(GL_POLYGON);
  glVertex2f(cx - 13.0f * scale, cy - 5.0f * scale);
  glVertex2f(cx - 12.0f * scale, cy + 5.0f * scale);
  glVertex2f(cx - 6.0f * scale, cy + 2.0f * scale);
  glVertex2f(cx, cy + 13.0f * scale);
  glVertex2f(cx + 6.0f * scale, cy + 2.0f * scale);
  glVertex2f(cx + 12.0f * scale, cy + 5.0f * scale);
  glVertex2f(cx + 13.0f * scale, cy - 5.0f * scale);
  glEnd();
  drawRoundedRect(cx - 14.0f * scale, cy - 8.0f * scale, cx + 14.0f * scale,
                  cy - 3.0f * scale, 2.0f * scale, 1.0f, 0.86f, 0.42f, 0.98f);
  drawIllustrationEllipse(cx - 12.0f * scale, cy + 6.0f * scale, 2.2f * scale,
                          2.2f * scale, 0.98f, 0.94f, 0.78f, 1.0f);
  drawIllustrationEllipse(cx, cy + 13.0f * scale, 2.2f * scale, 2.2f * scale,
                          0.98f, 0.94f, 0.78f, 1.0f);
  drawIllustrationEllipse(cx + 12.0f * scale, cy + 6.0f * scale, 2.2f * scale,
                          2.2f * scale, 0.98f, 0.94f, 0.78f, 1.0f);
}

void drawAchievementEmblem(int index, float cx, float cy, bool unlocked) {
  const float palette[8][3] = {{1.00f, 0.78f, 0.28f}, {0.92f, 0.58f, 0.24f},
                               {0.35f, 0.86f, 0.98f}, {0.82f, 0.46f, 0.96f},
                               {0.98f, 0.42f, 0.48f}, {0.34f, 0.92f, 0.68f},
                               {0.98f, 0.68f, 0.22f}, {0.46f, 0.70f, 1.00f}};
  const int kind = ((index % 8) + 8) % 8;
  const float tint = unlocked ? 1.0f : 0.48f;
  const float r = palette[kind][0] * tint;
  const float g = palette[kind][1] * tint;
  const float b = palette[kind][2] * tint;
  drawRoundedRect(cx - 16.0f, cy - 16.0f, cx + 16.0f, cy + 16.0f, 10.0f,
                  r * 0.22f, g * 0.22f, b * 0.22f, 0.98f);
  drawRoundedRectOutline(cx - 16.0f, cy - 16.0f, cx + 16.0f, cy + 16.0f, 10.0f,
                         r, g, b, 0.95f, 1.3f);

  const HudAchievementIconKind emblem = HUD::achievementIconKind(index);
  if (emblem == HudAchievementIconKind::PawTracks) {
    drawIllustrationEllipse(cx - 3.0f, cy - 5.0f, 5.0f, 3.8f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx - 8.0f, cy + 2.0f, 2.2f, 2.8f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx - 3.0f, cy + 5.0f, 2.2f, 2.8f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx + 2.0f, cy + 5.0f, 2.2f, 2.8f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx + 7.0f, cy + 2.0f, 2.2f, 2.8f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx + 5.0f, cy - 8.0f, 3.5f, 2.8f, r, g, b, 0.98f);
    return;
  }
  if (emblem == HudAchievementIconKind::DogBone) {
    drawRoundedRect(cx - 9.0f, cy - 3.5f, cx + 9.0f, cy + 3.5f, 3.5f, r, g, b,
                    0.98f);
    drawIllustrationEllipse(cx - 8.5f, cy - 5.0f, 4.6f, 4.6f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx - 8.5f, cy + 5.0f, 4.6f, 4.6f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx + 8.5f, cy - 5.0f, 4.6f, 4.6f, r, g, b, 0.98f);
    drawIllustrationEllipse(cx + 8.5f, cy + 5.0f, 4.6f, 4.6f, r, g, b, 0.98f);
    return;
  }
  if (emblem == HudAchievementIconKind::JesterHat) {
    drawJesterHatGlyph(cx, cy, 1.0f, r, g, b);
    return;
  }
  if (emblem == HudAchievementIconKind::Combo3x) {
    glColor4f(1.0f, 0.42f, 0.14f, 0.98f);
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy + 13.0f);
    glVertex2f(cx + 4.0f, cy + 6.0f);
    glVertex2f(cx + 9.0f, cy + 9.0f);
    glVertex2f(cx + 6.0f, cy + 1.0f);
    glVertex2f(cx + 10.0f, cy - 5.0f);
    glVertex2f(cx + 4.0f, cy - 11.0f);
    glVertex2f(cx, cy - 13.0f);
    glVertex2f(cx - 4.0f, cy - 11.0f);
    glVertex2f(cx - 10.0f, cy - 5.0f);
    glVertex2f(cx - 6.0f, cy + 1.0f);
    glVertex2f(cx - 9.0f, cy + 9.0f);
    glVertex2f(cx - 4.0f, cy + 6.0f);
    glEnd();
    drawBoldTrueTypeString(cx - 8.0f, cy - 5.0f, &kSmallFontToken, "3x", 1.0f,
                           1.0f, 0.94f, true, 0.35f);
    return;
  }
  if (emblem == HudAchievementIconKind::FamiliarHeart) {
    glColor4f(r, g, b, 0.98f);
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy - 12.0f);
    glVertex2f(cx - 7.0f, cy - 5.0f);
    glVertex2f(cx - 11.0f, cy + 1.0f);
    glVertex2f(cx - 10.0f, cy + 6.0f);
    glVertex2f(cx - 6.0f, cy + 9.0f);
    glVertex2f(cx - 2.0f, cy + 8.0f);
    glVertex2f(cx, cy + 5.0f);
    glVertex2f(cx + 2.0f, cy + 8.0f);
    glVertex2f(cx + 6.0f, cy + 9.0f);
    glVertex2f(cx + 10.0f, cy + 6.0f);
    glVertex2f(cx + 11.0f, cy + 1.0f);
    glVertex2f(cx + 7.0f, cy - 5.0f);
    glEnd();
    drawIllustrationEllipse(cx - 4.0f, cy + 4.0f, 2.0f, 1.6f, 1.0f, 0.98f,
                            0.94f, 0.82f);
    return;
  }
  if (emblem == HudAchievementIconKind::SpeechBubbleHeart) {
    drawRoundedRect(cx - 11.5f, cy - 5.0f, cx + 11.5f, cy + 10.5f, 5.5f, r, g,
                    b, 0.98f);
    drawMiniTriangle(cx - 6.5f, cy - 4.5f, cx - 1.0f, cy - 4.5f, cx - 9.5f,
                     cy - 11.5f, r, g, b, 0.98f);
    const float hy = cy + 2.4f;
    glColor4f(1.0f * tint, 0.34f * tint, 0.48f * tint, 0.98f);
    glBegin(GL_POLYGON);
    glVertex2f(cx, hy - 5.2f);
    glVertex2f(cx - 3.6f, hy - 1.8f);
    glVertex2f(cx - 5.4f, hy + 1.2f);
    glVertex2f(cx - 4.8f, hy + 3.8f);
    glVertex2f(cx - 2.8f, hy + 4.8f);
    glVertex2f(cx - 1.0f, hy + 4.2f);
    glVertex2f(cx, hy + 2.6f);
    glVertex2f(cx + 1.0f, hy + 4.2f);
    glVertex2f(cx + 2.8f, hy + 4.8f);
    glVertex2f(cx + 4.8f, hy + 3.8f);
    glVertex2f(cx + 5.4f, hy + 1.2f);
    glVertex2f(cx + 3.6f, hy - 1.8f);
    glEnd();
    return;
  }
  if (emblem == HudAchievementIconKind::ThreeStars) {
    const float starX[3] = {cx, cx - 7.0f, cx + 7.0f};
    const float starY[3] = {cy + 7.0f, cy - 6.0f, cy - 6.0f};
    glColor4f(r, g, b, 0.98f);
    for (int star = 0; star < 3; ++star) {
      glBegin(GL_TRIANGLE_FAN);
      glVertex2f(starX[star], starY[star]);
      for (int point = 0; point <= 10; ++point) {
        const float angle =
            0.5f * kHudPi + static_cast<float>(point) * kHudPi / 5.0f;
        const float radius = (point % 2 == 0) ? 5.7f : 2.6f;
        glVertex2f(starX[star] + std::cos(angle) * radius,
                   starY[star] + std::sin(angle) * radius);
      }
      glEnd();
    }
    return;
  }
  if (emblem == HudAchievementIconKind::ShiningToyChest) {
    drawRoundedRect(cx - 11.0f, cy - 8.0f, cx + 11.0f, cy + 4.0f, 3.0f, r, g, b,
                    1.0f);
    drawRoundedRect(cx - 13.0f, cy + 3.0f, cx + 13.0f, cy + 8.0f, 2.0f, 1.0f,
                    0.88f, 0.42f, 1.0f);
    drawRoundedRect(cx - 2.0f, cy - 8.0f, cx + 2.0f, cy + 7.0f, 1.0f, 0.50f,
                    0.26f, 0.10f, 1.0f);
    drawIllustrationEllipse(cx - 6.0f, cy + 10.0f, 2.4f, 2.4f, 0.42f, 0.92f,
                            0.98f, 1.0f);
    drawMiniTriangle(cx + 4.0f, cy + 8.0f, cx + 10.0f, cy + 8.0f, cx + 7.0f,
                     cy + 14.0f, 0.98f, 0.52f, 0.68f, 1.0f);
    glColor4f(1.0f, 0.94f, 0.62f, 1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(cx - 13.0f, cy + 13.0f);
    glVertex2f(cx - 10.0f, cy + 10.0f);
    glVertex2f(cx + 12.0f, cy + 13.0f);
    glVertex2f(cx + 10.0f, cy + 10.0f);
    glVertex2f(cx + 1.0f, cy + 14.0f);
    glVertex2f(cx + 1.0f, cy + 11.0f);
    glEnd();
    glLineWidth(1.0f);
    return;
  }

  glColor4f(r, g, b, 0.98f);
  if (kind == 0 || kind == 7) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int p = 0; p <= 10; ++p) {
      const float angle =
          -0.5f * kHudPi + static_cast<float>(p) * kHudPi / 5.0f;
      const float radius = (p % 2 == 0) ? 11.0f : 5.2f;
      glVertex2f(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
    }
    glEnd();
  } else if (kind == 1) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int p = 0; p <= 12; ++p) {
      const float angle = 2.0f * kHudPi * static_cast<float>(p) / 12.0f;
      const float radius = (p % 2 == 0) ? 11.0f : 8.0f;
      glVertex2f(cx + std::cos(angle) * radius,
                 cy + std::sin(angle) * radius * 0.68f);
    }
    glEnd();
    glColor4f(0.98f, 0.94f, 0.80f, 1.0f);
    drawRoundedRect(cx - 2.0f, cy - 1.5f, cx + 2.0f, cy + 1.5f, 1.0f, 0.98f,
                    0.94f, 0.80f, 1.0f);
  } else if (kind == 2) {
    glBegin(GL_POLYGON);
    glVertex2f(cx - 3.0f, cy + 12.0f);
    glVertex2f(cx + 5.0f, cy + 3.0f);
    glVertex2f(cx + 1.5f, cy + 3.0f);
    glVertex2f(cx + 5.0f, cy - 11.0f);
    glVertex2f(cx - 5.0f, cy - 1.0f);
    glVertex2f(cx - 1.0f, cy - 1.0f);
    glEnd();
  } else if (kind == 3) {
    for (int bar = 0; bar < 3; ++bar) {
      const float left = cx - 10.0f + static_cast<float>(bar) * 7.0f;
      const float top = cy - 7.0f + static_cast<float>(bar) * 4.0f;
      drawRoundedRect(left, cy - 10.0f, left + 4.0f, top + 8.0f, 1.5f, r, g, b,
                      0.98f);
    }
  } else if (kind == 4) {
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy - 11.0f);
    glVertex2f(cx - 11.0f, cy - 1.0f);
    glVertex2f(cx - 10.0f, cy + 7.0f);
    glVertex2f(cx - 5.0f, cy + 10.0f);
    glVertex2f(cx, cy + 5.0f);
    glVertex2f(cx + 5.0f, cy + 10.0f);
    glVertex2f(cx + 10.0f, cy + 7.0f);
    glVertex2f(cx + 11.0f, cy - 1.0f);
    glEnd();
  } else if (kind == 5) {
    drawRoundedRect(cx - 11.0f, cy - 6.0f, cx + 11.0f, cy + 9.0f, 4.0f, r, g, b,
                    0.98f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx - 4.0f, cy - 5.0f);
    glVertex2f(cx - 8.0f, cy - 12.0f);
    glVertex2f(cx + 1.0f, cy - 5.0f);
    glEnd();
  } else {
    drawRoundedRect(cx - 10.0f, cy - 2.0f, cx + 10.0f, cy + 10.0f, 3.0f, r, g,
                    b, 0.98f);
    drawRoundedRect(cx - 14.0f, cy + 8.0f, cx + 14.0f, cy + 12.0f, 2.0f, r, g,
                    b, 0.98f);
    drawRoundedRect(cx - 7.0f, cy - 10.0f, cx - 4.0f, cy + 1.0f, 1.5f, r, g, b,
                    0.98f);
    drawRoundedRect(cx + 4.0f, cy - 10.0f, cx + 7.0f, cy + 1.0f, 1.5f, r, g, b,
                    0.98f);
  }
}

} // namespace

// APRESENTACAO - Interface 2D sobre a cena 3D.
// Salvamos o estado grafico, desligamos luz/profundidade e usamos glOrtho em
// coordenadas de pixels. Assim, texto e botoes nao mudam com a camera do jogo.
// Ao terminar, restauramos matrizes/estados para nao contaminar o proximo desenho.
void HUD::render(const DebugHudSnapshot &snapshot, int viewportWidth,
                 int viewportHeight, HudHitAction hoveredAction) const {
  if (viewportWidth <= 0 || viewportHeight <= 0) {
    return;
  }
  initializeHudTextures();

  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT |
               GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_TEXTURE_BIT |
               GL_PIXEL_MODE_BIT);

  glDisable(GL_LIGHTING);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_FOG);
  glDisable(GL_TEXTURE_2D);

  glMatrixMode(GL_PROJECTION);
  glPushMatrix();
  glLoadIdentity();
  glOrtho(0.0, static_cast<double>(viewportWidth), 0.0,
          static_cast<double>(viewportHeight), -1.0, 1.0);

  glMatrixMode(GL_MODELVIEW);
  glPushMatrix();
  glLoadIdentity();

  // Efeito de fumaca na tela ao quebrar o escudo (mascara a remocao dos
  // obstaculos)
  if (snapshot.shieldSmokeIntensity > 0.005f) {
    const float w = static_cast<float>(viewportWidth);
    const float h = static_cast<float>(viewportHeight);
    const float inten = clamp(snapshot.shieldSmokeIntensity, 0.0f, 1.0f);
    const float spread = 1.0f - inten;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Veu suave central cobrindo a pista no pico da fumaca
    glColor4f(0.86f, 0.94f, 0.96f, 0.98f * inten);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(w, 0.0f);
    glVertex2f(w, h);
    glVertex2f(0.0f, h);
    glEnd();

    // 18 nuvens fofas de fumaca cartoon expandindo e dissipando pela tela
    struct SmokePuff {
      float nx;
      float ny;
      float rad;
      float dx;
      float dy;
      bool cyanTint;
    };
    const SmokePuff kPuffs[18] = {{0.50f, 0.48f, 0.24f, 0.00f, 0.04f, false},
                                  {0.34f, 0.45f, 0.22f, -0.14f, 0.03f, true},
                                  {0.66f, 0.45f, 0.22f, 0.14f, 0.03f, true},
                                  {0.20f, 0.52f, 0.20f, -0.18f, 0.08f, false},
                                  {0.80f, 0.52f, 0.20f, 0.18f, 0.08f, false},
                                  {0.42f, 0.62f, 0.21f, -0.07f, 0.12f, false},
                                  {0.58f, 0.62f, 0.21f, 0.07f, 0.12f, false},
                                  {0.28f, 0.30f, 0.22f, -0.15f, -0.08f, false},
                                  {0.72f, 0.30f, 0.22f, 0.15f, -0.08f, false},
                                  {0.50f, 0.26f, 0.23f, 0.00f, -0.10f, true},
                                  {0.14f, 0.28f, 0.19f, -0.16f, -0.06f, true},
                                  {0.86f, 0.28f, 0.19f, 0.16f, -0.06f, true},
                                  {0.18f, 0.72f, 0.18f, -0.14f, 0.14f, true},
                                  {0.82f, 0.72f, 0.18f, 0.14f, 0.14f, true},
                                  {0.50f, 0.75f, 0.19f, 0.00f, 0.15f, false},
                                  {0.36f, 0.55f, 0.17f, -0.09f, 0.06f, true},
                                  {0.64f, 0.55f, 0.17f, 0.09f, 0.06f, true},
                                  {0.50f, 0.40f, 0.20f, 0.00f, -0.03f, false}};
    const float baseDim = (w < h) ? w : h;
    for (int i = 0; i < 18; ++i) {
      const float cx = (kPuffs[i].nx + kPuffs[i].dx * spread) * w;
      const float cy = (kPuffs[i].ny + kPuffs[i].dy * spread) * h;
      const float r = kPuffs[i].rad * baseDim * (0.85f + 0.45f * spread);
      const float cr = kPuffs[i].cyanTint ? 0.72f : 0.94f;
      const float cg = kPuffs[i].cyanTint ? 0.94f : 0.97f;
      const float cb = kPuffs[i].cyanTint ? 0.98f : 0.99f;
      glBegin(GL_TRIANGLE_FAN);
      glColor4f(cr, cg, cb, 0.98f * inten);
      glVertex2f(cx, cy);
      glColor4f(cr, cg, cb, 0.0f);
      for (int s = 0; s <= 18; ++s) {
        const float a = 2.0f * kPi * static_cast<float>(s) / 18.0f;
        glVertex2f(cx + std::cos(a) * r, cy + std::sin(a) * r);
      }
      glEnd();
    }
  }

  if (snapshot.gameState == GameState::Menu) {
    drawMenuScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
    if (snapshot.exitConfirmationOpen) {
      drawExitConfirmation(viewportWidth, viewportHeight, hoveredAction);
    }
  } else if (snapshot.gameState == GameState::IntroCutscene) {
    drawIntroCutsceneOverlay(snapshot, viewportWidth, viewportHeight,
                             hoveredAction);
  } else {
    const bool cleanCaptureCutscene =
        snapshot.gameOverCaptureCutsceneActive &&
        (snapshot.gameState == GameState::GameOver ||
         snapshot.gameState == GameState::Victory);
    if (!cleanCaptureCutscene) {
      if (snapshot.gameMode == GameMode::Rescue) {
        drawRescueGameplayOverlay(snapshot, viewportWidth, viewportHeight,
                                  hoveredAction);
      } else {
        drawEscapeGameplayOverlay(snapshot, viewportWidth, viewportHeight,
                                  hoveredAction);
      }
    }

    if (snapshot.gameState == GameState::Paused) {
      drawPauseBanner(snapshot, viewportWidth, viewportHeight, hoveredAction);
    } else if (snapshot.gameState == GameState::GameOver) {
      drawGameOverScreen(snapshot, viewportWidth, viewportHeight,
                         hoveredAction);
    } else if (snapshot.gameState == GameState::Victory) {
      drawVictoryScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
    }
  }

  if (!snapshot.exitConfirmationOpen) {
    drawAudioControlWidget(snapshot, viewportWidth, viewportHeight,
                           hoveredAction);
  }

  if (snapshot.renderOptions.debugOverlay) {
    drawDebugPanel(snapshot, viewportWidth, viewportHeight);
  }

  glPopMatrix();
  glMatrixMode(GL_PROJECTION);
  glPopMatrix();
  glMatrixMode(GL_MODELVIEW);

  glPopAttrib();
}

void HUD::shutdown() const { shutdownHudTextures(); }

static void drawPowerUpIcon2D(int kind, float cx, float cy, float r, float g,
                              float b);
static void drawSkillIcon2D(HudSkillIconKind kind, float cx, float cy, float r,
                            float g, float b);

static void drawRescueItemIllustration(int kind, float cx, float cy, float r,
                                       float g, float b) {
  glColor4f(r, g, b, 0.98f);
  if (kind == 0) {
    drawRoundedRect(cx - 12.0f, cy - 7.0f, cx + 12.0f, cy + 7.0f, 6.0f, r, g, b,
                    1.0f);
    glColor4f(0.98f, 0.91f, 0.70f, 1.0f);
    for (int i = 0; i < 3; ++i) {
      const float dotX = cx - 6.0f + static_cast<float>(i) * 6.0f;
      glBegin(GL_TRIANGLE_FAN);
      glVertex2f(dotX, cy);
      for (int s = 0; s <= 8; ++s) {
        const float a = 2.0f * kHudPi * static_cast<float>(s) / 8.0f;
        glVertex2f(dotX + std::cos(a) * 1.4f, cy + std::sin(a) * 1.4f);
      }
      glEnd();
    }
  } else if (kind == 1) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int s = 0; s <= 16; ++s) {
      const float a = 2.0f * kHudPi * static_cast<float>(s) / 16.0f;
      glVertex2f(cx + std::cos(a) * 10.0f, cy + std::sin(a) * 10.0f);
    }
    glEnd();
    glColor4f(0.98f, 0.94f, 0.82f, 1.0f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_STRIP);
    glVertex2f(cx - 7.0f, cy - 4.0f);
    glVertex2f(cx, cy);
    glVertex2f(cx + 7.0f, cy + 4.0f);
    glEnd();
    glLineWidth(1.0f);
  } else if (kind == 2) {
    glColor4f(r, g, b, 0.98f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int s = 0; s <= 12; ++s) {
      const float a = 2.0f * kHudPi * static_cast<float>(s) / 12.0f;
      glVertex2f(cx + std::cos(a) * 3.0f, cy + std::sin(a) * 3.0f);
    }
    glEnd();
    glLineWidth(2.0f);
    for (int ring = 0; ring < 2; ++ring) {
      const float radius = 7.0f + 4.0f * static_cast<float>(ring);
      glBegin(GL_LINE_STRIP);
      for (int s = -4; s <= 4; ++s) {
        const float angle = static_cast<float>(s) * 0.22f;
        glVertex2f(cx + std::cos(angle) * radius,
                   cy + std::sin(angle) * radius);
      }
      glEnd();
    }
    glLineWidth(1.0f);
  } else {
    drawRoundedRect(cx - 8.0f, cy - 5.0f, cx + 8.0f, cy + 6.0f, 4.0f, r, g, b,
                    0.98f);
    for (int finger = 0; finger < 3; ++finger) {
      const float fx = cx - 6.0f + static_cast<float>(finger) * 6.0f;
      drawRoundedRect(fx, cy + 3.0f, fx + 3.0f, cy + 11.0f, 1.5f, r, g, b,
                      0.98f);
    }
  }
}

void HUD::drawMenuScreen(const DebugHudSnapshot &snapshot, int width,
                         int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const bool mainScreen =
      HUD::usesInitialMenuBackdropImage(snapshot.menuScreen);
  const GLuint backdropTexture = mainScreen
                                     ? fontRuntime().initialMenuTexture
                                     : fontRuntime().secondaryMenuTexture;
  if (HUD::usesMenuBackdropImage(snapshot.menuScreen)) {
    drawMenuBackdropImage(backdropTexture, w, h);
  }
  drawFilledRect(0.0f, 0.0f, w, h, 0.05f, 0.07f, 0.11f,
                 mainScreen ? 0.0f : 0.58f);

  const HudRect card = computeMenuCardRect(snapshot.menuScreen, width, height);
  const float x0 = card.x0;
  const float x1 = card.x1;
  const float y1 = card.y1;
  const float cx = (x0 + x1) * 0.5f;

  char line[192];

  if (snapshot.menuScreen == MenuScreen::ModeSelect) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    drawCenteredBoldString(HudRect(x0, y1 - 188.0f, x1, y1 - 156.0f),
                           &kMediumFontToken, -6.0f, "Selecione um modo", 0.45f,
                           0.94f, 0.98f);

    const char *titles[2] = {"MODO FUGA", "MODO RESGATE"};
    const char *roles[2] = {"Cachorro", "Tutora"};
    const char *desc1[2] = {"Fuja da tutora pela vizinhanca",
                            "Persiga e atraia com petiscos [E]"};
    const char *desc2[2] = {"Travessura [E] e recorde de pts",
                            "Capture [F] antes dos 40 metros"};

    for (int i = 0; i < 2; ++i) {
      const HudRect rawBox = modeSelectCardRect(card, i);
      const bool hovered =
          (i == 0 && hoveredAction == HudHitAction::ModeEscape) ||
          (i == 1 && hoveredAction == HudHitAction::ModeRescue);
      const bool sel = (snapshot.modeSelectedOption == i);
      const bool rescueCard = (i == 1);
      const float liftY = (sel || hovered) ? 2.0f : 0.0f;
      const HudRect box(rawBox.x0, rawBox.y0 + liftY, rawBox.x1,
                        rawBox.y1 + liftY);

      if (sel || hovered) {
        drawRoundedRect(box.x0 + 2.0f, box.y0 - 4.0f, box.x1 + 2.0f,
                        box.y1 - 4.0f, 14.0f, 0.02f, 0.03f, 0.06f, 0.40f);
      }

      if (sel) {
        if (rescueCard) {
          drawRoundedRect(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.12f, 0.25f,
                          0.22f, 0.96f);
          drawRoundedRect(box.x0 + 8.0f, box.y1 - 10.0f, box.x1 - 8.0f,
                          box.y1 - 4.0f, 3.0f, 0.34f, 0.96f, 0.64f, 0.95f);
          drawRoundedRectOutline(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.42f,
                                 0.98f, 0.68f, 0.98f, 1.8f);
        } else {
          drawRoundedRect(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.23f, 0.20f,
                          0.14f, 0.96f);
          drawRoundedRect(box.x0 + 8.0f, box.y1 - 10.0f, box.x1 - 8.0f,
                          box.y1 - 4.0f, 3.0f, 0.98f, 0.72f, 0.24f, 0.98f);
          drawRoundedRectOutline(box.x0, box.y0, box.x1, box.y1, 14.0f, 1.00f,
                                 0.84f, 0.38f, 0.98f, 1.8f);
        }
      } else if (hovered) {
        drawRoundedRect(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.19f, 0.25f,
                        0.34f, 0.94f);
        drawRoundedRect(box.x0 + 8.0f, box.y1 - 10.0f, box.x1 - 8.0f,
                        box.y1 - 4.0f, 3.0f, rescueCard ? 0.34f : 0.98f,
                        rescueCard ? 0.88f : 0.74f, rescueCard ? 0.60f : 0.28f,
                        0.80f);
        drawRoundedRectOutline(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.86f,
                               0.90f, 0.96f, 0.78f, 1.5f);
      } else {
        drawRoundedRect(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.13f, 0.17f,
                        0.25f, 0.88f);
        drawRoundedRect(box.x0 + 8.0f, box.y1 - 10.0f, box.x1 - 8.0f,
                        box.y1 - 4.0f, 3.0f, rescueCard ? 0.28f : 0.88f,
                        rescueCard ? 0.74f : 0.64f, rescueCard ? 0.52f : 0.24f,
                        0.60f);
        drawRoundedRectOutline(box.x0, box.y0, box.x1, box.y1, 14.0f, 0.56f,
                               0.64f, 0.76f, 0.42f, 1.2f);
      }

      const float titleR = rescueCard ? 0.44f : 1.00f;
      const float titleG = rescueCard ? 0.98f : 0.86f;
      const float titleB = rescueCard ? 0.68f : 0.42f;
      drawCenteredBoldString(
          HudRect(box.x0, box.y1 - 42.0f, box.x1, box.y1 - 16.0f),
          &kMediumFontToken, -6.0f, titles[i], titleR, titleG, titleB);
      drawCenteredBoldString(
          HudRect(box.x0, box.y1 - 66.0f, box.x1, box.y1 - 46.0f),
          &kSmallFontToken, -4.0f, roles[i], 0.96f, 0.97f, 0.99f);

      glColor3f(0.84f, 0.90f, 0.96f);
      drawCenteredTrueTypeString(
          HudRect(box.x0 + 8.0f, box.y1 - 94.0f, box.x1 - 8.0f, box.y1 - 74.0f),
          &kSmallFontToken, -4.0f, desc1[i]);
      drawCenteredTrueTypeString(HudRect(box.x0 + 8.0f, box.y1 - 114.0f,
                                         box.x1 - 8.0f, box.y1 - 94.0f),
                                 &kSmallFontToken, -4.0f, desc2[i]);
    }
    return;
  }

  if (snapshot.menuScreen == MenuScreen::DogSelect) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    const bool rescueMode = (snapshot.gameMode == GameMode::Rescue);
    drawCenteredBoldString(
        HudRect(x0, y1 - 156.0f, x1, y1 - 128.0f), &kMediumFontToken, -6.0f,
        "Escolha os personagens", rescueMode ? 0.40f : 0.45f,
        rescueMode ? 0.96f : 0.94f, rescueMode ? 0.66f : 0.98f);

    // Coluna esquerda: Cachorro (vitrine 3D + nome proprio + descricao)
    int pvX = 0;
    int pvY = 0;
    int pvW = 0;
    int pvH = 0;
    dogSelectPreviewRect(width, height, pvX, pvY, pvW, pvH);
    const float px0 = static_cast<float>(pvX);
    const float py0 = static_cast<float>(pvY);
    const float px1 = px0 + static_cast<float>(pvW);
    const float py1 = py0 + static_cast<float>(pvH);
    const float leftCx = 0.5f * (px0 + px1);
    const bool dogFocused = (snapshot.characterSelectFocus == 0);

    drawCenteredBoldString(
        HudRect(px0, py1 + 2.0f, px1, py1 + 20.0f), &kSmallFontToken, -4.0f,
        snapshot.selectedDogGender == DogGender::Female ? "CADELA" : "CACHORRO",
        dogFocused ? 1.00f : 0.72f, dogFocused ? 0.88f : 0.78f,
        dogFocused ? 0.44f : 0.86f);
    drawRoundedRect(px0, py0, px1, py1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(
        px0, py0, px1, py1, 12.0f, dogFocused ? 0.98f : 0.50f,
        dogFocused ? 0.82f : 0.60f, dogFocused ? 0.42f : 0.72f,
        dogFocused ? 0.96f : 0.55f, dogFocused ? 2.0f : 1.2f);

    if (snapshot.selectableDogCount > 1) {
      drawPillButton(dogSelectPrevRect(width, height), &kMediumFontToken, "<",
                     PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::DogPrev);
      drawPillButton(dogSelectNextRect(width, height), &kMediumFontToken, ">",
                     PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::DogNext);
    }

    const char *dogName = (snapshot.selectedDogName[0] != '\0')
                              ? snapshot.selectedDogName
                              : "Bela";

    drawCenteredBoldString(
        HudRect(leftCx - 150.0f, py0 - 26.0f, leftCx + 150.0f, py0 - 4.0f),
        &kMediumFontToken, -6.0f, dogName, 1.0f, 0.90f, 0.50f);

    glColor3f(0.86f, 0.92f, 0.97f);
    float dogDescY = py0 - 46.0f;
    drawWrappedTrueTypeString(leftCx - 148.0f, dogDescY, 296.0f, 18.0f,
                              &kSmallFontToken, snapshot.selectedDogDescription,
                              0.0f, true);

    // Coluna direita: Tutora (vitrine 3D + nome + estilo)
    int ovX = 0;
    int ovY = 0;
    int ovW = 0;
    int ovH = 0;
    ownerSelectPreviewRect(width, height, ovX, ovY, ovW, ovH);
    const float ox0 = static_cast<float>(ovX);
    const float oy0 = static_cast<float>(ovY);
    const float ox1 = ox0 + static_cast<float>(ovW);
    const float oy1 = oy0 + static_cast<float>(ovH);
    const float rightCx = 0.5f * (ox0 + ox1);
    const bool ownerFocused = (snapshot.characterSelectFocus == 1);

    drawCenteredBoldString(
        HudRect(ox0, oy1 + 2.0f, ox1, oy1 + 20.0f), &kSmallFontToken, -4.0f,
        "TUTORA", ownerFocused ? 0.42f : 0.72f, ownerFocused ? 0.96f : 0.78f,
        ownerFocused ? 0.68f : 0.86f);
    drawRoundedRect(ox0, oy0, ox1, oy1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(
        ox0, oy0, ox1, oy1, 12.0f, ownerFocused ? 0.40f : 0.50f,
        ownerFocused ? 0.96f : 0.60f, ownerFocused ? 0.66f : 0.72f,
        ownerFocused ? 0.96f : 0.55f, ownerFocused ? 2.0f : 1.2f);

    if (snapshot.selectableOwnerCount > 1) {
      drawPillButton(ownerSelectPrevRect(width, height), &kMediumFontToken, "<",
                     PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::OwnerPrev, true);
      drawPillButton(ownerSelectNextRect(width, height), &kMediumFontToken, ">",
                     PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::OwnerNext, true);
    }

    const char *ownerName = (snapshot.selectedOwnerName[0] != '\0')
                                ? snapshot.selectedOwnerName
                                : "Clara";
    drawCenteredBoldString(
        HudRect(rightCx - 150.0f, oy0 - 26.0f, rightCx + 150.0f, oy0 - 4.0f),
        &kMediumFontToken, -6.0f, ownerName, 0.42f, 0.98f, 0.68f);

    glColor3f(0.86f, 0.92f, 0.97f);
    float ownerDescY = oy0 - 46.0f;
    drawWrappedTrueTypeString(rightCx - 148.0f, ownerDescY, 296.0f, 18.0f,
                              &kSmallFontToken,
                              snapshot.selectedOwnerDescription, 0.0f, true);

    drawPillButton(dogSelectConfirmRect(card), &kMediumFontToken,
                   snapshot.characterSelectFromMain ? "CONFIRMAR" : "INICIAR",
                   PillVariant::Primary, true,
                   hoveredAction == HudHitAction::DogConfirm, rescueMode);
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Instructions) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    const int activeTab = clamp(snapshot.instructionsTab, 0, 2);
    const char *tabLabels[3] = {"1. Controles e Pista", "2. Modo Fuga",
                                "3. Modo Resgate"};
    const char *pageTitles[3] = {"Controles e Pista", "Modo Fuga",
                                 "Modo Resgate"};
    drawCenteredBoldString(
        HudRect(x0 + 110.0f, y1 - 150.0f, x1 - 160.0f, y1 - 120.0f),
        &kMediumFontToken, -6.0f, pageTitles[activeTab], 0.45f, 0.94f, 0.98f);
    const HudHitAction tabActions[3] = {HudHitAction::InstrTab0,
                                        HudHitAction::InstrTab1,
                                        HudHitAction::InstrTab2};
    for (int t = 0; t < 3; ++t) {
      drawPillButton(
          instructionsTabRect(card, t), &kSmallFontToken, tabLabels[t],
          (activeTab == t) ? PillVariant::Primary : PillVariant::Secondary,
          activeTab == t, hoveredAction == tabActions[t], (t == 2));
    }

    const float contentX0 = x0 + 24.0f;
    const float contentX1 = x1 - 24.0f;
    const float contentY0 = card.y0 + 20.0f;
    const float contentY1 = y1 - 214.0f;

    if (activeTab == 0) {
      // Faixa superior de controles ilustrados
      const float keysTop = contentY1 - 10.0f;
      const float keysBot = keysTop - 126.0f;
      drawRoundedRect(contentX0, keysBot, contentX1, keysTop, 12.0f, 0.12f,
                      0.17f, 0.25f, 0.92f);
      drawRoundedRectOutline(contentX0, keysBot, contentX1, keysTop, 12.0f,
                             0.42f, 0.86f, 0.98f, 0.60f, 1.4f);
      drawBoldTrueTypeString(contentX0 + 16.0f, keysTop - 22.0f,
                             &kSmallFontToken,
                             "CONTROLES ESSENCIAIS (TOQUE/CLIQUE OU TECLADO)",
                             0.48f, 0.94f, 0.98f);

      const struct {
        const char *key;
        const char *title;
        const char *desc;
        float r, g, b;
      } kControls[4] = {{"A / D / <- / ->", "Trocar faixa",
                         "Mova entre esquerda, centro e direita", 0.38f, 0.90f,
                         0.98f},
                        {"W / CIMA / ESPACO", "Saltar", "Pule cones e rampas",
                         0.98f, 0.84f, 0.34f},
                        {"S / BAIXO", "Agachar / Cair",
                         "Passa barreiras & fast-fall", 0.42f, 0.96f, 0.64f},
                        {"C  |  P", "Camera / Pausa", "Alterna visao ou pausa",
                         0.94f, 0.68f, 0.96f}};
      const float kItemW = ((contentX1 - contentX0) - 32.0f) / 4.0f;
      for (int k = 0; k < 4; ++k) {
        const float itemX0 = contentX0 + 16.0f + static_cast<float>(k) * kItemW;
        const float itemX1 = itemX0 + kItemW;
        const float keyW = (k == 0) ? 176.0f : 150.0f;
        const float keyX0 = itemX0 + (kItemW - keyW) * 0.5f;
        drawKeyCap(keyX0, keysTop - 72.0f, keyX0 + keyW, keysTop - 40.0f,
                   kControls[k].key, kControls[k].r, kControls[k].g,
                   kControls[k].b);
        drawCenteredTrueTypeString(
            HudRect(itemX0, keysTop - 102.0f, itemX1, keysTop - 82.0f),
            &kSmallFontToken, 0.0f, kControls[k].title);
        glColor3f(0.86f, 0.92f, 0.96f);
        drawCenteredTrueTypeString(
            HudRect(itemX0, keysTop - 120.0f, itemX1, keysTop - 104.0f),
            &kSmallFontToken, 2.0f, kControls[k].desc);
      }

      // 3 cards visuais de pista vertical e eventos dinamicos
      const float availableRowHeight = keysBot - 14.0f - contentY0;
      const float rowHeight = clamp(availableRowHeight, 190.0f, 226.0f);
      const float rowTop = contentY0 + (availableRowHeight + rowHeight) * 0.5f;
      const float rowBot = rowTop - rowHeight;
      const float card3W = ((contentX1 - contentX0) - 24.0f) / 3.0f;
      for (int c = 0; c < 3; ++c) {
        const float cx0 = contentX0 + static_cast<float>(c) * (card3W + 12.0f);
        const float cx1 = cx0 + card3W;
        drawRoundedRect(cx0, rowBot, cx1, rowTop, 12.0f, 0.13f, 0.18f, 0.27f,
                        0.92f);
        drawRoundedRectOutline(cx0, rowBot, cx1, rowTop, 12.0f,
                               (c == 0) ? 0.98f : ((c == 1) ? 0.34f : 0.96f),
                               (c == 0) ? 0.78f : ((c == 1) ? 0.92f : 0.56f),
                               (c == 0) ? 0.32f : ((c == 1) ? 0.98f : 0.34f),
                               0.72f, 1.4f);

        // Ilustracoes da pista representam os objetos usados pelo jogo.
        const float iconX0 = cx0 + 14.0f;
        const float iconY0 = rowTop - 88.0f;
        drawRoundedRect(iconX0, iconY0, cx1 - 14.0f, rowTop - 16.0f, 8.0f,
                        0.08f, 0.11f, 0.17f, 0.95f);
        drawInstructionStreetIllustration(HUD::streetIllustrationKind(c),
                                          iconX0, iconY0, cx1 - 14.0f,
                                          rowTop - 16.0f);
        if (c == 0) {
          drawBoldTrueTypeString(cx0 + 14.0f, rowTop - 112.0f, &kSmallFontToken,
                                 "RAMPAS & VEICULOS", 0.98f, 0.84f, 0.40f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedTrueTypeString(cx0 + 14.0f, ty, card3W - 28.0f, 16.0f,
                                    &kSmallFontToken,
                                    "Suba rampas para correr em cima de vans e "
                                    "caminhoes. Cuidado com a frente!",
                                    0.0f);
        } else if (c == 1) {
          drawBoldTrueTypeString(cx0 + 14.0f, rowTop - 112.0f, &kSmallFontToken,
                                 "TRAMPOLINS & MUROS", 0.36f, 0.94f, 0.98f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedTrueTypeString(
              cx0 + 14.0f, ty, card3W - 28.0f, 16.0f, &kSmallFontToken,
              "Trampolins lancam automaticamente por cima "
              "de muros altos (sem pular no topo!).",
              0.0f);
        } else {
          drawBoldTrueTypeString(cx0 + 14.0f, rowTop - 112.0f, &kSmallFontToken,
                                 "DESAFIOS DA RUA", 0.98f, 0.66f, 0.42f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedTrueTypeString(
              cx0 + 14.0f, ty, card3W - 28.0f, 16.0f, &kSmallFontToken,
              "Desvie de lama, irrigadores, bolas rolantes "
              "e cancelas temporizadas.",
              0.0f);
        }
      }
      return;
    }

    if (activeTab == 1) {
      // 4 cards visuais quadrados de Modo Fuga (Coleira, Superpulo, Superfaro,
      // Travessura+Combos)
      const float gap = 16.0f;
      const float maxCardW = ((contentX1 - contentX0) - gap * 3.0f) / 4.0f;
      const float boxW = clamp(maxCardW, 180.0f, 260.0f);
      const float boxH = clamp(contentY1 - contentY0 - 24.0f, 180.0f, boxW);
      const float totalRowW = boxW * 4.0f + gap * 3.0f;
      const float rowStartX = 0.5f * (contentX0 + contentX1) - totalRowW * 0.5f;
      const float cardsTop =
          contentY0 + ((contentY1 - contentY0) + boxH) * 0.5f;
      const struct {
        const char *title;
        const char *badge;
        const char *body;
        float r, g, b;
      } kEscapeCards[4] = {{"COLEIRA PROTETORA", "15s  |  Escudo",
                            "Absorve a proxima colisao com deslocamento seguro "
                            "para fora do perigo.",
                            0.22f, 0.90f, 0.96f},
                           {"SUPERPULO (BOTINHAS)", "8s  |  Salto +26%",
                            "Botinhas aumentam o salto para alcancar tetos de "
                            "vans e caixas.",
                            0.26f, 0.92f, 0.58f},
                           {"SUPERFARO", "10s  |  Alcance 4.6m",
                            "Ondas olfativas atraem biscoitos proximos "
                            "automaticamente (bloqueado por muros).",
                            1.00f, 0.80f, 0.26f},
                           {"TRAVESSURA [E] & COMBO",
                            "+30% vel / 4s  |  combos 1x-4x",
                            "Destrói obstáculos ao contato. Combos contam "
                            "superações elegíveis e destruições.",
                            0.98f, 0.54f, 0.36f}};

      for (int idx = 0; idx < 4; ++idx) {
        const float cx0 = rowStartX + static_cast<float>(idx) * (boxW + gap);
        const float cy1 = cardsTop;
        const float cy0 = cy1 - boxH;
        const float r = kEscapeCards[idx].r;
        const float g = kEscapeCards[idx].g;
        const float b = kEscapeCards[idx].b;

        drawRoundedRect(cx0, cy0, cx0 + boxW, cy1, 16.0f, 0.13f, 0.18f, 0.27f,
                        0.94f);
        drawRoundedRectOutline(cx0, cy0, cx0 + boxW, cy1, 16.0f, r, g, b, 0.80f,
                               1.5f);

        // Icone ilustrado compacto no topo do card
        const float iconCx = cx0 + 39.0f;
        const float iconCy = cy1 - 39.0f;
        drawRoundedRect(cx0 + 16.0f, iconCy - 23.0f, cx0 + 62.0f,
                        iconCy + 23.0f, 11.0f, r * 0.25f, g * 0.25f, b * 0.25f,
                        0.92f);
        drawRoundedRectOutline(cx0 + 16.0f, iconCy - 23.0f, cx0 + 62.0f,
                               iconCy + 23.0f, 11.0f, r, g, b, 0.95f, 1.5f);
        if (idx < 3) {
          drawPowerUpIcon2D(idx, iconCx, iconCy - 1.0f, r, g, b);
        } else {
          drawMiniTriangle(iconCx - 5.0f, iconCy + 9.0f, iconCx + 4.0f,
                           iconCy + 9.0f, iconCx - 2.0f, iconCy - 1.0f, r, g, b,
                           0.98f);
          drawMiniTriangle(iconCx - 1.0f, iconCy + 1.0f, iconCx + 7.0f,
                           iconCy + 1.0f, iconCx - 5.0f, iconCy - 10.0f, r, g,
                           b, 0.98f);
        }

        drawBoldTrueTypeString(cx0 + 16.0f, cy1 - 86.0f, &kSkillBodyFontToken,
                               kEscapeCards[idx].title, r, g, b);
        drawBoldTrueTypeString(cx0 + 16.0f, cy1 - 110.0f, &kSmallFontToken,
                               kEscapeCards[idx].badge, 0.98f, 0.92f, 0.72f);
        glColor3f(0.90f, 0.94f, 0.98f);
        float ty = cy1 - 138.0f;
        drawWrappedTrueTypeString(cx0 + 16.0f, ty, boxW - 32.0f, 19.0f,
                                  &kSmallFontToken, kEscapeCards[idx].body,
                                  0.0f);
      }
      return;
    }

    // Tab 2: 4 cards visuais quadrados de Modo Resgate
    const float gap = 16.0f;
    const float maxCardW = ((contentX1 - contentX0) - gap * 3.0f) / 4.0f;
    const float boxW = clamp(maxCardW, 180.0f, 260.0f);
    const float boxH = clamp(contentY1 - contentY0 - 24.0f, 180.0f, boxW);
    const float totalRowW = boxW * 4.0f + gap * 3.0f;
    const float rowStartX = 0.5f * (contentX0 + contentX1) - totalRowW * 0.5f;
    const float cardsTop = contentY0 + ((contentY1 - contentY0) + boxH) * 0.5f;
    const struct {
      const char *key;
      const char *title;
      const char *badge;
      const char *body;
      float r, g, b;
    } kRescueCards[4] = {{"E / ESQ", "PETISCO CONVENCIONAL",
                          "Ate 5  |  20m  |  2s",
                          "Reduz a velocidade do alvo em 35% por 2s "
                          "(funciona ate em plataformas).",
                          0.98f, 0.80f, 0.28f},
                         {"T", "BRINQUEDO FAVORITO", "Ate 2  |  20m  |  3s",
                          "Item coletavel especial! Atracao mais longa (-35% "
                          "vel por 3s) sem perder ritmo.",
                          1.00f, 0.44f, 0.64f},
                         {"Q", "CHAMAR PELO NOME", "12m  |  Recarga 12s",
                          "Habilidade direta! Provoca hesitacao de 1s "
                          "sem precisar gastar itens.",
                          0.42f, 0.90f, 0.98f},
                         {"F / DIR", "CAPTURA MANUAL", "Objetivo  |  Antes 40m",
                          "Aproxime-se na mesma faixa/altura sem obstaculo no "
                          "caminho e pressione [F]!",
                          0.34f, 0.98f, 0.64f}};

    for (int idx = 0; idx < 4; ++idx) {
      const float cx0 = rowStartX + static_cast<float>(idx) * (boxW + gap);
      const float cy1 = cardsTop;
      const float cy0 = cy1 - boxH;
      const float r = kRescueCards[idx].r;
      const float g = kRescueCards[idx].g;
      const float b = kRescueCards[idx].b;

      drawRoundedRect(cx0, cy0, cx0 + boxW, cy1, 16.0f, 0.11f, 0.19f, 0.22f,
                      0.94f);
      drawRoundedRectOutline(cx0, cy0, cx0 + boxW, cy1, 16.0f, r, g, b, 0.82f,
                             1.5f);

      drawKeyCap(cx0 + 16.0f, cy1 - 52.0f, cx0 + 74.0f, cy1 - 20.0f,
                 kRescueCards[idx].key, r, g, b);
      drawRescueItemIllustration(idx, cx0 + 102.0f, cy1 - 36.0f, r, g, b);
      drawBoldTrueTypeString(cx0 + 16.0f, cy1 - 82.0f, &kSkillBodyFontToken,
                             kRescueCards[idx].title, r, g, b);
      drawBoldTrueTypeString(cx0 + 16.0f, cy1 - 106.0f, &kSmallFontToken,
                             kRescueCards[idx].badge, 0.98f, 0.92f, 0.72f);
      glColor3f(0.90f, 0.95f, 0.96f);
      float ty = cy1 - 134.0f;
      drawWrappedTrueTypeString(cx0 + 16.0f, ty, boxW - 32.0f, 19.0f,
                                &kSmallFontToken, kRescueCards[idx].body, 0.0f);
    }
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Records) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    const float centerY = (card.y0 + card.y1) * 0.5f;
    const float recordLeft = cx - 360.0f;
    const float recordRight = cx + 360.0f;
    drawCenteredBoldString(
        HudRect(recordLeft, centerY + 112.0f, recordRight, centerY + 144.0f),
        &kMediumFontToken, -6.0f, "Recordes pessoais", 0.45f, 0.94f, 0.98f);

    // Card Modo Fuga
    drawRoundedRect(recordLeft, centerY + 12.0f, recordRight, centerY + 92.0f,
                    12.0f, 0.14f, 0.18f, 0.26f, 0.90f);
    drawRoundedRectOutline(recordLeft, centerY + 12.0f, recordRight,
                           centerY + 92.0f, 12.0f, 0.98f, 0.80f, 0.36f, 0.78f,
                           1.4f);
    drawBoldTrueTypeString(recordLeft + 20.0f, centerY + 60.0f,
                           &kMediumFontToken, "MODO FUGA (Maior Pontuacao)",
                           1.0f, 0.86f, 0.44f);
    std::snprintf(line, sizeof(line), "%d pontos", snapshot.highScore);
    drawBoldTrueTypeString(recordLeft + 20.0f, centerY + 26.0f,
                           &kMediumFontToken, line, 0.96f, 0.98f, 1.0f);

    // Card Modo Resgate
    drawRoundedRect(recordLeft, centerY - 92.0f, recordRight, centerY - 12.0f,
                    12.0f, 0.14f, 0.18f, 0.26f, 0.90f);
    drawRoundedRectOutline(recordLeft, centerY - 92.0f, recordRight,
                           centerY - 12.0f, 12.0f, 0.36f, 0.94f, 0.62f, 0.78f,
                           1.4f);
    drawBoldTrueTypeString(
        recordLeft + 20.0f, centerY - 44.0f, &kMediumFontToken,
        "MODO RESGATE (Menor Tempo ate a Captura)", 0.40f, 0.96f, 0.64f);
    if (snapshot.hasRescueRecord) {
      std::snprintf(line, sizeof(line), "%.2f segundos",
                    static_cast<double>(snapshot.rescueBestTime));
    } else {
      std::snprintf(line, sizeof(line), "Sem recorde registrado ainda");
    }
    drawBoldTrueTypeString(recordLeft + 20.0f, centerY - 78.0f,
                           &kMediumFontToken, line, 0.96f, 0.98f, 1.0f);

    // Resumo de Conquistas & Selecao Atual
    const char *dogLabel = (snapshot.selectedDogName[0] != '\0')
                               ? snapshot.selectedDogName
                               : "Bela";
    std::snprintf(
        line, sizeof(line), "Conquistas: %d/%d  |  Cachorro atual: %s (%s)",
        snapshot.unlockedAchievementCount,
        (snapshot.achievementCount > 0) ? snapshot.achievementCount : 8,
        dogLabel,
        (snapshot.selectedDogBreedName[0] != '\0')
            ? snapshot.selectedDogBreedName
            : "Poodle");
    glColor3f(0.84f, 0.92f, 0.98f);
    drawCenteredTrueTypeString(
        HudRect(x0 + 24.0f, centerY - 148.0f, x1 - 24.0f, centerY - 108.0f),
        &kRecordsSummaryFontToken, -6.0f, line);
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Achievements) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    drawCenteredBoldString(
        HudRect(x0 + 120.0f, y1 - 158.0f, x1 - 120.0f, y1 - 126.0f),
        &kMediumFontToken, -6.0f, "Conquistas", 0.42f, 0.96f, 0.72f);

    const float availW = (x1 - x0) - 48.0f;
    const float gridW = (availW < 940.0f) ? availW : 940.0f;
    const float gapX = 16.0f;
    const float gapY = 12.0f;
    const float gx0 = cx - gridW * 0.5f;
    const float gy0 = card.y0 + 22.0f;
    const float gy1 = y1 - 170.0f;
    const float availH = gy1 - gy0;
    const float colW = (gridW - gapX) * 0.5f;
    const float maxRowH = (availH - gapY * 3.0f) * 0.25f;
    const float rowH = clamp(maxRowH, 68.0f, 84.0f);
    const float totalGridH = rowH * 4.0f + gapY * 3.0f;
    const float gyTop = gy0 + (availH + totalGridH) * 0.5f;

    const int count =
        (snapshot.achievementCount < 8) ? snapshot.achievementCount : 8;
    for (int i = 0; i < count; ++i) {
      const int col = i % 2;
      const int row = i / 2;
      const float ax0 = gx0 + static_cast<float>(col) * (colW + gapX);
      const float ay1 = gyTop - static_cast<float>(row) * (rowH + gapY);
      const float ay0 = ay1 - rowH;
      const HudAchievementSummary &ach = snapshot.achievements[i];
      const bool unlocked = ach.unlocked;

      drawRoundedRect(ax0, ay0, ax0 + colW, ay1, 18.0f,
                      unlocked ? 0.12f : 0.10f, unlocked ? 0.23f : 0.14f,
                      unlocked ? 0.20f : 0.21f, 0.94f);
      drawRoundedRectOutline(ax0, ay0, ax0 + colW, ay1, 18.0f,
                             unlocked ? 0.34f : 0.45f, unlocked ? 0.96f : 0.54f,
                             unlocked ? 0.64f : 0.68f, unlocked ? 0.92f : 0.45f,
                             1.3f);

      drawAchievementEmblem(i, ax0 + 26.0f, ay1 - 28.0f, unlocked);
      drawBoldTrueTypeString(ax0 + 50.0f, ay1 - 23.0f, &kSmallFontToken,
                             ach.title, unlocked ? 0.48f : 0.92f,
                             unlocked ? 0.98f : 0.94f,
                             unlocked ? 0.68f : 0.98f);

      if (unlocked) {
        drawBoldTrueTypeString(ax0 + colW - 118.0f, ay1 - 23.0f,
                               &kSmallFontToken, "CONQUISTADA", 1.0f, 0.88f,
                               0.34f);
      } else {
        std::snprintf(line, sizeof(line), "%d / %d", ach.progress, ach.target);
        glColor3f(0.76f, 0.84f, 0.94f);
        drawTrueTypeString(ax0 + colW - 56.0f, ay1 - 23.0f, &kSmallFontToken,
                           line);
      }

      glColor3f(0.84f, 0.90f, 0.96f);
      drawTrueTypeString(ax0 + 50.0f, ay1 - 44.0f, &kSmallFontToken,
                         ach.description);

      const float pbX0 = ax0 + 50.0f;
      const float pbX1 = ax0 + colW - 16.0f;
      const float pbY0 = ay0 + 11.0f;
      const float pbY1 = pbY0 + 7.0f;
      drawRoundedRect(pbX0, pbY0, pbX1, pbY1, 3.5f, 0.16f, 0.20f, 0.28f, 0.92f);
      const float ratio = (ach.target > 0)
                              ? clamp(static_cast<float>(ach.progress) /
                                          static_cast<float>(ach.target),
                                      0.0f, 1.0f)
                              : 0.0f;
      if (ratio > 0.005f) {
        drawRoundedRect(pbX0, pbY0, pbX0 + (pbX1 - pbX0) * ratio, pbY1, 3.5f,
                        unlocked ? 0.34f : 0.98f, unlocked ? 0.96f : 0.78f,
                        unlocked ? 0.64f : 0.28f, 0.95f);
      }
    }
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Skills) {
    drawPillButton(subMenuTopBackRect(card), &kSmallFontToken, "< Voltar",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);
    drawCenteredBoldString(
        HudRect(x0 + 120.0f, y1 - 158.0f, x1 - 120.0f, y1 - 126.0f),
        &kMediumFontToken, -6.0f, "Habilidades e poderes", 0.46f, 0.94f, 0.98f);

    struct SkillCard {
      const char *heading;
      const char *details;
      float r;
      float g;
      float b;
    };
    const SkillCard cards[6] = {
        {"COLEIRA PROTETORA",
         "Modo Fuga: protege por 15 s e absorve uma colisao, afastando o "
         "cachorro do perigo.",
         0.22f, 0.90f, 0.96f},
        {"SUPERPULO + SUPERFARO",
         "Modo Fuga: salto 26% mais forte por 8 s. O Superfaro atrai biscoitos "
         "a ate 4,6 m por 10 s, com linha livre.",
         0.28f, 0.92f, 0.60f},
        {"MODO TRAVESSURA [E]",
         "Com 100% de energia: +30% de velocidade por 4 s e destroi obstaculos "
         "ao contato. Nao evita captura.",
         1.00f, 0.72f, 0.30f},
        {"COMBOS DO MODO FUGA",
         "1x: 0-4; 2x: 5-9; 3x: 10-19; 4x: 20+. Contam obstaculos e perigos "
         "superados, saltos entre plataformas, trampolins e destruicoes em "
         "Travessura. Reinicia apos 8 s sem acao.",
         0.98f, 0.48f, 0.34f},
        {"PETISCO [E] + BRINQUEDO [T]",
         "Modo Resgate: petisco reduz 35% da velocidade por 2 s; brinquedo "
         "atrai por 3 s. Alcance de 20 m.",
         1.00f, 0.46f, 0.66f},
        {"CHAMAR [Q] + CAPTURAR [F]",
         "Modo Resgate: chamar reduz 28% da velocidade por 1 s (alcance 12 m). "
         "Capture perto, alinhada e sem obstaculos.",
         0.42f, 0.90f, 0.98f}};
    const float gridX0 = x0 + 28.0f;
    const float gridX1 = x1 - 28.0f;
    const float gridY0 = card.y0 + 20.0f;
    const float gridY1 = y1 - 172.0f;
    const float gapX = 16.0f;
    const float gapY = 12.0f;
    const float cellW = (gridX1 - gridX0 - gapX) * 0.5f;
    const float cellH = 128.0f;
    const float gridHeight = cellH * 3.0f + gapY * 2.0f;
    const float gridTop = gridY0 + ((gridY1 - gridY0) + gridHeight) * 0.5f;
    for (int i = 0; i < 6; ++i) {
      const int col = i % 2;
      const int row = i / 2;
      const float bx0 = gridX0 + static_cast<float>(col) * (cellW + gapX);
      const float by1 = gridTop - static_cast<float>(row) * (cellH + gapY);
      const float by0 = by1 - cellH;
      drawRoundedRect(bx0, by0, bx0 + cellW, by1, 12.0f, 0.12f, 0.17f, 0.25f,
                      0.94f);
      drawRoundedRectOutline(bx0, by0, bx0 + cellW, by1, 12.0f, cards[i].r,
                             cards[i].g, cards[i].b, 0.85f, 1.5f);
      drawSkillIcon2D(HUD::skillIconKind(i), bx0 + 40.0f, by1 - 40.0f,
                      cards[i].r, cards[i].g, cards[i].b);
      drawBoldTrueTypeString(bx0 + 78.0f, by1 - 34.0f, &kMediumFontToken,
                             cards[i].heading, cards[i].r, cards[i].g,
                             cards[i].b);
      glColor3f(0.90f, 0.94f, 0.98f);
      float textY = by1 - 63.0f;
      drawWrappedTrueTypeString(bx0 + 78.0f, textY, cellW - 96.0f, 20.0f,
                                &kSkillBodyFontToken, cards[i].details, 0.0f);
    }
    return;
  }

  // MenuScreen::Main (JOGAR + personagens e paginas dedicadas)
  drawPillButton(HUD::mainMenuButtonRect(card, 0), &kMediumFontToken, "JOGAR",
                 PillVariant::Primary, snapshot.menuSelectedOption == 0,
                 hoveredAction == HudHitAction::MainPlay);

  const char *secondaryLabels[5] = {"Personagens", "Instrucoes", "Habilidades",
                                    "Recordes", "Conquistas"};
  const HudHitAction secondaryActions[5] = {
      HudHitAction::MainCharacters, HudHitAction::MainInstructions,
      HudHitAction::MainSkills, HudHitAction::MainRecords,
      HudHitAction::MainAchievements};
  for (int i = 0; i < 5; ++i) {
    drawPillButton(HUD::mainMenuButtonRect(card, i + 1), &kSmallFontToken,
                   secondaryLabels[i], PillVariant::Secondary,
                   snapshot.menuSelectedOption == (i + 1),
                   hoveredAction == secondaryActions[i]);
  }
  drawPillButton(HUD::mainMenuButtonRect(card, 6), &kSmallFontToken, "Sair",
                 PillVariant::Danger, snapshot.menuSelectedOption == 6,
                 hoveredAction == HudHitAction::MainExit);
}

static void drawPowerUpIcon2D(int kind, float cx, float cy, float r, float g,
                              float b) {
  glColor4f(r, g, b, 0.98f);
  if (kind == 0) {
    // Escudo (Coleira Protetora)
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy + 9.0f);
    glVertex2f(cx + 8.0f, cy + 5.5f);
    glVertex2f(cx + 6.5f, cy - 3.5f);
    glVertex2f(cx, cy - 9.0f);
    glVertex2f(cx - 6.5f, cy - 3.5f);
    glVertex2f(cx - 8.0f, cy + 5.5f);
    glEnd();
    glColor4f(0.95f, 0.99f, 1.0f, 0.95f);
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy + 5.0f);
    glVertex2f(cx + 4.0f, cy + 2.8f);
    glVertex2f(cx + 3.0f, cy - 2.0f);
    glVertex2f(cx, cy - 5.0f);
    glVertex2f(cx - 3.0f, cy - 2.0f);
    glVertex2f(cx - 4.0f, cy + 2.8f);
    glEnd();
  } else if (kind == 1) {
    // Setas duplas para cima (Botinhas Superpulo)
    glLineWidth(2.6f);
    for (int row = 0; row < 2; ++row) {
      const float dy = (row == 0) ? 2.5f : -4.5f;
      glBegin(GL_LINE_STRIP);
      glVertex2f(cx - 7.0f, cy + dy - 3.5f);
      glVertex2f(cx, cy + dy + 3.5f);
      glVertex2f(cx + 7.0f, cy + dy - 3.5f);
      glEnd();
    }
    glLineWidth(1.0f);
  } else if (kind == 2) {
    // Ondas olfativas concentricas (Superfaro)
    glLineWidth(2.0f);
    for (int ring = 0; ring < 2; ++ring) {
      const float rad = (ring == 0) ? 4.5f : 8.5f;
      glBegin(GL_LINE_LOOP);
      for (int s = 0; s < 14; ++s) {
        const float a = 2.0f * kPi * static_cast<float>(s) / 14.0f;
        glVertex2f(cx + std::cos(a) * rad, cy + std::sin(a) * rad);
      }
      glEnd();
    }
    glColor4f(1.0f, 0.96f, 0.72f, 1.0f);
    glBegin(GL_POLYGON);
    for (int s = 0; s < 10; ++s) {
      const float a = 2.0f * kPi * static_cast<float>(s) / 10.0f;
      glVertex2f(cx + std::cos(a) * 2.4f, cy + std::sin(a) * 2.4f);
    }
    glEnd();
    glLineWidth(1.0f);
  } else {
    // Gota (Lama / Agua)
    glBegin(GL_POLYGON);
    glVertex2f(cx, cy + 8.5f);
    glVertex2f(cx + 6.0f, cy - 1.5f);
    glVertex2f(cx + 4.5f, cy - 6.5f);
    glVertex2f(cx, cy - 8.5f);
    glVertex2f(cx - 4.5f, cy - 6.5f);
    glVertex2f(cx - 6.0f, cy - 1.5f);
    glEnd();
  }
}

static void drawSkillIcon2D(HudSkillIconKind kind, float cx, float cy, float r,
                            float g, float b) {
  drawRoundedRect(cx - 27.0f, cy - 27.0f, cx + 27.0f, cy + 27.0f, 14.0f,
                  r * 0.18f, g * 0.18f, b * 0.18f, 0.96f);
  drawRoundedRectOutline(cx - 27.0f, cy - 27.0f, cx + 27.0f, cy + 27.0f, 14.0f,
                         r, g, b, 0.90f, 1.4f);

  if (kind == HudSkillIconKind::ProtectiveCollar) {
    glPushMatrix();
    glTranslatef(cx, cy, 0.0f);
    glScalef(1.8f, 1.8f, 1.0f);
    drawPowerUpIcon2D(0, 0.0f, 0.0f, r, g, b);
    glPopMatrix();
  } else if (kind == HudSkillIconKind::SuperJumpScent) {
    drawPowerUpIcon2D(1, cx - 10.0f, cy, 0.9f, 1.0f, 0.9f);
    drawPowerUpIcon2D(2, cx + 11.0f, cy, r, g, b);
  } else if (kind == HudSkillIconKind::Mischief) {
    drawMiniTriangle(cx - 17.0f, cy + 4.0f, cx + 1.0f, cy + 4.0f, cx - 5.0f,
                     cy + 22.0f, 1.0f, 0.82f, 0.32f, 1.0f);
    drawMiniTriangle(cx - 2.0f, cy + 2.0f, cx + 17.0f, cy + 2.0f, cx + 3.0f,
                     cy - 20.0f, 1.0f, 0.48f, 0.18f, 1.0f);
    drawMiniTriangle(cx - 15.0f, cy - 9.0f, cx - 4.0f, cy - 9.0f, cx - 12.0f,
                     cy - 19.0f, 1.0f, 0.80f, 0.28f, 0.96f);
  } else if (kind == HudSkillIconKind::Combo) {
    drawJesterHatGlyph(cx, cy, 1.35f, r, g, b);
  } else if (kind == HudSkillIconKind::TreatAndToy) {
    drawIllustrationEllipse(cx - 10.0f, cy, 12.0f, 11.0f, 0.92f, 0.66f, 0.28f,
                            1.0f);
    drawIllustrationEllipse(cx - 10.0f, cy, 2.0f, 2.0f, 0.38f, 0.20f, 0.10f,
                            1.0f);
    drawIllustrationEllipse(cx + 12.0f, cy, 10.0f, 10.0f, 0.96f, 0.42f, 0.60f,
                            1.0f);
    glColor4f(0.98f, 0.88f, 0.92f, 0.95f);
    glLineWidth(1.5f);
    glBegin(GL_LINES);
    glVertex2f(cx + 3.0f, cy);
    glVertex2f(cx + 21.0f, cy);
    glVertex2f(cx + 12.0f, cy - 9.0f);
    glVertex2f(cx + 12.0f, cy + 9.0f);
    glEnd();
    glLineWidth(1.0f);
  } else {
    drawPowerUpIcon2D(2, cx - 6.0f, cy + 3.0f, r, g, b);
    drawIllustrationEllipse(cx + 9.0f, cy - 10.0f, 9.0f, 7.0f, 0.40f, 0.96f,
                            0.68f, 1.0f);
    for (int toe = -1; toe <= 1; ++toe) {
      drawIllustrationEllipse(cx + 5.0f + static_cast<float>(toe) * 4.0f,
                              cy - 1.0f, 1.8f, 2.0f, 0.40f, 0.96f, 0.68f, 1.0f);
    }
  }
}

static void drawActiveEffectsTray(const DebugHudSnapshot &snapshot, int width,
                                  int height) {
  struct ActiveEffectSpec {
    bool active;
    int iconKind;
    float remaining;
    float maxDuration;
    const char *label;
    float r;
    float g;
    float b;
  };
  const ActiveEffectSpec kEffects[6] = {
      {snapshot.protectiveCollarActive, 0, snapshot.protectiveCollarRemaining,
       config::kProtectiveCollarDuration, "ESCUDO", 0.20f, 0.92f, 0.98f},
      {snapshot.shieldClearRemaining > 0.0f, 0, snapshot.shieldClearRemaining,
       config::kShieldClearObstaclesDuration, "PISTA LIMPA", 0.48f, 0.96f,
       0.98f},
      {snapshot.superJumpActive, 1, snapshot.superJumpRemaining,
       config::kSuperJumpBootsDuration, "SUPERPULO", 0.24f, 0.94f, 0.56f},
      {snapshot.superScentActive, 2, snapshot.superScentRemaining,
       config::kSuperScentDuration, "SUPERFARO", 1.00f, 0.82f, 0.22f},
      {snapshot.mudSlowRemaining > 0.0f, 3, snapshot.mudSlowRemaining,
       config::kMudSlowDuration, "LAMA -VEL", 0.82f, 0.56f, 0.30f},
      {snapshot.sprinklerSlowRemaining > 0.0f, 4,
       snapshot.sprinklerSlowRemaining, config::kSprinklerSlowDuration,
       "AGUA -VEL", 0.42f, 0.84f, 1.00f}};

  int activeIndices[6];
  int activeCount = 0;
  for (int i = 0; i < 6; ++i) {
    if (kEffects[i].active) {
      activeIndices[activeCount++] = i;
    }
  }
  if (activeCount == 0) {
    return;
  }

  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const float cardW = 186.0f;
  const float cardH = 44.0f;
  const float gap = 10.0f;
  const float totalW = static_cast<float>(activeCount) * cardW +
                       static_cast<float>(activeCount - 1) * gap;
  const float startX = (w - totalW) * 0.5f;
  const float topY =
      (snapshot.gameMode == GameMode::Rescue) ? (h - 112.0f) : (h - 94.0f);
  const float botY = topY - cardH;

  char timerBuf[32];
  for (int k = 0; k < activeCount; ++k) {
    const ActiveEffectSpec &fx = kEffects[activeIndices[k]];
    const float x0 = startX + static_cast<float>(k) * (cardW + gap);
    const float x1 = x0 + cardW;
    const float ratio = (fx.maxDuration > kEpsilon)
                            ? clamp(fx.remaining / fx.maxDuration, 0.0f, 1.0f)
                            : 0.0f;
    const bool expiringSoon = (fx.remaining > 0.0f && fx.remaining < 2.5f);
    const float pulse =
        expiringSoon
            ? (0.55f + 0.45f * std::fabs(std::sin(fx.remaining * 10.0f)))
            : 1.0f;

    // Cartao destacado com borda luminosa colorida
    drawRoundedRect(x0, botY, x1, topY, 10.0f, 0.06f, 0.09f, 0.14f, 0.90f);
    drawRoundedRectOutline(x0, botY, x1, topY, 10.0f, fx.r, fx.g, fx.b,
                           0.96f * pulse, expiringSoon ? 2.4f : 1.9f);

    // Badge circular/arredondado do icone a esquerda
    const float iconX0 = x0 + 7.0f;
    const float iconY0 = botY + 7.0f;
    const float iconSize = 30.0f;
    drawRoundedRect(iconX0, iconY0, iconX0 + iconSize, iconY0 + iconSize, 8.0f,
                    fx.r * 0.22f, fx.g * 0.22f, fx.b * 0.22f, 0.95f);
    drawRoundedRectOutline(iconX0, iconY0, iconX0 + iconSize, iconY0 + iconSize,
                           8.0f, fx.r, fx.g, fx.b, 0.85f, 1.2f);
    drawPowerUpIcon2D(fx.iconKind, iconX0 + iconSize * 0.5f,
                      iconY0 + iconSize * 0.5f, fx.r, fx.g, fx.b);

    // Titulo em negrito + tempo restante claro a direita
    const float textX = iconX0 + iconSize + 8.0f;
    drawBoldTrueTypeString(textX, topY - 17.0f, &kSmallFontToken, fx.label,
                           fx.r, fx.g, fx.b);

    std::snprintf(timerBuf, sizeof(timerBuf), "%.1fs",
                  static_cast<double>(fx.remaining));
    const float timerW = fontRuntime().font.measure(timerBuf, 15.0f);
    drawBoldTrueTypeString(x1 - timerW - 8.0f, topY - 17.0f, &kSmallFontToken,
                           timerBuf, 0.98f, 0.98f, 0.94f);

    // Barra regressiva de duracao preenchida proporcionalmente
    const float barX0 = textX;
    const float barX1 = x1 - 8.0f;
    const float barY0 = botY + 8.0f;
    const float barY1 = barY0 + 8.0f;
    drawRoundedRect(barX0, barY0, barX1, barY1, 3.5f, 0.16f, 0.20f, 0.26f,
                    0.94f);
    if (ratio > 0.005f) {
      drawRoundedRect(barX0, barY0, barX0 + (barX1 - barX0) * ratio, barY1,
                      3.5f, fx.r, fx.g, fx.b, 0.96f * pulse);
    }
  }
}

void HUD::drawEscapeGameplayOverlay(const DebugHudSnapshot &snapshot, int width,
                                    int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // 1. Painel minimalista de pontuacao/combo/distancia/biscoitos (topo
  // esquerdo)
  const float leftX = 14.0f;
  const float leftW = 228.0f;
  const float leftH = 98.0f;
  const float leftTop = h - 14.0f;
  const float leftBottom = leftTop - leftH;

  drawRoundedRect(leftX, leftBottom, leftX + leftW, leftTop, 10.0f, 0.08f,
                  0.10f, 0.14f, 0.78f);
  drawRoundedRectOutline(leftX, leftBottom, leftX + leftW, leftTop, 10.0f,
                         0.95f, 0.78f, 0.45f, 0.80f, 1.3f);

  char line[160];
  float ty = leftTop - 22.0f;

  std::snprintf(line, sizeof(line), "PONTOS: %d", snapshot.score);
  drawBoldTrueTypeString(leftX + 12.0f, ty, &kMediumFontToken, line, 1.0f,
                         0.90f, 0.54f);
  if (snapshot.comboMultiplier > 1) {
    char comboTag[24];
    std::snprintf(comboTag, sizeof(comboTag), "%dx", snapshot.comboMultiplier);
    drawRoundedRect(leftX + leftW - 46.0f, ty - 4.0f, leftX + leftW - 10.0f,
                    ty + 15.0f, 7.0f, 0.98f, 0.64f, 0.16f, 0.96f);
    drawCenteredBoldString(HudRect(leftX + leftW - 46.0f, ty - 4.0f,
                                   leftX + leftW - 10.0f, ty + 15.0f),
                           &kSmallFontToken, -4.0f, comboTag, 0.08f, 0.08f,
                           0.12f, false);
  }
  ty -= 21.0f;

  std::snprintf(line, sizeof(line), "Recorde: %d", snapshot.highScore);
  glColor3f(0.84f, 0.92f, 1.0f);
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Distancia: %.0f m  |  Biscoitos: %d",
                static_cast<double>(snapshot.distanceTraveled),
                snapshot.biscuitsCollected);
  glColor3f(0.95f, 0.93f, 0.84f);
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);
  ty -= 18.0f;

  if (snapshot.comboCount > 0) {
    std::snprintf(line, sizeof(line), "Combo: %d acoes (%.1fs)",
                  snapshot.comboCount,
                  static_cast<double>(snapshot.comboTimeRemaining));
    glColor3f(1.0f, 0.82f, 0.36f);
  } else {
    std::snprintf(line, sizeof(line), "Combos por saltos, desvios e rampas");
    glColor3f(0.74f, 0.82f, 0.90f);
  }
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);

  if (snapshot.verticalDebugCourseEnabled ||
      snapshot.trampolineDebugCourseEnabled) {
    const float badgeTop = leftBottom - 8.0f;
    const float badgeBottom = badgeTop - 22.0f;
    if (snapshot.trampolineDebugCourseEnabled) {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.14f, 0.24f,
                     0.10f, 0.90f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.78f, 0.98f,
                      0.24f, 0.96f);
      glColor3f(0.88f, 1.0f, 0.42f);
      drawTrueTypeString(leftX + 10.0f, badgeBottom + 6.0f, &kSmallFontToken,
                         "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f,
                     0.30f, 0.88f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f,
                      0.98f, 0.95f);
      glColor3f(0.42f, 0.98f, 1.0f);
      drawTrueTypeString(leftX + 10.0f, badgeBottom + 6.0f, &kSmallFontToken,
                         "[F4] PISTA VERTICAL DEBUG");
    }
  }

  // 2. Barra enxuta do Modo Travessura (topo central) + evento/combo discreto
  const float barPanelW = 286.0f;
  const float barPanelH = 54.0f;
  const float barPanelX = (w - barPanelW) * 0.5f;
  const float barPanelTop = h - 14.0f;
  const float barPanelBottom = barPanelTop - barPanelH;

  drawRoundedRect(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop,
                  10.0f, 0.08f, 0.10f, 0.14f, 0.76f);
  if (snapshot.mischiefActive) {
    drawRoundedRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW,
                           barPanelTop, 10.0f, 0.20f, 0.95f, 0.95f, 0.95f,
                           1.5f);
  } else if (snapshot.mischiefReady) {
    drawRoundedRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW,
                           barPanelTop, 10.0f, 1.0f, 0.85f, 0.25f, 0.95f, 1.6f);
  } else {
    drawRoundedRectOutline(barPanelX, barPanelBottom, barPanelX + barPanelW,
                           barPanelTop, 10.0f, 0.75f, 0.80f, 0.88f, 0.65f,
                           1.2f);
  }

  if (snapshot.mischiefActive) {
    std::snprintf(line, sizeof(line), "TRAVESSURA ATIVA! %.1fs",
                  static_cast<double>(snapshot.mischiefTimeRemaining));
    glColor3f(0.30f, 0.98f, 0.96f);
  } else if (snapshot.mischiefReady) {
    std::snprintf(line, sizeof(line), "TRAVESSURA PRONTA! Aperte [E]");
    glColor3f(1.0f, 0.88f, 0.30f);
  } else {
    std::snprintf(line, sizeof(line), "Travessura: %.0f / %.0f",
                  static_cast<double>(snapshot.energy),
                  static_cast<double>(snapshot.maxEnergy));
    glColor3f(0.92f, 0.95f, 0.98f);
  }
  drawTrueTypeString(barPanelX + 12.0f, barPanelTop - 19.0f, &kSmallFontToken,
                     line);

  const float barX0 = barPanelX + 12.0f;
  const float barX1 = barPanelX + barPanelW - 12.0f;
  const float barY0 = barPanelBottom + 10.0f;
  const float barY1 = barY0 + 14.0f;
  drawFilledRect(barX0, barY0, barX1, barY1, 0.16f, 0.18f, 0.24f, 0.92f);

  float fillRatio = 0.0f;
  if (snapshot.mischiefActive) {
    fillRatio = clamp(
        snapshot.mischiefTimeRemaining / config::kMischiefDuration, 0.0f, 1.0f);
  } else if (snapshot.maxEnergy > kEpsilon) {
    fillRatio = clamp(snapshot.energy / snapshot.maxEnergy, 0.0f, 1.0f);
  }
  if (fillRatio > 0.001f) {
    const float fillX1 = barX0 + (barX1 - barX0) * fillRatio;
    if (snapshot.mischiefActive) {
      drawFilledRect(barX0, barY0, fillX1, barY1, 0.18f, 0.86f, 0.92f, 0.95f);
    } else if (snapshot.mischiefReady) {
      drawFilledRect(barX0, barY0, fillX1, barY1, 0.98f, 0.78f, 0.18f, 0.95f);
    } else {
      drawFilledRect(barX0, barY0, fillX1, barY1, 0.92f, 0.62f, 0.22f, 0.92f);
    }
  }
  drawRectOutline(barX0, barY0, barX1, barY1, 0.90f, 0.92f, 0.96f, 0.75f);

  // Avisos centrais unicos (1 por vez para nao poluir a pista)
  float toastTop = barPanelBottom - 8.0f;
  if (snapshot.playerRecovering) {
    const float alertW = 248.0f;
    const float alertX = (w - alertW) * 0.5f;
    const float alertBottom = toastTop - 22.0f;
    drawRoundedRect(alertX, alertBottom, alertX + alertW, toastTop, 8.0f, 0.68f,
                    0.18f, 0.14f, 0.90f);
    std::snprintf(line, sizeof(line), "TROPECO! -40%% vel (%.1fs)",
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    drawCenteredTrueTypeString(
        HudRect(alertX, alertBottom, alertX + alertW, toastTop),
        &kSmallFontToken, -4.0f, line);
    toastTop = alertBottom - 6.0f;
  } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
    const float toastW = 240.0f;
    const float toastX = (w - toastW) * 0.5f;
    const float toastBottom = toastTop - 22.0f;
    drawRoundedRect(toastX, toastBottom, toastX + toastW, toastTop, 8.0f, 0.14f,
                    0.52f, 0.30f, 0.88f);
    glColor3f(0.92f, 1.0f, 0.94f);
    drawCenteredTrueTypeString(
        HudRect(toastX, toastBottom, toastX + toastW, toastTop),
        &kSmallFontToken, -4.0f, "Tolerancia restaurada!");
    toastTop = toastBottom - 6.0f;
  } else if (snapshot.comboBannerTimer > 0.0f &&
             snapshot.comboBannerText[0] != '\0') {
    const float cbW = 236.0f;
    const float cbX = (w - cbW) * 0.5f;
    const float cbBot = toastTop - 22.0f;
    drawRoundedRect(cbX, cbBot, cbX + cbW, toastTop, 8.0f, 0.92f, 0.56f, 0.14f,
                    0.92f);
    glColor3f(0.08f, 0.08f, 0.12f);
    drawCenteredBoldString(HudRect(cbX, cbBot, cbX + cbW, toastTop),
                           &kSmallFontToken, -4.0f, snapshot.comboBannerText,
                           0.08f, 0.08f, 0.12f, false);
    toastTop = cbBot - 6.0f;
  } else if (snapshot.worldEventBannerTimer > 0.0f &&
             snapshot.worldEventBannerText[0] != '\0') {
    const float evW = 290.0f;
    const float evX = (w - evW) * 0.5f;
    const float evBot = toastTop - 22.0f;
    drawRoundedRect(evX, evBot, evX + evW, toastTop, 8.0f, 0.14f, 0.24f, 0.38f,
                    0.90f);
    drawRoundedRectOutline(evX, evBot, evX + evW, toastTop, 8.0f, 0.44f, 0.90f,
                           0.98f, 0.90f, 1.2f);
    glColor3f(0.96f, 0.98f, 1.0f);
    drawCenteredTrueTypeString(HudRect(evX, evBot, evX + evW, toastTop),
                               &kSmallFontToken, -4.0f,
                               snapshot.worldEventBannerText);
    toastTop = evBot - 6.0f;
  }
  (void)toastTop;

  // 3. Zona interativa destacada inferior direita: Botao [E] Travessura + chips
  // de power-ups ativos
  const HudRect actRect = playEscapeMischiefRect(width, height);
  const bool hovAct = (hoveredAction == HudHitAction::PlayEscapeMischief);
  if (snapshot.mischiefActive) {
    std::snprintf(line, sizeof(line), "[E] ATIVA %.1fs",
                  static_cast<double>(snapshot.mischiefTimeRemaining));
    drawPillButton(actRect, &kSmallFontToken, line, PillVariant::Primary, true,
                   hovAct, true);
  } else if (snapshot.mischiefReady) {
    drawPillButton(actRect, &kSmallFontToken, "[E] TRAVESSURA!",
                   PillVariant::Primary, true, hovAct, false);
  } else {
    std::snprintf(line, sizeof(line), "[E] Travessura %.0f%%",
                  static_cast<double>(snapshot.energy));
    drawPillButton(actRect, &kSmallFontToken, line, PillVariant::Secondary,
                   false, hovAct, false);
  }

  // 4. Bandeja destacada de power-ups/efeitos ativos no topo central (com icone
  // e barra regressiva)
  drawActiveEffectsTray(snapshot, width, height);

  // 5. Onboarding guiado (se ativo) e widget superior direito
  drawOnboardingOverlay(snapshot, width, height, hoveredAction);
  drawVulnerabilityAndPursuitWidget(snapshot, width, height, hoveredAction);
}

void HUD::drawRescueGameplayOverlay(const DebugHudSnapshot &snapshot, int width,
                                    int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  char line[160];

  // 1. Painel enxuto de tempo, distancia e recorde (topo esquerdo)
  const float leftX = 14.0f;
  const float leftW = 236.0f;
  const float leftH = 98.0f;
  const float leftTop = h - 14.0f;
  const float leftBottom = leftTop - leftH;

  drawRoundedRect(leftX, leftBottom, leftX + leftW, leftTop, 10.0f, 0.08f,
                  0.10f, 0.14f, 0.78f);
  drawRoundedRectOutline(leftX, leftBottom, leftX + leftW, leftTop, 10.0f,
                         0.38f, 0.92f, 0.64f, 0.84f, 1.3f);

  float ty = leftTop - 22.0f;
  std::snprintf(line, sizeof(line), "TEMPO: %.1fs",
                static_cast<double>(snapshot.matchElapsedTime));
  drawBoldTrueTypeString(leftX + 12.0f, ty, &kMediumFontToken, line, 0.48f,
                         0.98f, 0.72f);
  ty -= 21.0f;

  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Melhor Tempo: %.2fs",
                  static_cast<double>(snapshot.rescueBestTime));
  } else {
    std::snprintf(line, sizeof(line), "Melhor Tempo: --");
  }
  glColor3f(0.84f, 0.92f, 1.0f);
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Distancia: %.0f m",
                static_cast<double>(snapshot.distanceTraveled));
  glColor3f(0.94f, 0.96f, 0.98f);
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Petiscos: %d coletados | %d usados",
                snapshot.treatsCollectedTotal, snapshot.treatsUsedTotal);
  glColor3f(0.98f, 0.84f, 0.46f);
  drawTrueTypeString(leftX + 12.0f, ty, &kSmallFontToken, line);

  if (snapshot.verticalDebugCourseEnabled ||
      snapshot.trampolineDebugCourseEnabled) {
    const float badgeTop = leftBottom - 8.0f;
    const float badgeBottom = badgeTop - 22.0f;
    if (snapshot.trampolineDebugCourseEnabled) {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.14f, 0.24f,
                     0.10f, 0.90f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.78f, 0.98f,
                      0.24f, 0.96f);
      glColor3f(0.88f, 1.0f, 0.42f);
      drawTrueTypeString(leftX + 10.0f, badgeBottom + 6.0f, &kSmallFontToken,
                         "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f,
                     0.30f, 0.88f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f,
                      0.98f, 0.95f);
      glColor3f(0.42f, 0.98f, 1.0f);
      drawTrueTypeString(leftX + 10.0f, badgeBottom + 6.0f, &kSmallFontToken,
                         "[F4] PISTA VERTICAL DEBUG");
    }
  }

  // 2. Painel central minimalista: estado de captura / atracao e slots
  const float midW = 304.0f;
  const float midH = 52.0f;
  const float midX = (w - midW) * 0.5f;
  const float midTop = h - 14.0f;
  const float midBottom = midTop - midH;

  drawRoundedRect(midX, midBottom, midX + midW, midTop, 10.0f, 0.08f, 0.10f,
                  0.14f, 0.76f);
  if (snapshot.canCaptureDog) {
    drawRoundedRectOutline(midX, midBottom, midX + midW, midTop, 10.0f, 0.34f,
                           0.98f, 0.62f, 0.98f, 1.8f);
  } else if (snapshot.dogAttracted || snapshot.dogCalledHesitating) {
    drawRoundedRectOutline(midX, midBottom, midX + midW, midTop, 10.0f, 1.0f,
                           0.86f, 0.24f, 0.95f, 1.5f);
  } else {
    drawRoundedRectOutline(midX, midBottom, midX + midW, midTop, 10.0f, 0.68f,
                           0.76f, 0.86f, 0.68f, 1.2f);
  }

  if (snapshot.canCaptureDog && snapshot.gameState == GameState::Playing) {
    drawCenteredBoldString(HudRect(midX, midBottom, midX + midW, midTop),
                           &kMediumFontToken, -5.0f,
                           "CAPTURAR! [F / Clique Dir]", 0.42f, 0.98f, 0.64f);
  } else {
    if (snapshot.dogCalledHesitating) {
      std::snprintf(line, sizeof(line), "Cachorro hesitando! (%.1fs)",
                    static_cast<double>(snapshot.dogCalledTimer));
      glColor3f(0.45f, 0.94f, 0.98f);
    } else if (snapshot.dogAttracted) {
      std::snprintf(line, sizeof(line), "Atraido! -35%% vel (%.1fs)",
                    static_cast<double>(snapshot.dogAiAttractedTimer));
      glColor3f(1.0f, 0.88f, 0.30f);
    } else if (snapshot.dogWithinTreatRange) {
      std::snprintf(line, sizeof(line), "Alvo no alcance (<= 20m)");
      glColor3f(0.44f, 0.98f, 0.66f);
    } else {
      std::snprintf(line, sizeof(line), "Aproxime-se para alcancar (<= 20m)");
      glColor3f(0.92f, 0.88f, 0.72f);
    }
    drawTrueTypeString(midX + 12.0f, midTop - 20.0f, &kSmallFontToken, line);

    // 5 slots limpos de petiscos
    const float slotStartX = midX + 12.0f;
    const float slotW = 48.0f;
    const float slotGap = 10.0f;
    const float slotY0 = midBottom + 8.0f;
    const float slotY1 = slotY0 + 12.0f;
    for (int i = 0; i < snapshot.treatMaxInventory; ++i) {
      const float sx0 = slotStartX + static_cast<float>(i) * (slotW + slotGap);
      const float sx1 = sx0 + slotW;
      drawFilledRect(sx0, slotY0, sx1, slotY1,
                     (i < snapshot.treatInventory) ? 0.96f : 0.16f,
                     (i < snapshot.treatInventory) ? 0.78f : 0.19f,
                     (i < snapshot.treatInventory) ? 0.28f : 0.25f, 0.94f);
      drawRectOutline(sx0, slotY0, sx1, slotY1, 0.88f, 0.90f, 0.94f, 0.65f);
    }
  }

  // Toast curto abaixo do topo central
  float bannerTop = midBottom - 8.0f;
  if (snapshot.playerRecovering) {
    const float alertW = 248.0f;
    const float alertX = (w - alertW) * 0.5f;
    const float alertBottom = bannerTop - 22.0f;
    drawRoundedRect(alertX, alertBottom, alertX + alertW, bannerTop, 8.0f,
                    0.68f, 0.18f, 0.14f, 0.90f);
    std::snprintf(line, sizeof(line), "TROPECO! -40%% vel (%.1fs)",
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    drawCenteredTrueTypeString(
        HudRect(alertX, alertBottom, alertX + alertW, bannerTop),
        &kSmallFontToken, -4.0f, line);
  } else if (snapshot.rescueFeedbackTimer > 0.0f &&
             snapshot.rescueFeedbackMessage[0] != '\0') {
    const float msgW = 344.0f;
    const float msgX = (w - msgW) * 0.5f;
    const float msgBottom = bannerTop - 22.0f;
    drawRoundedRect(msgX, msgBottom, msgX + msgW, bannerTop, 8.0f, 0.10f, 0.15f,
                    0.22f, 0.88f);
    drawRoundedRectOutline(msgX, msgBottom, msgX + msgW, bannerTop, 8.0f, 0.96f,
                           0.82f, 0.36f, 0.85f, 1.2f);
    glColor3f(1.0f, 0.94f, 0.72f);
    drawCenteredTrueTypeString(HudRect(msgX, msgBottom, msgX + msgW, bannerTop),
                               &kSmallFontToken, -4.0f,
                               snapshot.rescueFeedbackMessage);
  }

  // 3. Dock interativo inferior direito: [E] Petisco | [T] Brinquedo | [Q]
  // Chamar | [F] Capturar
  const bool treatReady =
      (snapshot.treatInventory > 0 && snapshot.treatCooldownRemaining <= 0.0f &&
       snapshot.dogWithinTreatRange);
  const bool toyReady = (snapshot.favoriteToyInventory > 0 &&
                         snapshot.favoriteToyCooldownRemaining <= 0.0f &&
                         snapshot.dogWithinTreatRange);
  const bool callReady = (snapshot.callDogCooldownRemaining <= 0.0f &&
                          snapshot.dogWithinCallRange);
  const bool capReady = snapshot.canCaptureDog;

  const HudHitAction rescueActions[4] = {
      HudHitAction::PlayRescueTreat, HudHitAction::PlayRescueToy,
      HudHitAction::PlayRescueCall, HudHitAction::PlayRescueCapture};
  const bool readyFlags[4] = {treatReady, toyReady, callReady, capReady};
  char btnTitles[4][32];
  char btnSub[4][32];
  std::snprintf(btnTitles[0], sizeof(btnTitles[0]), "[E] Petisco");
  if (snapshot.treatCooldownRemaining > 0.0f) {
    std::snprintf(btnSub[0], sizeof(btnSub[0]), "%.1fs",
                  static_cast<double>(snapshot.treatCooldownRemaining));
  } else {
    std::snprintf(btnSub[0], sizeof(btnSub[0]), "%d / %d",
                  snapshot.treatInventory, snapshot.treatMaxInventory);
  }
  std::snprintf(btnTitles[1], sizeof(btnTitles[1]), "[T] Brinquedo");
  if (snapshot.favoriteToyCooldownRemaining > 0.0f) {
    std::snprintf(btnSub[1], sizeof(btnSub[1]), "%.1fs",
                  static_cast<double>(snapshot.favoriteToyCooldownRemaining));
  } else {
    std::snprintf(btnSub[1], sizeof(btnSub[1]), "%d / %d",
                  snapshot.favoriteToyInventory,
                  snapshot.favoriteToyMaxInventory);
  }
  std::snprintf(btnTitles[2], sizeof(btnTitles[2]), "[Q] Chamar");
  if (snapshot.callDogCooldownRemaining > 0.0f) {
    std::snprintf(btnSub[2], sizeof(btnSub[2]), "Recarga %.0fs",
                  static_cast<double>(snapshot.callDogCooldownRemaining));
  } else {
    std::snprintf(btnSub[2], sizeof(btnSub[2]),
                  snapshot.dogWithinCallRange ? "Pronto!" : "> 12m");
  }
  std::snprintf(btnTitles[3], sizeof(btnTitles[3]), "[F] Capturar");
  std::snprintf(
      btnSub[3], sizeof(btnSub[3]),
      capReady ? "AGORA!"
               : (snapshot.captureBlockedByObstacle ? "Bloq." : "Aproxime"));

  for (int i = 0; i < 4; ++i) {
    const HudRect raw = playRescueActionRect(width, height, i);
    const bool hov = (hoveredAction == rescueActions[i]);
    const bool ready = readyFlags[i];
    const HudRect rBox(raw.x0, raw.y0 + (hov ? 2.0f : 0.0f), raw.x1,
                       raw.y1 + (hov ? 2.0f : 0.0f));
    drawRoundedRect(rBox.x0, rBox.y0, rBox.x1, rBox.y1, 10.0f,
                    ready ? ((i == 3) ? 0.14f : 0.16f) : 0.10f,
                    ready ? ((i == 3) ? 0.44f : 0.25f) : 0.13f,
                    ready ? ((i == 3) ? 0.28f : 0.22f) : 0.19f, 0.92f);
    drawRoundedRectOutline(
        rBox.x0, rBox.y0, rBox.x1, rBox.y1, 10.0f, ready ? 0.40f : 0.48f,
        ready ? 0.98f : 0.56f, ready ? 0.66f : 0.68f,
        (ready || hov) ? 0.98f : 0.55f, (ready || hov) ? 1.8f : 1.2f);
    drawCenteredBoldString(
        HudRect(rBox.x0, rBox.y1 - 28.0f, rBox.x1, rBox.y1 - 6.0f),
        &kSmallFontToken, -4.0f, btnTitles[i], ready ? 0.98f : 0.84f,
        ready ? 0.98f : 0.88f, ready ? 0.90f : 0.94f);
    drawCenteredBoldString(
        HudRect(rBox.x0, rBox.y0 + 6.0f, rBox.x1, rBox.y0 + 28.0f),
        &kSmallFontToken, -4.0f, btnSub[i], ready ? 0.42f : 0.72f,
        ready ? 0.98f : 0.78f, ready ? 0.64f : 0.86f);
  }

  // 4. Bandeja destacada de efeitos ativos + Onboarding + widget superior
  // direito
  drawActiveEffectsTray(snapshot, width, height);
  drawOnboardingOverlay(snapshot, width, height, hoveredAction);
  drawVulnerabilityAndPursuitWidget(snapshot, width, height, hoveredAction);
}

void HUD::drawOnboardingOverlay(const DebugHudSnapshot &snapshot, int width,
                                int height, HudHitAction hoveredAction) {
  if (!snapshot.onboardingActive || snapshot.gameState != GameState::Playing) {
    return;
  }
  const HudRect card(14.0f, 16.0f, 476.0f, 88.0f);
  drawCozyPanel(card, 12.0f, 0.08f, 0.13f, 0.21f, 0.92f, 0.42f, 0.90f, 0.98f,
                0.88f);

  const char *title = "TREINO GUIADO (Ritmo Reduzido)";
  const char *cue = "Use [A / D] ou [Setas] para trocar de faixa.";
  switch (snapshot.onboardingStep) {
  case OnboardingStep::MoveLanes:
    cue = "Passo 1/4: Pressione [A] ou [D] para trocar de faixa.";
    break;
  case OnboardingStep::Jump:
    cue = "Passo 2/4: Pressione [W] ou [Espaco] para saltar.";
    break;
  case OnboardingStep::DuckOrSlide:
    cue = "Passo 3/4: Pressione [S] ou [Baixo] para deslizar.";
    break;
  case OnboardingStep::ModeAbility:
    cue = (snapshot.gameMode == GameMode::Rescue)
              ? "Passo 4/4: Use [E] Petisco, [T] Brinquedo ou [Q] Chamar!"
              : "Passo 4/4: Colete biscoitos e ative [E] na Travessura!";
    break;
  case OnboardingStep::Completed:
  case OnboardingStep::None:
    cue = "Otimo! Corrida em velocidade normal.";
    break;
  }

  drawBoldTrueTypeString(card.x0 + 14.0f, card.y1 - 22.0f, &kSmallFontToken,
                         title, 0.44f, 0.94f, 0.98f);
  glColor3f(0.96f, 0.96f, 0.98f);
  drawTrueTypeString(card.x0 + 14.0f, card.y0 + 20.0f, &kSmallFontToken, cue);

  drawPillButton(playOnboardingSkipRect(width, height), &kSmallFontToken,
                 "Pular >>", PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::PlaySkipOnboarding);
}

void HUD::drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot &snapshot,
                                            int width, int height,
                                            HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Botao interativo de Pausa destacado no canto superior direito
  const HudRect pauseBtn = playPauseButtonRect(width, height);
  drawPillButton(pauseBtn, &kSmallFontToken, "[P] Pausa",
                 PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::PlayPause);

  const float panelW = 260.0f;
  const float panelH = 88.0f;
  const float x0 = w - panelW - 14.0f;
  const float top = h - 52.0f;
  const float y0 = top - panelH;

  const bool danger = (snapshot.gameMode == GameMode::Rescue)
                          ? snapshot.dogEscapeDanger
                          : snapshot.ownerDangerClose;

  drawRoundedRect(x0, y0, x0 + panelW, top, 10.0f, 0.08f, 0.10f, 0.14f, 0.76f);
  if (danger || snapshot.playerVulnerable) {
    drawRoundedRectOutline(x0, y0, x0 + panelW, top, 10.0f, 0.98f, 0.36f, 0.24f,
                           0.95f, 1.4f);
  } else {
    drawRoundedRectOutline(x0, y0, x0 + panelW, top, 10.0f, 0.60f, 0.86f, 0.70f,
                           0.78f, 1.2f);
  }

  drawPawIcon(x0 + 24.0f, top - 20.0f, 8.0f, true);
  drawPawIcon(x0 + 50.0f, top - 20.0f, 8.0f, !snapshot.playerVulnerable);

  char line[128];
  if (snapshot.playerVulnerable) {
    std::snprintf(line, sizeof(line), "VULNERAVEL: %.1fs",
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining));
    glColor3f(1.0f, 0.54f, 0.28f);
  } else {
    std::snprintf(line, sizeof(line), "Estavel (2/2 patinhas)");
    glColor3f(0.56f, 0.95f, 0.68f);
  }
  drawTrueTypeString(x0 + 70.0f, top - 24.0f, &kSmallFontToken, line);

  const float vBarX0 = x0 + 12.0f;
  const float vBarX1 = x0 + panelW - 12.0f;
  const float vBarY0 = top - 44.0f;
  const float vBarY1 = top - 35.0f;
  drawFilledRect(vBarX0, vBarY0, vBarX1, vBarY1, 0.16f, 0.18f, 0.24f, 0.90f);
  if (snapshot.playerVulnerable) {
    const float ratio = clamp(snapshot.vulnerabilityTimeRemaining /
                                  config::kVulnerabilityDuration,
                              0.0f, 1.0f);
    drawFilledRect(vBarX0, vBarY0, vBarX0 + (vBarX1 - vBarX0) * ratio, vBarY1,
                   0.96f, 0.34f, 0.20f, 0.95f);
  } else {
    drawFilledRect(vBarX0, vBarY0, vBarX1, vBarY1, 0.28f, 0.76f, 0.46f, 0.72f);
  }

  const float clampedDist =
      (snapshot.chaseDistance > 0.0f) ? snapshot.chaseDistance : 0.0f;
  const float pBarY0 = y0 + 9.0f;
  const float pBarY1 = y0 + 18.0f;
  drawFilledRect(vBarX0, pBarY0, vBarX1, pBarY1, 0.16f, 0.18f, 0.24f, 0.90f);

  if (snapshot.gameMode == GameMode::Rescue) {
    const char *dogLabel = (snapshot.selectedDogGender == DogGender::Female)
                               ? "Cadela"
                               : "Cachorro";
    if (snapshot.dogEscapeDanger) {
      std::snprintf(line, sizeof(line), "FUGA IMINENTE! %.1f / %.0fm",
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      glColor3f(1.0f, 0.32f, 0.26f);
    } else {
      std::snprintf(line, sizeof(line), "%s: %.1f / %.0fm", dogLabel,
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      glColor3f(0.94f, 0.90f, 0.74f);
    }
    drawTrueTypeString(x0 + 12.0f, y0 + 23.0f, &kSmallFontToken, line);

    const float escapeRatio =
        clamp(clampedDist / snapshot.maxEscapeDistance, 0.03f, 1.0f);
    drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * escapeRatio,
                   pBarY1, snapshot.dogEscapeDanger ? 0.96f : 0.30f,
                   snapshot.dogEscapeDanger ? 0.22f : 0.88f,
                   snapshot.dogEscapeDanger ? 0.18f : 0.54f, 0.92f);
  } else {
    if (snapshot.ownerDangerClose) {
      std::snprintf(line, sizeof(line), "PERIGO! Tutora a %.1fm!",
                    static_cast<double>(clampedDist));
      glColor3f(1.0f, 0.34f, 0.28f);
    } else {
      std::snprintf(line, sizeof(line), "Tutora: %.1f m atras",
                    static_cast<double>(clampedDist));
      glColor3f(0.94f, 0.86f, 0.70f);
    }
    drawTrueTypeString(x0 + 12.0f, y0 + 23.0f, &kSmallFontToken, line);

    const float proximity = clamp(1.0f - (clampedDist / 16.0f), 0.05f, 1.0f);
    drawFilledRect(vBarX0, pBarY0, vBarX0 + (vBarX1 - vBarX0) * proximity,
                   pBarY1, snapshot.ownerDangerClose ? 0.96f : 0.92f,
                   snapshot.ownerDangerClose ? 0.22f : 0.70f,
                   snapshot.ownerDangerClose ? 0.18f : 0.30f, 0.90f);
  }

  // Toast de missao concluida abaixo do widget lateral direito
  if (snapshot.missionToastTimer > 0.0f &&
      snapshot.missionToastText[0] != '\0') {
    const HudRect mToast(x0 - 20.0f, y0 - 30.0f, x0 + panelW, y0 - 6.0f);
    drawRoundedRect(mToast.x0, mToast.y0, mToast.x1, mToast.y1, 8.0f, 0.12f,
                    0.34f, 0.24f, 0.92f);
    drawRoundedRectOutline(mToast.x0, mToast.y0, mToast.x1, mToast.y1, 8.0f,
                           0.38f, 0.98f, 0.64f, 0.95f, 1.3f);
    drawCenteredBoldString(mToast, &kSmallFontToken, -4.0f,
                           snapshot.missionToastText, 0.92f, 1.0f, 0.94f);
  }
}

void HUD::drawDebugPanel(const DebugHudSnapshot &snapshot, int width,
                         int height) {
  const float panelW = 508.0f;
  const float panelH = 446.0f;
  const float panelX = static_cast<float>(width) - panelW - 14.0f;
  const float panelTop = static_cast<float>(height) - 122.0f;
  const float panelBottom = panelTop - panelH;

  drawFilledRect(panelX, panelBottom, panelX + panelW, panelTop, 0.05f, 0.07f,
                 0.11f, 0.88f);
  drawRectOutline(panelX, panelBottom, panelX + panelW, panelTop, 0.40f, 0.86f,
                  0.94f, 0.88f);

  const float tx = panelX + 12.0f;
  float ty = panelTop - 18.0f;
  const float step = 16.0f;
  char line[224];

  glColor3f(0.45f, 0.92f, 1.0f);
  std::snprintf(line, sizeof(line), "%s | Controle: %s [F3]",
                gameModeName(snapshot.gameMode),
                characterTypeName(snapshot.controlledCharacter));
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  const char *breedLabel = (snapshot.selectedDogName[0] != '\0')
                               ? snapshot.selectedDogName
                               : "Poodle";
  std::snprintf(
      line, sizeof(line), "%s: %s (%d/%d) | Asset: %s",
      snapshot.selectedDogGender == DogGender::Female ? "Cadela" : "Cachorro",
      breedLabel, snapshot.selectedDogIndex + 1,
      (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount : 1,
      snapshot.selectedDogModelPath);
  glColor3f(0.86f, 0.94f, 0.98f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(
      line, sizeof(line), "Estado: %s | Cam: %s | FPS: %.1f | Dif: %.0f%%",
      gameStateName(snapshot.gameState), cameraModeName(snapshot.cameraMode),
      static_cast<double>(snapshot.fps),
      static_cast<double>(snapshot.difficultyFactor * 100.0f));
  glColor3f(0.95f, 0.97f, 1.0f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(line, sizeof(line),
                  "DogAI FSM: %s | Fx: %d->%d | Vel Dog: %.2f | Vel Tut: %.2f",
                  dogStateName(snapshot.dogAiState), snapshot.dogAiLane,
                  snapshot.dogAiTargetLane,
                  static_cast<double>(snapshot.dogAiSpeed),
                  static_cast<double>(snapshot.playerSpeed));
    glColor3f(1.0f, 0.86f, 0.50f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Dist Long: %.2fm | Dist Lat: %.2fm | CapDisp:%s Bloq:%s",
                  static_cast<double>(snapshot.chaseDistance),
                  static_cast<double>(snapshot.lateralDistance),
                  snapshot.canCaptureDog ? "SIM" : "NAO",
                  snapshot.captureBlockedByObstacle ? "SIM" : "NAO");
    glColor3f(0.86f, 0.98f, 0.82f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    if (snapshot.dogAiHasDetectedObstacle) {
      std::snprintf(
          line, sizeof(line), "Obstaculo DogAI: %s (%.2f m)",
          obstacleTypeName(snapshot.dogAiDetectedObstacleType),
          static_cast<double>(snapshot.dogAiDetectedObstacleDistance));
    } else {
      std::snprintf(line, sizeof(line), "Obstaculo DogAI: Nenhum no horizonte");
    }
    glColor3f(0.98f, 0.72f, 0.56f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Esc:%.2fs Cd:%.2fs | Atra:%.2fs | RecDog:%.2fs",
                  static_cast<double>(snapshot.dogAiEscapeTimer),
                  static_cast<double>(snapshot.dogAiEscapeCooldown),
                  static_cast<double>(snapshot.dogAiAttractedTimer),
                  static_cast<double>(snapshot.dogAiRecoverTimer));
    glColor3f(0.96f, 0.82f, 0.80f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Petiscos: %d/%d Cd:%.1fs | Vuln:%.2fs Pen:%.2fs",
                  snapshot.treatInventory, snapshot.treatMaxInventory,
                  static_cast<double>(snapshot.treatCooldownRemaining),
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining),
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    glColor3f(0.96f, 0.90f, 0.70f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Tutora(P): X=%.2f Y=%.2f Z=%.2f | Fx:%d->%d Slide:%d",
                  static_cast<double>(snapshot.playerPosition.x),
                  static_cast<double>(snapshot.playerPosition.y),
                  static_cast<double>(snapshot.playerPosition.z),
                  snapshot.playerLane, snapshot.playerTargetLane,
                  snapshot.playerDucking ? 1 : 0);
    glColor3f(0.90f, 0.96f, 1.0f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line), "DogAI Pos: X=%.2f Z=%.2f | Tempo: %.2fs",
                  static_cast<double>(snapshot.dogAiPosition.x),
                  static_cast<double>(snapshot.dogAiPosition.z),
                  static_cast<double>(snapshot.matchElapsedTime));
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;
  } else {
    std::snprintf(
        line, sizeof(line), "OwnerAI FSM: %s | Faixa: %d -> %d | Vel: %.2f m/s",
        ownerStateName(snapshot.ownerState), snapshot.ownerLane,
        snapshot.ownerTargetLane, static_cast<double>(snapshot.ownerSpeed));
    glColor3f(1.0f, 0.86f, 0.50f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line), "Dist Long: %.2f m | Dist Lat: %.2f m",
                  static_cast<double>(snapshot.chaseDistance),
                  static_cast<double>(snapshot.lateralDistance));
    glColor3f(0.95f, 0.92f, 0.80f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    if (snapshot.ownerHasDetectedObstacle) {
      std::snprintf(
          line, sizeof(line), "Obstaculo IA: %s (%.2f m)",
          obstacleTypeName(snapshot.ownerDetectedObstacleType),
          static_cast<double>(snapshot.ownerDetectedObstacleDistance));
    } else {
      std::snprintf(line, sizeof(line), "Obstaculo IA: Nenhum no horizonte");
    }
    glColor3f(0.98f, 0.72f, 0.56f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Recover IA: %.2fs | Vulnerab. Dog: %.2fs | Penal: %.2fs",
                  static_cast<double>(snapshot.ownerRecoverTimer),
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining),
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    glColor3f(0.96f, 0.80f, 0.80f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Jogador: X=%.2f Y=%.2f Z=%.2f | Vel: %.2f | Fx:%d->%d",
                  static_cast<double>(snapshot.playerPosition.x),
                  static_cast<double>(snapshot.playerPosition.y),
                  static_cast<double>(snapshot.playerPosition.z),
                  static_cast<double>(snapshot.playerSpeed),
                  snapshot.playerLane, snapshot.playerTargetLane);
    glColor3f(0.90f, 0.96f, 1.0f);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line), "Tutora Pos: X=%.2f Z=%.2f | Chao:%d Agach:%d",
        static_cast<double>(snapshot.ownerPosition.x),
        static_cast<double>(snapshot.ownerPosition.z),
        snapshot.playerGrounded ? 1 : 0, snapshot.playerDucking ? 1 : 0);
    drawTrueTypeString(tx, ty, &kSmallFontToken, line);
    ty -= step;
  }

  // Telemetria vertical e de trampolins/muros (Fases 3.3 e 3.4)
  std::snprintf(line, sizeof(line),
                "Vert(P): Y=%.2fm Vy=%.2f | %s (%s) | SupY=%.2fm",
                static_cast<double>(snapshot.playerPosition.y),
                static_cast<double>(snapshot.playerVerticalVelocity),
                verticalStateName(snapshot.playerGrounded,
                                  snapshot.playerVerticalVelocity,
                                  snapshot.playerJumpOrigin),
                jumpOriginName(snapshot.playerJumpOrigin),
                static_cast<double>(snapshot.playerSupportHeight));
  glColor3f(0.48f, 0.96f, 0.98f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Salto: Y0=%.2fm Apex=%.2fm Imp=%.2f tVoo=%.2fs | Tramp:#%lu",
                static_cast<double>(snapshot.playerLaunchHeight),
                static_cast<double>(snapshot.playerPredictedApexY),
                static_cast<double>(snapshot.playerAppliedBoostImpulse),
                static_cast<double>(snapshot.playerTimeSinceLaunch),
                static_cast<unsigned long>(snapshot.playerLastTrampolineId));
  glColor3f(0.86f, 1.0f, 0.44f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  if (snapshot.hasNearestWall) {
    std::snprintf(line, sizeof(line),
                  "Sup(P): #%lu %s Incl=%.1f | Contato: %s | Muro: %.2fm",
                  static_cast<unsigned long>(snapshot.playerSurfaceId),
                  surfaceTypeName(snapshot.playerSurfaceType),
                  static_cast<double>(snapshot.playerRampSlopeDegrees),
                  contactTypeName(snapshot.playerLastContact),
                  static_cast<double>(snapshot.nearestWallDistance));
  } else {
    std::snprintf(line, sizeof(line),
                  "Sup(P): #%lu %s Incl=%.1f | Contato: %s | Muro: --",
                  static_cast<unsigned long>(snapshot.playerSurfaceId),
                  surfaceTypeName(snapshot.playerSurfaceType),
                  static_cast<double>(snapshot.playerRampSlopeDegrees),
                  contactTypeName(snapshot.playerLastContact));
  }
  glColor3f(0.68f, 0.96f, 0.80f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Vert(IA): Y=%.2fm Vy=%.2f | %s %s | |dY|=%.2fm",
                static_cast<double>(snapshot.aiHeight),
                static_cast<double>(snapshot.aiVerticalVelocity),
                snapshot.aiGrounded ? "GND" : "AIR",
                surfaceTypeName(snapshot.aiSurfaceType),
                static_cast<double>(snapshot.verticalSeparation));
  glColor3f(0.98f, 0.88f, 0.62f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Estrut: Plat=%d Ramp=%d Tramp=%d Muro=%d | %s",
                snapshot.activePlatforms, snapshot.activeRamps,
                snapshot.activeTrampolines, snapshot.activeHighWalls,
                verticalPatternName(snapshot.activeVerticalPattern));
  glColor3f(0.84f, 0.92f, 1.0f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Segs: %d (recicl: %d) | Obst: %d | Bisc: %d | Col: %d",
                snapshot.activeSegments, snapshot.recycledSegments,
                snapshot.activeObstacles, snapshot.activeBiscuits,
                snapshot.totalCollisions);
  glColor3f(0.84f, 0.96f, 0.84f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line), "Resultado: %s",
                (snapshot.gameState == GameState::Victory)
                    ? "Vitoria (Resgate concluido)"
                    : gameOverReasonName(snapshot.gameOverReason));
  glColor3f(1.0f, 0.68f, 0.62f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "[F1]Luz:%s [F2]Shd:%s [F4]Vert:%s [F5]Tramp:%s | ForaPool:%s",
                snapshot.renderOptions.lightingEnabled ? "ON" : "OFF",
                snapshot.renderOptions.smoothShading ? "SMOOTH" : "FLAT",
                snapshot.verticalDebugCourseEnabled ? "ON" : "OFF",
                snapshot.trampolineDebugCourseEnabled ? "ON" : "OFF",
                snapshot.ownerOutsideActiveWorld ? "SIM" : "NAO");
  glColor3f(0.76f, 0.82f, 0.90f);
  drawTrueTypeString(tx, ty, &kSmallFontToken, line);
  ty -= step;

  drawTrueTypeString(
      tx, ty, &kSmallFontToken,
      "3D: Lim=Tramp Rosa=Muro Ouro=Arco Cian=Dog/Rmp Azl=Veic Vrd=Plt");
}

void HUD::drawPauseBanner(const DebugHudSnapshot &snapshot, int width,
                          int height, HudHitAction hoveredAction) {
  const HudRect card = pauseCardRect(width, height);
  const float cx = (card.x0 + card.x1) * 0.5f;

  drawCozyPanel(card, 16.0f, 0.06f, 0.08f, 0.12f, 0.94f, 1.0f, 0.88f, 0.45f,
                0.86f);

  drawCenteredStrokeTitle(cx, card.y1 - 40.0f, 20.0f, 2.3f, "PAUSADO", 1.0f,
                          0.90f, 0.50f);

  drawMissionListBox(snapshot, card.x0 + 22.0f, card.y0 + 68.0f,
                     card.x1 - 22.0f, card.y1 - 60.0f);

  drawPillButton(pauseButtonRect(width, height, 0), &kSmallFontToken, "Retomar",
                 PillVariant::Primary, false,
                 hoveredAction == HudHitAction::PauseResume);
  drawPillButton(pauseButtonRect(width, height, 1), &kSmallFontToken,
                 "Reiniciar", PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::PauseRestart);
  drawPillButton(pauseButtonRect(width, height, 2), &kSmallFontToken, "Menu",
                 PillVariant::Ghost, false,
                 hoveredAction == HudHitAction::PauseMenu);
}

void HUD::drawGameOverScreen(const DebugHudSnapshot &snapshot, int width,
                             int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Durante a cutscene de Game Over (captura no Modo Fuga ou tombo/fuga no Modo
  // Resgate), mantem a cena 3D livre por ~1.75s com faixa discreta e depois
  // exibe o card na esquerda para que o jogador continue vendo a animacao final
  // na direita!
  if (isEndScreenCutsceneStrip(snapshot)) {
    const char *dogName = (snapshot.selectedDogName[0] != '\0')
                              ? snapshot.selectedDogName
                              : "Toto";
    const bool femaleDog = snapshot.selectedDogGender == DogGender::Female;
    char bannerBuffer[96];
    if (snapshot.gameMode == GameMode::Rescue) {
      if (snapshot.gameOverReason == GameOverReason::DogEscaped) {
        std::snprintf(bannerBuffer, sizeof(bannerBuffer),
                      "%s FUGIU PARA LONGE!", dogName);
      } else {
        std::snprintf(bannerBuffer, sizeof(bannerBuffer),
                      "TROPECO! %s ESCAPOU!", dogName);
      }
    } else if (snapshot.gameOverReason == GameOverReason::OwnerCapture) {
      std::snprintf(bannerBuffer, sizeof(bannerBuffer), "%s CAPTURAD%s!",
                    dogName, femaleDog ? "A" : "O");
    } else {
      std::snprintf(bannerBuffer, sizeof(bannerBuffer), "CORRIDA ENCERRADA!");
    }
    const char *bannerText = bannerBuffer;
    const float bannerW = 390.0f;
    const float bannerH = 44.0f;
    const float bx0 = (w - bannerW) * 0.5f;
    const float by1 = h - 20.0f;
    const float by0 = by1 - bannerH;
    const HudRect bannerRect(bx0, by0, bx0 + bannerW, by1);
    drawCozyPanel(bannerRect, 14.0f, 0.08f, 0.10f, 0.15f, 0.88f, 0.98f, 0.54f,
                  0.34f, 0.92f);
    drawCenteredBoldString(bannerRect, &kMediumFontToken, -6.0f, bannerText,
                           1.0f, 0.84f, 0.52f);

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawPillButton(playAgainRect, &kSmallFontToken, "Jogar Novamente",
                   PillVariant::Primary, false,
                   hoveredAction == HudHitAction::EndPlayAgain);
    drawPillButton(menuRect, &kSmallFontToken, "Menu", PillVariant::Ghost,
                   false, hoveredAction == HudHitAction::EndMenu);
    return;
  }

  const float fade =
      snapshot.gameOverCaptureCutsceneActive
          ? clamp((snapshot.gameOverAnimTime - 1.75f) / 0.35f, 0.0f, 1.0f)
          : 1.0f;
  const float backdropAlpha =
      snapshot.gameOverCaptureCutsceneActive ? (0.20f * fade) : 0.62f;

  drawFilledRect(0.0f, 0.0f, w, h, 0.04f, 0.05f, 0.08f, backdropAlpha);

  const HudRect card = endScreenCardRect(snapshot, width, height);
  const float x0 = card.x0;
  const float x1 = card.x1;
  const float y1 = card.y1;
  const float cx = (x0 + x1) * 0.5f;

  drawCozyPanel(card, 16.0f, 0.08f, 0.10f, 0.15f, 0.92f * fade, 0.96f, 0.36f,
                0.28f, 0.90f * fade);

  drawCenteredStrokeTitle(cx, y1 - 40.0f, 20.0f, 2.3f, "FIM DE JOGO", 1.0f,
                          0.44f, 0.34f);

  char line[160];
  const char *dogLabel =
      (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Toto";
  const char *dogBreedLabel = (snapshot.selectedDogBreedName[0] != '\0')
                                  ? snapshot.selectedDogBreedName
                                  : "Poodle";
  const char *ownerLabel = (snapshot.selectedOwnerName[0] != '\0')
                               ? snapshot.selectedOwnerName
                               : "Clara";
  std::snprintf(line, sizeof(line), "%s (%s) | Tutora: %s", dogLabel,
                dogBreedLabel, ownerLabel);
  glColor3f(0.76f, 0.88f, 0.96f);
  drawTrueTypeString(x0 + 28.0f, y1 - 62.0f, &kSmallFontToken, line);

  std::snprintf(line, sizeof(line), "Motivo: %s",
                gameOverReasonName(snapshot.gameOverReason));
  glColor3f(1.0f, 0.84f, 0.68f);
  drawTrueTypeString(x0 + 28.0f, y1 - 82.0f, &kSmallFontToken, line);

  float sy = y1 - 114.0f;
  const float step = 23.0f;

  if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(line, sizeof(line), "Tempo de corrida: %.2f s",
                  static_cast<double>(snapshot.matchElapsedTime));
    drawBoldTrueTypeString(x0 + 28.0f, sy, &kMediumFontToken, line, 1.0f, 0.92f,
                           0.56f);
    sy -= step + 4.0f;

    std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                  static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.92f, 0.96f, 0.98f);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);
    sy -= step;

    std::snprintf(line, sizeof(line),
                  "Petiscos coletados: %d  |  Utilizados: %d",
                  snapshot.treatsCollectedTotal, snapshot.treatsUsedTotal);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);
    sy -= step;

    if (snapshot.hasRescueRecord) {
      std::snprintf(line, sizeof(line), "Melhor tempo de resgate: %.2f s",
                    static_cast<double>(snapshot.rescueBestTime));
    } else {
      std::snprintf(line, sizeof(line),
                    "Melhor tempo de resgate: sem recorde ainda");
    }
    glColor3f(0.82f, 0.92f, 1.0f);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);
  } else {
    std::snprintf(line, sizeof(line), "Pontuacao final: %d", snapshot.score);
    drawBoldTrueTypeString(x0 + 28.0f, sy, &kMediumFontToken, line, 1.0f, 0.92f,
                           0.56f);
    sy -= step + 4.0f;

    std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                  static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.92f, 0.96f, 0.98f);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Biscoitos coletados: %d",
                  snapshot.biscuitsCollected);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Recorde: %d  |  Melhor combo: %dx (%d)",
                  snapshot.highScore, snapshot.maxComboMultiplier,
                  snapshot.maxComboCount);
    glColor3f(0.82f, 0.92f, 1.0f);
    drawTrueTypeString(x0 + 28.0f, sy, &kSmallFontToken, line);

    if (snapshot.isNewRecord) {
      drawBoldTrueTypeString(x0 + 280.0f, y1 - 114.0f, &kMediumFontToken,
                             "NOVO RECORDE!", 0.32f, 0.98f, 0.58f);
    }
  }

  drawMissionListBox(snapshot, x0 + 24.0f, card.y0 + 68.0f, x1 - 24.0f,
                     card.y0 + 162.0f);

  HudRect playAgainRect;
  HudRect menuRect;
  endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
  drawPillButton(playAgainRect, &kSmallFontToken, "Jogar Novamente",
                 PillVariant::Primary, false,
                 hoveredAction == HudHitAction::EndPlayAgain);
  drawPillButton(menuRect, &kSmallFontToken, "Menu", PillVariant::Ghost, false,
                 hoveredAction == HudHitAction::EndMenu);
}

void HUD::drawVictoryScreen(const DebugHudSnapshot &snapshot, int width,
                            int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Mesma apresentacao da cutscene 3D de captura no Modo Resgate: mostra a
  // tutora pegando o cachorro no colo em tela livre por ~1.75s e depois
  // posiciona o card de vitoria a esquerda
  if (isEndScreenCutsceneStrip(snapshot)) {
    const float bannerW = 340.0f;
    const float bannerH = 44.0f;
    const float bx0 = (w - bannerW) * 0.5f;
    const float by1 = h - 20.0f;
    const float by0 = by1 - bannerH;
    const HudRect bannerRect(bx0, by0, bx0 + bannerW, by1);
    drawCozyPanel(bannerRect, 14.0f, 0.06f, 0.13f, 0.11f, 0.88f, 0.34f, 0.96f,
                  0.60f, 0.94f);
    const char *dogName = (snapshot.selectedDogName[0] != '\0')
                              ? snapshot.selectedDogName
                              : "Toto";
    char bannerText[96];
    std::snprintf(bannerText, sizeof(bannerText), "%s RESGATAD%s!", dogName,
                  snapshot.selectedDogGender == DogGender::Female ? "A" : "O");
    drawCenteredBoldString(bannerRect, &kMediumFontToken, -6.0f, bannerText,
                           0.44f, 1.0f, 0.68f);

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawPillButton(playAgainRect, &kSmallFontToken, "Jogar Novamente",
                   PillVariant::Primary, false,
                   hoveredAction == HudHitAction::EndPlayAgain, true);
    drawPillButton(menuRect, &kSmallFontToken, "Menu", PillVariant::Ghost,
                   false, hoveredAction == HudHitAction::EndMenu, true);
    return;
  }

  const float fade =
      snapshot.gameOverCaptureCutsceneActive
          ? clamp((snapshot.gameOverAnimTime - 1.75f) / 0.35f, 0.0f, 1.0f)
          : 1.0f;
  const float backdropAlpha =
      snapshot.gameOverCaptureCutsceneActive ? (0.20f * fade) : 0.60f;

  drawFilledRect(0.0f, 0.0f, w, h, 0.04f, 0.08f, 0.07f, backdropAlpha);

  const HudRect card = endScreenCardRect(snapshot, width, height);
  const float x0 = card.x0;
  const float x1 = card.x1;
  const float y1 = card.y1;
  const float cx = (x0 + x1) * 0.5f;

  drawCozyPanel(card, 16.0f, 0.07f, 0.13f, 0.12f, 0.92f * fade, 0.34f, 0.96f,
                0.60f, 0.94f * fade);

  const char *titleDogName =
      (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Toto";
  char victoryTitle[96];
  std::snprintf(victoryTitle, sizeof(victoryTitle), "%s RESGATAD%s!",
                titleDogName,
                snapshot.selectedDogGender == DogGender::Female ? "A" : "O");
  drawCenteredStrokeTitle(cx, y1 - 40.0f, 17.5f, 2.2f, victoryTitle, 0.40f,
                          0.98f, 0.64f);

  char line[160];
  const char *dogLabel =
      (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Toto";
  const char *dogBreedLabel = (snapshot.selectedDogBreedName[0] != '\0')
                                  ? snapshot.selectedDogBreedName
                                  : "Poodle";
  const char *ownerLabel = (snapshot.selectedOwnerName[0] != '\0')
                               ? snapshot.selectedOwnerName
                               : "Clara";
  std::snprintf(line, sizeof(line), "%s (%s) | Tutora: %s", dogLabel,
                dogBreedLabel, ownerLabel);
  glColor3f(0.94f, 0.96f, 0.86f);
  drawCenteredTrueTypeString(HudRect(x0, y1 - 70.0f, x1, y1 - 52.0f),
                             &kSmallFontToken, -4.0f, line);

  float sy = y1 - 96.0f;
  const float step = 22.0f;

  std::snprintf(line, sizeof(line), "Tempo total: %.2f segundos",
                static_cast<double>(snapshot.matchElapsedTime));
  drawBoldTrueTypeString(x0 + 30.0f, sy, &kMediumFontToken, line, 1.0f, 0.92f,
                         0.52f);
  sy -= step + 4.0f;

  std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                static_cast<double>(snapshot.distanceTraveled));
  glColor3f(0.92f, 0.96f, 0.98f);
  drawTrueTypeString(x0 + 30.0f, sy, &kSmallFontToken, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Petiscos coletados: %d",
                snapshot.treatsCollectedTotal);
  drawTrueTypeString(x0 + 30.0f, sy, &kSmallFontToken, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Petiscos utilizados: %d",
                snapshot.treatsUsedTotal);
  drawTrueTypeString(x0 + 30.0f, sy, &kSmallFontToken, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Quantidade de colisoes: %d",
                snapshot.totalCollisions);
  drawTrueTypeString(x0 + 30.0f, sy, &kSmallFontToken, line);
  sy -= step;

  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s",
                  static_cast<double>(snapshot.rescueBestTime));
  } else {
    std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s",
                  static_cast<double>(snapshot.matchElapsedTime));
  }
  glColor3f(0.82f, 0.94f, 1.0f);
  drawTrueTypeString(x0 + 30.0f, sy, &kSmallFontToken, line);

  if (snapshot.isNewRecord) {
    drawBoldTrueTypeString(x0 + 280.0f, y1 - 96.0f, &kMediumFontToken,
                           "NOVO RECORDE!", 1.0f, 0.88f, 0.28f);
  }

  drawMissionListBox(snapshot, x0 + 24.0f, card.y0 + 68.0f, x1 - 24.0f,
                     card.y0 + 162.0f);

  HudRect playAgainRect;
  HudRect menuRect;
  endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
  drawPillButton(playAgainRect, &kSmallFontToken, "Jogar Novamente",
                 PillVariant::Primary, false,
                 hoveredAction == HudHitAction::EndPlayAgain, true);
  drawPillButton(menuRect, &kSmallFontToken, "Menu", PillVariant::Ghost, false,
                 hoveredAction == HudHitAction::EndMenu, true);
}

void HUD::drawIntroCutsceneOverlay(const DebugHudSnapshot &snapshot, int width,
                                   int height, HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const float t = snapshot.introAnimTime;
  const float retractStart = config::kIntroPhase2BreakEnd + 0.15f;
  const float denom = config::kIntroCutsceneDuration - retractStart;
  const float retractU =
      (denom > 1e-4f) ? clamp((t - retractStart) / denom, 0.0f, 1.0f) : 1.0f;
  const float smoothRetract = retractU * retractU * (3.0f - 2.0f * retractU);
  const float barHeight = lerp(58.0f, 0.0f, smoothRetract);

  if (barHeight <= 1.0f) {
    return;
  }

  // Barras de cinema sutis no topo e na base + linha de progresso suave
  drawFilledRect(0.0f, h - barHeight, w, h, 0.04f, 0.05f, 0.08f, 0.90f);
  drawFilledRect(0.0f, 0.0f, w, barHeight, 0.04f, 0.05f, 0.08f, 0.92f);

  const float progress = clamp(t / config::kIntroCutsceneDuration, 0.0f, 1.0f);
  drawFilledRect(0.0f, barHeight - 3.0f, w * progress, barHeight, 1.0f, 0.80f,
                 0.28f, 0.92f);

  if (barHeight < 26.0f) {
    return;
  }

  const char *ownerName = (snapshot.selectedOwnerName[0] != '\0')
                              ? snapshot.selectedOwnerName
                              : "Clara";
  const char *dogName =
      (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Toto";
  const bool femaleDog = snapshot.selectedDogGender == DogGender::Female;

  char cue[160];
  float cr = 0.98f;
  float cg = 0.94f;
  float cb = 0.82f;
  if (t < config::kIntroPhase1WalkEnd) {
    std::snprintf(cue, sizeof(cue), "%s passeia com %s na coleira...",
                  ownerName, dogName);
  } else if (t < config::kIntroPhase2AttentionEnd) {
    std::snprintf(cue, sizeof(cue), "Olhe! Uma borboleta voou bem perto de %s!",
                  dogName);
    cr = 0.50f;
    cg = 0.96f;
    cb = 0.94f;
  } else if (t < config::kIntroPhase2BreakEnd) {
    std::snprintf(cue, sizeof(cue),
                  "%s se soltou para perseguir a borboleta! %s: Volta aqui!",
                  dogName, ownerName);
    cr = 1.00f;
    cg = 0.84f;
    cb = 0.36f;
  } else if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(cue, sizeof(cue), "Corra e resgate %s %s!",
                  femaleDog ? "a" : "o", femaleDog ? "cadela" : "cachorro");
    cr = 0.44f;
    cg = 0.98f;
    cb = 0.66f;
  } else {
    std::snprintf(cue, sizeof(cue), "Fuja pela vizinhanca!");
    cr = 0.98f;
    cg = 0.86f;
    cb = 0.38f;
  }

  drawBoldTrueTypeString(22.0f, barHeight * 0.5f - 5.0f, &kMediumFontToken, cue,
                         cr, cg, cb);

  drawPillButton(introSkipButtonRect(width), &kSmallFontToken, "Pular >>",
                 PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::IntroSkip);
}

void HUD::drawAudioControlWidget(const DebugHudSnapshot &snapshot, int width,
                                 int height, HudHitAction hoveredAction) {
  const HudRect muteBtn = audioMuteButtonRect(snapshot, width, height);
  const HudRect downBtn = audioVolumeDownRect(snapshot, width, height);
  const HudRect upBtn = audioVolumeUpRect(snapshot, width, height);

  const int volPct = clamp(snapshot.audioVolumePercent, 0, 100);
  const bool effectivelyMuted = snapshot.audioMuted || (volPct <= 0);
  const bool hovMute = (hoveredAction == HudHitAction::AudioMuteToggle);
  const bool hovDown = (hoveredAction == HudHitAction::AudioVolumeDown);
  const bool hovUp = (hoveredAction == HudHitAction::AudioVolumeUp);

  // Botao principal: icone de alto-falante + nivel atual ("80%" ou "MUDO")
  const float mLift = hovMute ? 1.0f : 0.0f;
  const HudRect mBox(muteBtn.x0, muteBtn.y0 + mLift, muteBtn.x1,
                     muteBtn.y1 + mLift);
  drawRoundedRect(mBox.x0, mBox.y0, mBox.x1, mBox.y1, 10.0f,
                  effectivelyMuted ? 0.25f : (hovMute ? 0.21f : 0.12f),
                  effectivelyMuted ? 0.13f : (hovMute ? 0.29f : 0.17f),
                  effectivelyMuted ? 0.16f : (hovMute ? 0.40f : 0.26f), 0.88f);
  drawRoundedRectOutline(mBox.x0, mBox.y0, mBox.x1, mBox.y1, 10.0f,
                         effectivelyMuted ? 0.98f : (hovMute ? 1.00f : 0.54f),
                         effectivelyMuted ? 0.44f : (hovMute ? 0.86f : 0.72f),
                         effectivelyMuted ? 0.34f : (hovMute ? 0.44f : 0.86f),
                         (effectivelyMuted || hovMute) ? 0.94f : 0.55f, 1.3f);

  // Icone vetorial de alto-falante a esquerda do botao
  const float iconX = mBox.x0 + 13.0f;
  const float iconY = 0.5f * (mBox.y0 + mBox.y1);
  const float ir = effectivelyMuted ? 0.98f : 0.94f;
  const float ig = effectivelyMuted ? 0.56f : 0.97f;
  const float ib = effectivelyMuted ? 0.44f : 0.99f;
  glColor4f(ir, ig, ib, 0.98f);
  glBegin(GL_QUADS);
  glVertex2f(iconX - 6.0f, iconY - 3.0f);
  glVertex2f(iconX - 2.0f, iconY - 3.0f);
  glVertex2f(iconX - 2.0f, iconY + 3.0f);
  glVertex2f(iconX - 6.0f, iconY + 3.0f);
  glEnd();
  glBegin(GL_POLYGON);
  glVertex2f(iconX - 2.5f, iconY - 3.0f);
  glVertex2f(iconX + 3.5f, iconY - 7.0f);
  glVertex2f(iconX + 3.5f, iconY + 7.0f);
  glVertex2f(iconX - 2.5f, iconY + 3.0f);
  glEnd();

  if (effectivelyMuted) {
    glColor4f(1.00f, 0.42f, 0.34f, 0.98f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(iconX + 6.0f, iconY - 4.0f);
    glVertex2f(iconX + 12.0f, iconY + 4.0f);
    glVertex2f(iconX + 6.0f, iconY + 4.0f);
    glVertex2f(iconX + 12.0f, iconY - 4.0f);
    glEnd();
    glLineWidth(1.0f);
  } else {
    glColor4f(0.46f, 0.94f, 0.98f, 0.96f);
    glLineWidth(1.6f);
    const int arcs = (volPct >= 55) ? 2 : 1;
    for (int aIdx = 0; aIdx < arcs; ++aIdx) {
      const float rad = (aIdx == 0) ? 5.5f : 9.0f;
      glBegin(GL_LINE_STRIP);
      for (int s = -3; s <= 3; ++s) {
        const float ang = static_cast<float>(s) * 0.24f;
        glVertex2f(iconX + 3.0f + std::cos(ang) * rad,
                   iconY + std::sin(ang) * rad);
      }
      glEnd();
    }
    glLineWidth(1.0f);
  }

  char volLabel[16];
  if (effectivelyMuted) {
    std::snprintf(volLabel, sizeof(volLabel), "MUDO");
  } else {
    std::snprintf(volLabel, sizeof(volLabel), "%d%%", volPct);
  }
  const HudRect textArea(mBox.x0 + 27.0f, mBox.y0, mBox.x1 - 4.0f, mBox.y1);
  drawCenteredBoldString(textArea, &kSmallFontToken, -4.5f, volLabel,
                         effectivelyMuted ? 1.00f : 0.96f,
                         effectivelyMuted ? 0.62f : 0.97f,
                         effectivelyMuted ? 0.50f : 0.99f, true);

  drawPillButton(downBtn, &kSmallFontToken, "-", PillVariant::Secondary, false,
                 hovDown);
  drawPillButton(upBtn, &kSmallFontToken, "+", PillVariant::Secondary, false,
                 hovUp);

  if (hovMute || hovDown || hovUp) {
    const HudRect bar = audioControlBarRect(snapshot, width, height);
    const HudRect hintRect(bar.x0 - 24.0f, bar.y0 - 22.0f, bar.x1,
                           bar.y0 - 3.0f);
    drawRoundedRect(hintRect.x0, hintRect.y0, hintRect.x1, hintRect.y1, 6.0f,
                    0.06f, 0.09f, 0.14f, 0.88f);
    drawCenteredTrueTypeString(hintRect, &kSmallFontToken, -4.0f,
                               "[M] Mutar  [- / +] Vol");
  }
}

void HUD::drawPawIcon(float cx, float cy, float size, bool active) {
  const float r = active ? 0.96f : 0.34f;
  const float g = active ? 0.56f : 0.36f;
  const float b = active ? 0.42f : 0.40f;
  const float alpha = active ? 0.95f : 0.55f;
  // Almofada oval e quatro dedos elipticos, sem cantos ou contornos quadrados.
  const float pads[5][4] = {{0.0f, -0.22f, 0.55f, 0.43f},
                            {-0.70f, 0.25f, 0.23f, 0.29f},
                            {-0.27f, 0.65f, 0.23f, 0.31f},
                            {0.27f, 0.65f, 0.23f, 0.31f},
                            {0.70f, 0.25f, 0.23f, 0.29f}};
  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, alpha);
  for (int pad = 0; pad < 5; ++pad) {
    const float px = cx + pads[pad][0] * size;
    const float py = cy + pads[pad][1] * size;
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(px, py);
    for (int i = 0; i <= 32; ++i) {
      const float angle = 2.0f * kHudPi * static_cast<float>(i) / 32.0f;
      glVertex2f(px + std::cos(angle) * pads[pad][2] * size,
                 py + std::sin(angle) * pads[pad][3] * size);
    }
    glEnd();
  }
  glPopAttrib();
}

void HUD::drawFilledRect(float x0, float y0, float x1, float y1, float r,
                         float g, float b, float a) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_QUADS);
  glVertex2f(x0, y0);
  glVertex2f(x1, y0);
  glVertex2f(x1, y1);
  glVertex2f(x0, y1);
  glEnd();
  glDisable(GL_BLEND);
}

void HUD::drawRectOutline(float x0, float y0, float x1, float y1, float r,
                          float g, float b, float a) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glLineWidth(1.5f);
  glBegin(GL_LINE_LOOP);
  glVertex2f(x0, y0);
  glVertex2f(x1, y0);
  glVertex2f(x1, y1);
  glVertex2f(x0, y1);
  glEnd();
  glDisable(GL_BLEND);
}

void HUD::drawTrueTypeString(float x, float y, void *font, const char *text) {
  GLfloat currentColor[4] = {0.90f, 0.94f, 0.98f, 1.0f};
  glGetFloatv(GL_CURRENT_COLOR, currentColor);
  ::paw::drawTrueTypeString(x, y, font, text, currentColor[0], currentColor[1],
                            currentColor[2], currentColor[3]);
}

void HUD::drawCenteredTrueTypeString(const HudRect &rect, void *font,
                                     float baselineOffsetY, const char *text) {
  if (text == nullptr) {
    return;
  }
  const float pixelWidth =
      fontRuntime().font.measure(text, fontPixelHeight(font));
  const float cx = (rect.x0 + rect.x1) * 0.5f;
  const float cy = (rect.y0 + rect.y1) * 0.5f;
  drawTrueTypeString(cx - pixelWidth * 0.5f, cy + baselineOffsetY, font, text);
}

void HUD::drawUiButton(const HudRect &rect, void *font, const char *label,
                       bool primary, bool hovered, bool emeraldTheme) {
  drawPillButton(rect, font, label,
                 primary ? PillVariant::Primary : PillVariant::Secondary, false,
                 hovered, emeraldTheme);
}

void drawMiniTriangle(float x0, float y0, float x1, float y0b, float x2,
                      float y2, float r, float g, float b, float a) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_TRIANGLES);
  glVertex2f(x0, y0);
  glVertex2f(x1, y0b);
  glVertex2f(x2, y2);
  glEnd();
  glDisable(GL_BLEND);
}

void drawKeyCap(float x0, float y0, float x1, float y1, const char *keyText,
                float accR, float accG, float accB) {
  drawRoundedRect(x0, y0 - 2.0f, x1, y1 - 2.0f, 7.0f, 0.04f, 0.06f, 0.10f,
                  0.92f);
  drawRoundedRect(x0, y0, x1, y1, 7.0f, 0.17f, 0.22f, 0.31f, 0.96f);
  drawRoundedRectOutline(x0, y0, x1, y1, 7.0f, accR, accG, accB, 0.90f, 1.3f);
  const float tw = fontRuntime().font.measure(keyText, 15.0f);
  const float tx = 0.5f * (x0 + x1) - tw * 0.5f;
  const float ty = 0.5f * (y0 + y1) - 4.0f;
  drawTrueTypeString(tx, ty, &kSmallFontToken, keyText, 0.98f, 0.98f, 1.0f);
}

void drawMissionListBox(const DebugHudSnapshot &snapshot, float x0, float y0,
                        float x1, float y1) {
  drawRoundedRect(x0, y0, x1, y1, 10.0f, 0.10f, 0.14f, 0.22f, 0.90f);
  drawRoundedRectOutline(x0, y0, x1, y1, 10.0f, 0.44f, 0.78f, 0.92f, 0.55f,
                         1.2f);
  drawBoldTrueTypeString(x0 + 12.0f, y1 - 16.0f, &kSmallFontToken,
                         "MISSOES DA PARTIDA", 0.52f, 0.92f, 0.98f);
  const int count =
      (snapshot.activeMissionCount < 3) ? snapshot.activeMissionCount : 3;
  float ry = y1 - 35.0f;
  char row[144];
  for (int i = 0; i < count; ++i) {
    const HudMissionSummary &m = snapshot.missions[i];
    if (m.completed) {
      std::snprintf(row, sizeof(row), "[OK] %s", m.title);
      glColor3f(0.44f, 0.98f, 0.64f);
    } else {
      std::snprintf(row, sizeof(row), "[%d/%d] %s", m.progress, m.target,
                    m.title);
      glColor3f(0.90f, 0.93f, 0.97f);
    }
    drawTrueTypeString(x0 + 12.0f, ry, &kSmallFontToken, row, 0.90f, 0.94f,
                       0.98f);
    ry -= 18.0f;
  }
}

} // namespace paw
