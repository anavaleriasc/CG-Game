#include "graphics/HUD.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include <GL/freeglut.h>

#include "core/GameConfig.h"
#include "math/MathTypes.h"

namespace paw {

namespace {

constexpr float kHudPi = 3.14159265f;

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
                         borderG, borderB, borderA, 1.8f);
}

void drawDisc2D(float cx, float cy, float radius, float r, float g, float b,
                float a = 1.0f, int slices = 14) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, a);
  glBegin(GL_TRIANGLE_FAN);
  glVertex2f(cx, cy);
  for (int i = 0; i <= slices; ++i) {
    const float ang = 2.0f * kHudPi * static_cast<float>(i) / static_cast<float>(slices);
    glVertex2f(cx + std::cos(ang) * radius, cy + std::sin(ang) * radius);
  }
  glEnd();
  glDisable(GL_BLEND);
}

void drawBoneIcon2D(float cx, float cy, float scale, float r, float g, float b,
                    float a = 1.0f) {
  const float hw = 9.0f * scale;
  const float hh = 2.6f * scale;
  const float kr = 3.2f * scale;
  drawRoundedRect(cx - hw, cy - hh, cx + hw, cy + hh, hh, r, g, b, a);
  drawDisc2D(cx - hw + 0.5f * scale, cy + 2.4f * scale, kr, r, g, b, a, 10);
  drawDisc2D(cx - hw + 0.5f * scale, cy - 2.4f * scale, kr, r, g, b, a, 10);
  drawDisc2D(cx + hw - 0.5f * scale, cy + 2.4f * scale, kr, r, g, b, a, 10);
  drawDisc2D(cx + hw - 0.5f * scale, cy - 2.4f * scale, kr, r, g, b, a, 10);
}

void drawStarIcon2D(float cx, float cy, float outerR, float r, float g, float b) {
  const float innerR = outerR * 0.46f;
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, 0.98f);
  glBegin(GL_TRIANGLE_FAN);
  glVertex2f(cx, cy);
  for (int i = 0; i <= 10; ++i) {
    const float ang = kHudPi * 0.5f + static_cast<float>(i) * (kHudPi / 5.0f);
    const float rad = ((i % 2) == 0) ? outerR : innerR;
    glVertex2f(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
  }
  glEnd();
  glDisable(GL_BLEND);
}

void drawBoltIcon2D(float cx, float cy, float s, float r, float g, float b) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, 0.98f);
  glBegin(GL_TRIANGLES);
  glVertex2f(cx + 2.0f * s, cy + 9.0f * s);
  glVertex2f(cx - 5.5f * s, cy - 0.5f * s);
  glVertex2f(cx + 1.0f * s, cy - 0.5f * s);

  glVertex2f(cx - 2.0f * s, cy - 9.0f * s);
  glVertex2f(cx + 5.5f * s, cy + 0.8f * s);
  glVertex2f(cx - 1.0f * s, cy + 0.8f * s);
  glEnd();
  glDisable(GL_BLEND);
}

void drawClockIcon2D(float cx, float cy, float radius, float r, float g, float b) {
  drawDisc2D(cx, cy, radius, r, g, b, 0.24f, 16);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4f(r, g, b, 0.96f);
  glLineWidth(1.8f);
  glBegin(GL_LINE_LOOP);
  for (int i = 0; i < 16; ++i) {
    const float ang = 2.0f * kHudPi * static_cast<float>(i) / 16.0f;
    glVertex2f(cx + std::cos(ang) * radius, cy + std::sin(ang) * radius);
  }
  glEnd();
  glBegin(GL_LINES);
  glVertex2f(cx, cy);
  glVertex2f(cx, cy + radius * 0.62f);
  glVertex2f(cx, cy);
  glVertex2f(cx + radius * 0.45f, cy - radius * 0.15f);
  glEnd();
  glLineWidth(1.0f);
  glDisable(GL_BLEND);
}

void drawCozyProgressBar(float x0, float y0, float x1, float y1, float ratio,
                         float fillR, float fillG, float fillB,
                         float borderR, float borderG, float borderB) {
  const float h = y1 - y0;
  const float r = h * 0.5f;
  const float clamped = clamp(ratio, 0.0f, 1.0f);

  // Fundo arredondado suave
  drawRoundedRect(x0, y0, x1, y1, r, 0.14f, 0.16f, 0.21f, 0.92f);

  // Preenchimento arredondado + faixa de brilho superior cartoon
  const float fillW = (x1 - x0) * clamped;
  if (fillW > 2.0f) {
    const float fx1 = x0 + fillW;
    drawRoundedRect(x0, y0, fx1, y1, r, fillR, fillG, fillB, 0.96f);
    if (fillW > r * 1.4f && h >= 8.0f) {
      drawRoundedRect(x0 + 3.0f, y0 + h * 0.54f, fx1 - 3.0f, y1 - 2.0f,
                      (h * 0.22f), 1.0f, 0.98f, 0.92f, 0.24f);
    }
  }

  drawRoundedRectOutline(x0, y0, x1, y1, r, borderR, borderG, borderB, 0.72f, 1.2f);
}

void drawBoldBitmapString(float x, float y, void *font, const char *text,
                          float r, float g, float b, bool withShadow = true,
                          float shadowAlpha = 0.45f) {
  if (text == nullptr) {
    return;
  }
  const int ix = static_cast<int>(std::floor(x + 0.5f));
  const int iy = static_cast<int>(std::floor(y + 0.5f));

  if (withShadow) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.03f, 0.05f, 0.08f, shadowAlpha);
    glRasterPos2i(ix + 1, iy - 1);
    for (const char *p = text; *p != '\0'; ++p) {
      glutBitmapCharacter(font, static_cast<unsigned char>(*p));
    }
    glDisable(GL_BLEND);
  }

  glColor3f(r, g, b);
  glRasterPos2i(ix, iy);
  for (const char *p = text; *p != '\0'; ++p) {
    glutBitmapCharacter(font, static_cast<unsigned char>(*p));
  }

  glColor3f(r, g, b);
  glRasterPos2i(ix + 1, iy);
  for (const char *p = text; *p != '\0'; ++p) {
    glutBitmapCharacter(font, static_cast<unsigned char>(*p));
  }
}

void drawCenteredBoldString(const HudRect &rect, void *font,
                            float baselineOffsetY, const char *text, float r,
                            float g, float b, bool withShadow = true) {
  if (text == nullptr) {
    return;
  }
  const int pixelWidth =
      glutBitmapLength(font, reinterpret_cast<const unsigned char *>(text)) + 1;
  const float cx = (rect.x0 + rect.x1) * 0.5f;
  const float cy = (rect.y0 + rect.y1) * 0.5f;
  drawBoldBitmapString(cx - static_cast<float>(pixelWidth) * 0.5f,
                       cy + baselineOffsetY, font, text, r, g, b, withShadow);
}

void drawWrappedBitmapString(float x, float &ioY, float maxWidth,
                             float lineStep, void *font, const char *text,
                             float continuationIndent = 12.0f) {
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

    const int candWidth = glutBitmapLength(
        font, reinterpret_cast<const unsigned char *>(candidate));
    if (lineLen > 0 && static_cast<float>(candWidth) > currentMaxW) {
      lineBuf[lineLen] = '\0';
      const int ix = static_cast<int>(std::floor(currentX + 0.5f));
      const int iy = static_cast<int>(std::floor(ioY + 0.5f));
      glRasterPos2i(ix, iy);
      for (std::size_t i = 0; i < lineLen; ++i) {
        glutBitmapCharacter(font, static_cast<unsigned char>(lineBuf[i]));
      }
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
    const int ix = static_cast<int>(std::floor(currentX + 0.5f));
    const int iy = static_cast<int>(std::floor(ioY + 0.5f));
    glRasterPos2i(ix, iy);
    for (std::size_t i = 0; i < lineLen; ++i) {
      glutBitmapCharacter(font, static_cast<unsigned char>(lineBuf[i]));
    }
    ioY -= lineStep;
  }
}

int strokeTextLength(const char *text) {
  int width = 0;
  for (const char *p = text; *p != '\0';) {
    const unsigned char c0 = static_cast<unsigned char>(p[0]);
    const unsigned char c1 = static_cast<unsigned char>(p[1]);
    if (c0 == 0xC3u && c1 == 0x93u) {
      width += glutStrokeWidth(GLUT_STROKE_ROMAN, 'O');
      p += 2;
    } else {
      width += glutStrokeWidth(GLUT_STROKE_ROMAN, c0);
      ++p;
    }
  }
  return width;
}

void emitStrokeText(const char *text) {
  for (const char *p = text; *p != '\0';) {
    const unsigned char c0 = static_cast<unsigned char>(p[0]);
    const unsigned char c1 = static_cast<unsigned char>(p[1]);
    if (c0 == 0xC3u && c1 == 0x93u) {
      const float wO =
          static_cast<float>(glutStrokeWidth(GLUT_STROKE_ROMAN, 'O'));
      glBegin(GL_LINES);
      glVertex2f(wO * 0.42f, 114.0f);
      glVertex2f(wO * 0.64f, 136.0f);
      glEnd();
      glutStrokeCharacter(GLUT_STROKE_ROMAN, 'O');
      p += 2;
    } else {
      glutStrokeCharacter(GLUT_STROKE_ROMAN, c0);
      ++p;
    }
  }
}

void drawCenteredStrokeTitle(float cx, float y, float targetHeightPx,
                             float lineWidth, const char *text, float r,
                             float g, float b) {
  if (text == nullptr) {
    return;
  }
  const float scale = targetHeightPx / 119.05f;
  const int rawLen = strokeTextLength(text);
  const float totalW = static_cast<float>(rawLen) * scale;
  const float startX = std::floor(cx - totalW * 0.5f + 0.5f);
  const float startY = std::floor(y + 0.5f);

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_LINE_SMOOTH);
  glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
  glLineWidth(lineWidth);

  glPushMatrix();
  glTranslatef(startX + 1.5f, startY - 2.0f, 0.0f);
  glScalef(scale, scale, 1.0f);
  glColor4f(0.02f, 0.04f, 0.07f, 0.52f);
  emitStrokeText(text);
  glPopMatrix();

  glPushMatrix();
  glTranslatef(startX, startY, 0.0f);
  glScalef(scale, scale, 1.0f);
  glColor3f(r, g, b);
  emitStrokeText(text);
  glPopMatrix();

  glLineWidth(1.0f);
  glDisable(GL_LINE_SMOOTH);
  glDisable(GL_BLEND);
}

enum class PillVariant { Primary, Secondary, Ghost };

void drawPillButton(const HudRect &rect, void *font, const char *label,
                    PillVariant variant, bool selected, bool hovered,
                    bool emeraldTheme = false) {
  const float h = rect.y1 - rect.y0;
  const float radius = clamp(h * 0.46f, 4.0f, 18.0f);
  const float baselineOffsetY =
      (font == GLUT_BITMAP_HELVETICA_18) ? -6.0f : -4.0f;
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
  float cardW = 420.0f;
  float cardH = 244.0f;
  if (screen == MenuScreen::Instructions) {
    cardW = 720.0f;
    cardH = 524.0f;
  } else if (screen == MenuScreen::ModeSelect) {
    cardW = 560.0f;
    cardH = 276.0f;
  } else if (screen == MenuScreen::DogSelect) {
    cardW = 720.0f;
    cardH = 424.0f;
  } else if (screen == MenuScreen::Records) {
    cardW = 500.0f;
    cardH = 262.0f;
  }
  const float cx = static_cast<float>(width) * 0.5f;
  const float cy = static_cast<float>(height) * 0.5f;
  return HudRect(cx - cardW * 0.5f, cy - cardH * 0.5f, cx + cardW * 0.5f,
                 cy + cardH * 0.5f);
}

HudRect mainMenuButtonRect(const HudRect &card, int index) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  if (index == 0) {
    return HudRect(cx - 102.0f, card.y1 - 140.0f, cx + 102.0f, card.y1 - 98.0f);
  }
  const float btnW = 114.0f;
  const float gap = 10.0f;
  const float totalW = btnW * 3.0f + gap * 2.0f;
  const float startX = cx - totalW * 0.5f;
  const float bx0 = startX + static_cast<float>(index - 1) * (btnW + gap);
  return HudRect(bx0, card.y0 + 30.0f, bx0 + btnW, card.y0 + 62.0f);
}

HudRect subMenuTopBackRect(const HudRect &card) {
  return HudRect(card.x0 + 18.0f, card.y1 - 44.0f, card.x0 + 100.0f,
                 card.y1 - 16.0f);
}

HudRect modeSelectCardRect(const HudRect &card, int index) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float boxW = 246.0f;
  const float gap = 20.0f;
  const float totalW = boxW * 2.0f + gap;
  const float bx0 =
      (cx - totalW * 0.5f) + static_cast<float>(index) * (boxW + gap);
  return HudRect(bx0, card.y0 + 28.0f, bx0 + boxW, card.y0 + 166.0f);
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
  return HudRect(cx - 98.0f, card.y0 + 22.0f, cx + 98.0f, card.y0 + 60.0f);
}

HudRect pauseCardRect(int width, int height) {
  const float boxW = 400.0f;
  const float boxH = 116.0f;
  const float cx = static_cast<float>(width) * 0.5f;
  const float cy = static_cast<float>(height) * 0.5f;
  return HudRect(cx - boxW * 0.5f, cy - boxH * 0.5f, cx + boxW * 0.5f,
                 cy + boxH * 0.5f);
}

HudRect pauseButtonRect(int width, int height, int index) {
  const HudRect card = pauseCardRect(width, height);
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float btnW = 110.0f;
  const float gap = 12.0f;
  const float totalW = btnW * 3.0f + gap * 2.0f;
  const float startX = cx - totalW * 0.5f;
  const float bx0 = startX + static_cast<float>(index) * (btnW + gap);
  return HudRect(bx0, card.y0 + 22.0f, bx0 + btnW, card.y0 + 56.0f);
}

bool isEndScreenCutsceneStrip(const DebugHudSnapshot &snapshot) {
  return snapshot.gameOverCaptureCutsceneActive &&
         snapshot.gameOverAnimTime < 1.75f;
}

HudRect endScreenCardRect(const DebugHudSnapshot &snapshot, int width,
                          int height) {
  const float boxW =
      (snapshot.gameState == GameState::Victory) ? 466.0f : 456.0f;
  const float boxH =
      (snapshot.gameState == GameState::Victory) ? 308.0f : 284.0f;
  const bool sideLayout =
      snapshot.gameOverCaptureCutsceneActive && (width >= 960);
  const float cx =
      sideLayout ? (42.0f + boxW * 0.5f) : (static_cast<float>(width) * 0.5f);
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

} // namespace

HUD::HUD() {}

HudHitAction HUD::hitTest(const DebugHudSnapshot &snapshot, int viewportWidth,
                          int viewportHeight, float hudX, float hudY) {
  if (viewportWidth <= 0 || viewportHeight <= 0) {
    return HudHitAction::None;
  }

  if (snapshot.gameState == GameState::Menu) {
    const HudRect card =
        computeMenuCardRect(snapshot.menuScreen, viewportWidth, viewportHeight);
    if (snapshot.menuScreen == MenuScreen::Main) {
      const HudHitAction actions[4] = {
          HudHitAction::MainPlay, HudHitAction::MainInstructions,
          HudHitAction::MainRecords, HudHitAction::MainExit};
      for (int i = 0; i < 4; ++i) {
        if (mainMenuButtonRect(card, i).contains(hudX, hudY)) {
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
    if (snapshot.menuScreen == MenuScreen::Instructions ||
        snapshot.menuScreen == MenuScreen::Records) {
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      return HudHitAction::None;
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
  const float cardH = 424.0f;
  const float y1 = cy + cardH * 0.5f;

  const float previewW = 216.0f;
  const float previewH = 148.0f;
  const float leftCx = cx - 166.0f;
  const float px0 = leftCx - previewW * 0.5f;
  const float py1 = y1 - 114.0f;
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
  const float cardH = 424.0f;
  const float y1 = cy + cardH * 0.5f;

  const float previewW = 216.0f;
  const float previewH = 148.0f;
  const float rightCx = cx + 166.0f;
  const float px0 = rightCx - previewW * 0.5f;
  const float py1 = y1 - 114.0f;
  const float py0 = py1 - previewH;

  outX = static_cast<int>(px0);
  outY = static_cast<int>(py0);
  outW = static_cast<int>(previewW);
  outH = static_cast<int>(previewH);
}

void HUD::render(const DebugHudSnapshot &snapshot, int viewportWidth,
                 int viewportHeight, HudHitAction hoveredAction) const {
  if (viewportWidth <= 0 || viewportHeight <= 0) {
    return;
  }

  glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT |
               GL_COLOR_BUFFER_BIT | GL_LINE_BIT);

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

  if (snapshot.gameState == GameState::Menu) {
    drawMenuScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
  } else if (snapshot.gameState == GameState::IntroCutscene) {
    drawIntroCutsceneOverlay(snapshot, viewportWidth, viewportHeight);
  } else {
    const bool cleanCaptureCutscene =
        snapshot.gameOverCaptureCutsceneActive &&
        (snapshot.gameState == GameState::GameOver ||
         snapshot.gameState == GameState::Victory);
    if (!cleanCaptureCutscene) {
      if (snapshot.gameMode == GameMode::Rescue) {
        drawRescueGameplayOverlay(snapshot, viewportWidth, viewportHeight);
      } else {
        drawEscapeGameplayOverlay(snapshot, viewportWidth, viewportHeight);
      }
    }

    if (snapshot.gameState == GameState::Paused) {
      drawPauseBanner(viewportWidth, viewportHeight, hoveredAction);
    } else if (snapshot.gameState == GameState::GameOver) {
      drawGameOverScreen(snapshot, viewportWidth, viewportHeight,
                         hoveredAction);
    } else if (snapshot.gameState == GameState::Victory) {
      drawVictoryScreen(snapshot, viewportWidth, viewportHeight, hoveredAction);
    }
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

void HUD::drawMenuScreen(const DebugHudSnapshot &snapshot, int width,
                         int height, HudHitAction hoveredAction) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Fundo escurecido leve mantendo a vizinhanca 3D visivel ao fundo
  drawFilledRect(0.0f, 0.0f, w, h, 0.05f, 0.07f, 0.11f, 0.58f);

  const HudRect card = computeMenuCardRect(snapshot.menuScreen, width, height);
  const float x0 = card.x0;
  const float x1 = card.x1;
  const float y1 = card.y1;
  const float cx = (x0 + x1) * 0.5f;

  drawCozyPanel(card, 16.0f, 0.08f, 0.11f, 0.16f, 0.92f, 0.98f, 0.80f, 0.42f,
                0.78f);

  drawCenteredStrokeTitle(cx, y1 - 44.0f, 24.0f, 2.5f, "PEGA TOT\xC3\x93!", 1.0f,
                          0.88f, 0.46f);

  char line[192];

  if (snapshot.menuScreen == MenuScreen::ModeSelect) {
    drawPillButton(subMenuTopBackRect(card), GLUT_BITMAP_HELVETICA_12,
                   "< Voltar", PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    drawCenteredBoldString(HudRect(x0, y1 - 86.0f, x1, y1 - 62.0f),
                           GLUT_BITMAP_HELVETICA_18, -6.0f, "SELECIONE O MODO",
                           0.45f, 0.94f, 0.98f);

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
          GLUT_BITMAP_HELVETICA_18, -6.0f, titles[i], titleR, titleG, titleB);
      drawCenteredBoldString(
          HudRect(box.x0, box.y1 - 66.0f, box.x1, box.y1 - 46.0f),
          GLUT_BITMAP_HELVETICA_12, -4.0f, roles[i], 0.96f, 0.97f, 0.99f);

      glColor3f(0.84f, 0.90f, 0.96f);
      drawCenteredBitmapString(
          HudRect(box.x0 + 8.0f, box.y1 - 94.0f, box.x1 - 8.0f, box.y1 - 74.0f),
          GLUT_BITMAP_HELVETICA_12, -4.0f, desc1[i]);
      drawCenteredBitmapString(HudRect(box.x0 + 8.0f, box.y1 - 114.0f,
                                       box.x1 - 8.0f, box.y1 - 94.0f),
                               GLUT_BITMAP_HELVETICA_12, -4.0f, desc2[i]);
    }
    return;
  }

  if (snapshot.menuScreen == MenuScreen::DogSelect) {
    drawPillButton(subMenuTopBackRect(card), GLUT_BITMAP_HELVETICA_12,
                   "< Voltar", PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    const bool rescueMode = (snapshot.gameMode == GameMode::Rescue);
    drawCenteredBoldString(HudRect(x0, y1 - 74.0f, x1, y1 - 52.0f),
                           GLUT_BITMAP_HELVETICA_18, -6.0f,
                           "ESCOLHA OS PERSONAGENS",
                           rescueMode ? 0.40f : 0.45f,
                           rescueMode ? 0.96f : 0.94f,
                           rescueMode ? 0.66f : 0.98f);
    glColor3f(0.86f, 0.94f, 0.96f);
    drawCenteredBitmapString(
        HudRect(x0, y1 - 92.0f, x1, y1 - 74.0f), GLUT_BITMAP_HELVETICA_12,
        -4.0f,
        rescueMode
            ? "Modo Resgate: voce controla a tutora para resgatar o cachorro."
            : "Modo Fuga: voce controla o cachorro fugindo da tutora.");

    // Coluna esquerda: Cachorro (vitrine 3D + nome proprio + raca)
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

    drawCenteredBoldString(HudRect(px0, py1 + 2.0f, px1, py1 + 20.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, "CACHORRO",
                           dogFocused ? 1.00f : 0.72f,
                           dogFocused ? 0.88f : 0.78f,
                           dogFocused ? 0.44f : 0.86f);
    drawRoundedRect(px0, py0, px1, py1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(px0, py0, px1, py1, 12.0f,
                           dogFocused ? 0.98f : 0.50f,
                           dogFocused ? 0.82f : 0.60f,
                           dogFocused ? 0.42f : 0.72f,
                           dogFocused ? 0.96f : 0.55f,
                           dogFocused ? 2.0f : 1.2f);

    if (snapshot.selectableDogCount > 1) {
      drawPillButton(dogSelectPrevRect(width, height), GLUT_BITMAP_HELVETICA_18,
                     "<", PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::DogPrev);
      drawPillButton(dogSelectNextRect(width, height), GLUT_BITMAP_HELVETICA_18,
                     ">", PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::DogNext);
    }

    const char *dogName = (snapshot.selectedDogName[0] != '\0')
                              ? snapshot.selectedDogName
                              : "Bela";
    const char *dogBreed = (snapshot.selectedDogBreedName[0] != '\0')
                               ? snapshot.selectedDogBreedName
                               : "Poodle";
    const int dogCount =
        (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount : 1;
    const int dogIndex = (snapshot.selectedDogIndex >= 0 &&
                          snapshot.selectedDogIndex < dogCount)
                             ? (snapshot.selectedDogIndex + 1)
                             : 1;

    drawCenteredBoldString(
        HudRect(leftCx - 150.0f, py0 - 26.0f, leftCx + 150.0f, py0 - 4.0f),
        GLUT_BITMAP_HELVETICA_18, -6.0f, dogName, 1.0f, 0.90f, 0.50f);

    std::snprintf(line, sizeof(line), "%s  (%d / %d)", dogBreed, dogIndex,
                  dogCount);
    glColor3f(0.45f, 0.94f, 0.98f);
    drawCenteredBitmapString(
        HudRect(leftCx - 150.0f, py0 - 44.0f, leftCx + 150.0f, py0 - 26.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f, line);

    glColor3f(0.86f, 0.92f, 0.97f);
    float dogDescY = py0 - 58.0f;
    drawWrappedBitmapString(leftCx - 138.0f, dogDescY, 276.0f, 15.0f,
                            GLUT_BITMAP_HELVETICA_12,
                            snapshot.selectedDogDescription, 0.0f);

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

    drawCenteredBoldString(HudRect(ox0, oy1 + 2.0f, ox1, oy1 + 20.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, "TUTORA",
                           ownerFocused ? 0.42f : 0.72f,
                           ownerFocused ? 0.96f : 0.78f,
                           ownerFocused ? 0.68f : 0.86f);
    drawRoundedRect(ox0, oy0, ox1, oy1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(ox0, oy0, ox1, oy1, 12.0f,
                           ownerFocused ? 0.40f : 0.50f,
                           ownerFocused ? 0.96f : 0.60f,
                           ownerFocused ? 0.66f : 0.72f,
                           ownerFocused ? 0.96f : 0.55f,
                           ownerFocused ? 2.0f : 1.2f);

    if (snapshot.selectableOwnerCount > 1) {
      drawPillButton(ownerSelectPrevRect(width, height),
                     GLUT_BITMAP_HELVETICA_18, "<", PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::OwnerPrev, true);
      drawPillButton(ownerSelectNextRect(width, height),
                     GLUT_BITMAP_HELVETICA_18, ">", PillVariant::Ghost, false,
                     hoveredAction == HudHitAction::OwnerNext, true);
    }

    const char *ownerName = (snapshot.selectedOwnerName[0] != '\0')
                                ? snapshot.selectedOwnerName
                                : "Clara";
    const char *ownerStyle = (snapshot.selectedOwnerStyle[0] != '\0')
                                 ? snapshot.selectedOwnerStyle
                                 : "Sueter Coral";
    const int ownerCount =
        (snapshot.selectableOwnerCount > 0) ? snapshot.selectableOwnerCount : 1;
    const int ownerIndex = (snapshot.selectedOwnerIndex >= 0 &&
                            snapshot.selectedOwnerIndex < ownerCount)
                               ? (snapshot.selectedOwnerIndex + 1)
                               : 1;

    drawCenteredBoldString(
        HudRect(rightCx - 150.0f, oy0 - 26.0f, rightCx + 150.0f, oy0 - 4.0f),
        GLUT_BITMAP_HELVETICA_18, -6.0f, ownerName, 0.42f, 0.98f, 0.68f);

    std::snprintf(line, sizeof(line), "%s  (%d / %d)", ownerStyle, ownerIndex,
                  ownerCount);
    glColor3f(0.98f, 0.86f, 0.48f);
    drawCenteredBitmapString(
        HudRect(rightCx - 150.0f, oy0 - 44.0f, rightCx + 150.0f, oy0 - 26.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f, line);

    glColor3f(0.86f, 0.92f, 0.97f);
    float ownerDescY = oy0 - 58.0f;
    drawWrappedBitmapString(rightCx - 138.0f, ownerDescY, 276.0f, 15.0f,
                            GLUT_BITMAP_HELVETICA_12,
                            snapshot.selectedOwnerDescription, 0.0f);

    drawPillButton(dogSelectConfirmRect(card), GLUT_BITMAP_HELVETICA_18,
                   "INICIAR", PillVariant::Primary, true,
                   hoveredAction == HudHitAction::DogConfirm, rescueMode);
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Instructions) {
    drawPillButton(subMenuTopBackRect(card), GLUT_BITMAP_HELVETICA_12,
                   "< Voltar", PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    drawCenteredBoldString(HudRect(x0, y1 - 80.0f, x1, y1 - 58.0f),
                           GLUT_BITMAP_HELVETICA_18, -6.0f, "INSTRUCOES", 0.45f,
                           0.94f, 0.98f);

    float iy = y1 - 98.0f;
    const float ix = x0 + 28.0f;
    const float maxW = (x1 - x0) - 56.0f;
    const float step = 17.5f;

    drawBoldBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12,
                         "CONTROLES COMUNS (AMBOS OS MODOS):", 0.42f, 0.92f,
                         0.98f);
    iy -= step;
    glColor3f(0.94f, 0.96f, 0.98f);
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- [A/D] ou [Esq/Dir]: trocar entre as 3 faixas | [W/Cima/Espaco]: "
        "saltar | [S/Baixo]: agachar/deslizar ou queda rapida.");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- [Mouse]: navegar/clicar nos menus | Em partida: Clique Esq = [E] "
        "(Travessura/Petisco) e Clique Dir = [F] (Capturar).");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- [C]: alternar camera (3a Pessoa / Lateral / Longe-Alta) | [P/ESC]: "
        "pausar | [R]: reiniciar | [F3/F4/F5]: depuracao.");
    iy -= 6.0f;

    drawBoldBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12,
                         "RAMPAS, PLATAFORMAS, TRAMPOLINS E MUROS:", 0.98f,
                         0.88f, 0.42f);
    iy -= step;
    glColor3f(0.94f, 0.96f, 0.98f);
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Rampas sobem automaticamente ate tetos de caminhoes, vans e "
        "plataformas; trampolins azuis lancam voce sobre muros altos.");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Em saltos impulsionados, voce pode mudar de faixa, coletar itens "
        "no ar, pousar em caminhoes ou usar [S] (fast-fall).");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Colidir de frente em obstaculos altos/veiculos/muros gera Game "
        "Over; raspao lateral aplica apenas tropeco leve.");
    iy -= 6.0f;

    drawBoldBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12,
                         "MODO FUGA (Voce = Cachorro | IA = Tutora):", 1.0f,
                         0.84f, 0.36f);
    iy -= step;
    glColor3f(0.94f, 0.96f, 0.98f);
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Colete biscoitos para pontos e energia; com 100%, ative [E] ou "
        "Clique Esq (Modo Travessura: +30% vel por 4s).");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Derrota: colisao grave, 2o tropeco leve em 5s ou captura pela "
        "tutora (mesma faixa e altura).");
    iy -= 6.0f;

    drawBoldBitmapString(ix, iy, GLUT_BITMAP_HELVETICA_12,
                         "MODO RESGATE (Voce = Tutora | IA = Cachorro):", 0.38f,
                         0.96f, 0.62f);
    iy -= step;
    glColor3f(0.94f, 0.96f, 0.98f);
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Colete petiscos (ate 5). Use [E] ou Clique Esq a <= 20m para "
        "atrair (-35% vel por 2s, inclusive sobre plataformas).");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Quando surgir 'F OU CLIQUE DIR PARA CAPTURAR!', use [F] ou "
        "Clique Dir alinhada e sem obstaculo no caminho.");
    drawWrappedBitmapString(
        ix, iy, maxW, step, GLUT_BITMAP_HELVETICA_12,
        "- Derrota: colisao grave, 2o tropeco leve em 5s ou cachorro escapar "
        "alem de 40m.");
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Records) {
    drawPillButton(subMenuTopBackRect(card), GLUT_BITMAP_HELVETICA_12,
                   "< Voltar", PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    drawCenteredBoldString(HudRect(x0, y1 - 84.0f, x1, y1 - 60.0f),
                           GLUT_BITMAP_HELVETICA_18, -6.0f, "RECORDES PESSOAIS",
                           0.45f, 0.94f, 0.98f);

    // Card Modo Fuga
    drawRoundedRect(x0 + 32.0f, y1 - 154.0f, x1 - 32.0f, y1 - 94.0f, 12.0f,
                    0.14f, 0.18f, 0.26f, 0.90f);
    drawRoundedRectOutline(x0 + 32.0f, y1 - 154.0f, x1 - 32.0f, y1 - 94.0f,
                           12.0f, 0.98f, 0.80f, 0.36f, 0.78f, 1.4f);
    drawBoldBitmapString(x0 + 48.0f, y1 - 116.0f, GLUT_BITMAP_HELVETICA_12,
                         "MODO FUGA (Maior Pontuacao)", 1.0f, 0.86f, 0.44f);
    std::snprintf(line, sizeof(line), "%d pontos", snapshot.highScore);
    drawBoldBitmapString(x0 + 48.0f, y1 - 140.0f, GLUT_BITMAP_HELVETICA_18,
                         line, 0.96f, 0.98f, 1.0f);

    // Card Modo Resgate
    drawRoundedRect(x0 + 32.0f, y1 - 228.0f, x1 - 32.0f, y1 - 168.0f, 12.0f,
                    0.14f, 0.18f, 0.26f, 0.90f);
    drawRoundedRectOutline(x0 + 32.0f, y1 - 228.0f, x1 - 32.0f, y1 - 168.0f,
                           12.0f, 0.36f, 0.94f, 0.62f, 0.78f, 1.4f);
    drawBoldBitmapString(x0 + 48.0f, y1 - 190.0f, GLUT_BITMAP_HELVETICA_12,
                         "MODO RESGATE (Menor Tempo ate a Captura)", 0.40f,
                         0.96f, 0.64f);
    if (snapshot.hasRescueRecord) {
      std::snprintf(line, sizeof(line), "%.2f segundos",
                    static_cast<double>(snapshot.rescueBestTime));
    } else {
      std::snprintf(line, sizeof(line), "Sem recorde registrado ainda");
    }
    drawBoldBitmapString(x0 + 48.0f, y1 - 214.0f, GLUT_BITMAP_HELVETICA_18,
                         line, 0.96f, 0.98f, 1.0f);
    return;
  }

  // MenuScreen::Main (1 protagonista JOGAR + barra horizontal de 3 acoes)
  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Fuga: %d pts  |  Resgate: %.2fs",
                  snapshot.highScore,
                  static_cast<double>(snapshot.rescueBestTime));
  } else {
    std::snprintf(line, sizeof(line), "Recorde Fuga: %d pts  |  Resgate: --",
                  snapshot.highScore);
  }
  glColor3f(0.98f, 0.84f, 0.46f);
  drawCenteredBitmapString(HudRect(x0, y1 - 80.0f, x1, y1 - 60.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line);

  drawPillButton(mainMenuButtonRect(card, 0), GLUT_BITMAP_HELVETICA_18, "JOGAR",
                 PillVariant::Primary, snapshot.menuSelectedOption == 0,
                 hoveredAction == HudHitAction::MainPlay);

  const char *secondaryLabels[3] = {"Instrucoes", "Recordes", "Sair"};
  const HudHitAction secondaryActions[3] = {HudHitAction::MainInstructions,
                                            HudHitAction::MainRecords,
                                            HudHitAction::MainExit};
  for (int i = 0; i < 3; ++i) {
    drawPillButton(mainMenuButtonRect(card, i + 1), GLUT_BITMAP_HELVETICA_12,
                   secondaryLabels[i], PillVariant::Ghost,
                   snapshot.menuSelectedOption == (i + 1),
                   hoveredAction == secondaryActions[i]);
  }
}

void HUD::drawEscapeGameplayOverlay(const DebugHudSnapshot &snapshot, int width,
                                    int height) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  char line[160];

  // 1. Cartao cozy de pontuacao, distancia e biscoitos (topo esquerdo)
  const float leftX = 16.0f;
  const float leftW = 248.0f;
  const float leftH = 98.0f;
  const float leftTop = h - 14.0f;
  const float leftBottom = leftTop - leftH;

  drawCozyPanel(HudRect(leftX, leftBottom, leftX + leftW, leftTop), 14.0f,
                0.13f, 0.14f, 0.19f, 0.80f, 0.98f, 0.82f, 0.44f, 0.90f);

  // Destaque da pontuacao com icone de estrela dourada
  drawDisc2D(leftX + 24.0f, leftTop - 22.0f, 12.5f, 0.98f, 0.78f, 0.28f, 0.24f);
  drawStarIcon2D(leftX + 24.0f, leftTop - 22.0f, 9.0f, 1.0f, 0.86f, 0.34f);

  std::snprintf(line, sizeof(line), "%d pts", snapshot.score);
  drawBoldBitmapString(leftX + 44.0f, leftTop - 28.0f, GLUT_BITMAP_HELVETICA_18,
                       line, 1.0f, 0.93f, 0.62f);

  std::snprintf(line, sizeof(line), "Recorde: %d  |  %.0f m", snapshot.highScore,
                static_cast<double>(snapshot.distanceTraveled));
  glColor3f(0.88f, 0.92f, 0.96f);
  drawBitmapString(leftX + 14.0f, leftTop - 52.0f, GLUT_BITMAP_HELVETICA_12, line);

  // Pilula compacta de biscoitos com icone de ossinho dourado
  const float pillY0 = leftBottom + 10.0f;
  const float pillY1 = pillY0 + 24.0f;
  drawRoundedRect(leftX + 12.0f, pillY0, leftX + leftW - 12.0f, pillY1, 12.0f,
                  0.22f, 0.19f, 0.15f, 0.88f);
  drawRoundedRectOutline(leftX + 12.0f, pillY0, leftX + leftW - 12.0f, pillY1,
                         12.0f, 0.96f, 0.78f, 0.34f, 0.72f, 1.2f);
  drawBoneIcon2D(leftX + 32.0f, 0.5f * (pillY0 + pillY1), 0.92f, 0.98f, 0.80f,
                 0.30f);
  std::snprintf(line, sizeof(line), "Biscoitos: %d", snapshot.biscuitsCollected);
  drawBoldBitmapString(leftX + 52.0f, pillY0 + 7.0f, GLUT_BITMAP_HELVETICA_12,
                       line, 1.0f, 0.90f, 0.56f, false);

  if (snapshot.verticalDebugCourseEnabled ||
      snapshot.trampolineDebugCourseEnabled) {
    const float badgeTop = leftBottom - 8.0f;
    const float badgeBottom = badgeTop - 24.0f;
    if (snapshot.trampolineDebugCourseEnabled) {
      drawCozyPanel(HudRect(leftX, badgeBottom, leftX + leftW, badgeTop), 10.0f,
                    0.14f, 0.24f, 0.12f, 0.90f, 0.78f, 0.98f, 0.28f, 0.96f);
      glColor3f(0.88f, 1.0f, 0.44f);
      drawBitmapString(leftX + 12.0f, badgeBottom + 7.0f,
                       GLUT_BITMAP_HELVETICA_12,
                       "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawCozyPanel(HudRect(leftX, badgeBottom, leftX + leftW, badgeTop), 10.0f,
                    0.09f, 0.23f, 0.30f, 0.90f, 0.30f, 0.94f, 0.98f, 0.95f);
      glColor3f(0.46f, 0.98f, 1.0f);
      drawBitmapString(leftX + 12.0f, badgeBottom + 7.0f,
                       GLUT_BITMAP_HELVETICA_12,
                       "[F4] PISTA VERTICAL DEBUG");
    }
  }

  // 2. Pilula compacta do Modo Travessura (topo central - libera espaco para saltos altos!)
  const float barPanelW = 296.0f;
  const float barPanelH = 52.0f;
  const float barPanelX = (w - barPanelW) * 0.5f;
  const float barPanelTop = h - 14.0f;
  const float barPanelBottom = barPanelTop - barPanelH;

  float borderR = 0.84f, borderG = 0.80f, borderB = 0.74f;
  if (snapshot.mischiefActive) {
    borderR = 0.24f; borderG = 0.94f; borderB = 0.94f;
  } else if (snapshot.mischiefReady) {
    borderR = 1.0f; borderG = 0.84f; borderB = 0.24f;
  }
  drawCozyPanel(HudRect(barPanelX, barPanelBottom, barPanelX + barPanelW, barPanelTop),
                16.0f, 0.13f, 0.14f, 0.19f, 0.80f, borderR, borderG, borderB, 0.92f);

  const float iconX = barPanelX + 20.0f;
  const float iconY = barPanelTop - 16.0f;
  if (snapshot.mischiefActive) {
    drawBoltIcon2D(iconX, iconY, 0.85f, 0.30f, 0.98f, 0.96f);
    std::snprintf(line, sizeof(line), "TRAVESSURA ATIVA! (%.1fs)",
                  static_cast<double>(snapshot.mischiefTimeRemaining));
    drawBoldBitmapString(barPanelX + 34.0f, barPanelTop - 20.0f,
                         GLUT_BITMAP_HELVETICA_12, line, 0.34f, 0.98f, 0.96f);
  } else if (snapshot.mischiefReady) {
    drawBoltIcon2D(iconX, iconY, 0.88f, 1.0f, 0.86f, 0.24f);
    std::snprintf(line, sizeof(line), "TRAVESSURA PRONTA - [E / Clique]!");
    drawBoldBitmapString(barPanelX + 34.0f, barPanelTop - 20.0f,
                         GLUT_BITMAP_HELVETICA_12, line, 1.0f, 0.90f, 0.34f);
  } else {
    drawBoltIcon2D(iconX, iconY, 0.80f, 0.96f, 0.72f, 0.28f);
    std::snprintf(line, sizeof(line), "Modo Travessura: %.0f / %.0f",
                  static_cast<double>(snapshot.energy),
                  static_cast<double>(snapshot.maxEnergy));
    glColor3f(0.95f, 0.94f, 0.90f);
    drawBitmapString(barPanelX + 34.0f, barPanelTop - 20.0f,
                     GLUT_BITMAP_HELVETICA_12, line);
  }

  float fillRatio = 0.0f;
  if (snapshot.mischiefActive) {
    fillRatio = clamp(
        snapshot.mischiefTimeRemaining / config::kMischiefDuration, 0.0f, 1.0f);
  } else if (snapshot.maxEnergy > kEpsilon) {
    fillRatio = clamp(snapshot.energy / snapshot.maxEnergy, 0.0f, 1.0f);
  }

  float fillR = 0.94f, fillG = 0.64f, fillB = 0.24f;
  if (snapshot.mischiefActive) {
    fillR = 0.20f; fillG = 0.88f; fillB = 0.92f;
  } else if (snapshot.mischiefReady) {
    fillR = 0.98f; fillG = 0.80f; fillB = 0.20f;
  }
  drawCozyProgressBar(barPanelX + 14.0f, barPanelBottom + 9.0f,
                      barPanelX + barPanelW - 14.0f, barPanelBottom + 23.0f,
                      fillRatio, fillR, fillG, fillB, borderR, borderG, borderB);

  // 3. Feedback arredondado de tropeco ou recuperacao
  if (snapshot.playerRecovering) {
    const float alertW = 248.0f;
    const float alertX = (w - alertW) * 0.5f;
    const float alertTop = barPanelBottom - 8.0f;
    const float alertBottom = alertTop - 24.0f;
    drawCozyPanel(HudRect(alertX, alertBottom, alertX + alertW, alertTop),
                  12.0f, 0.64f, 0.19f, 0.16f, 0.90f, 1.0f, 0.68f, 0.56f, 0.92f);
    std::snprintf(line, sizeof(line), "TROPECO! -40%% vel (%.1fs)",
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    drawCenteredBoldString(HudRect(alertX, alertBottom, alertX + alertW, alertTop),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 1.0f, 0.95f,
                           0.90f, false);
  } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
    const float toastW = 244.0f;
    const float toastX = (w - toastW) * 0.5f;
    const float toastTop = barPanelBottom - 8.0f;
    const float toastBottom = toastTop - 24.0f;
    drawCozyPanel(HudRect(toastX, toastBottom, toastX + toastW, toastTop),
                  12.0f, 0.15f, 0.50f, 0.30f, 0.90f, 0.64f, 0.98f, 0.74f, 0.92f);
    drawCenteredBoldString(HudRect(toastX, toastBottom, toastX + toastW, toastTop),
                           GLUT_BITMAP_HELVETICA_12, -4.0f,
                           "RECUPERADO! Tolerancia restaurada", 0.94f, 1.0f,
                           0.95f, false);
  }

  // 4. Indicador cozy de vulnerabilidade e proximidade da tutora
  drawVulnerabilityAndPursuitWidget(snapshot, width, height);
}

void HUD::drawRescueGameplayOverlay(const DebugHudSnapshot &snapshot, int width,
                                    int height) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  char line[160];

  // 1. Cartao cozy de tempo, distancia e recorde (topo esquerdo)
  const float leftX = 16.0f;
  const float leftW = 252.0f;
  const float leftH = 98.0f;
  const float leftTop = h - 14.0f;
  const float leftBottom = leftTop - leftH;

  drawCozyPanel(HudRect(leftX, leftBottom, leftX + leftW, leftTop), 14.0f,
                0.11f, 0.16f, 0.18f, 0.82f, 0.42f, 0.92f, 0.68f, 0.90f);

  drawClockIcon2D(leftX + 24.0f, leftTop - 22.0f, 9.5f, 0.48f, 0.98f, 0.72f);
  std::snprintf(line, sizeof(line), "%.1fs",
                static_cast<double>(snapshot.matchElapsedTime));
  drawBoldBitmapString(leftX + 42.0f, leftTop - 28.0f, GLUT_BITMAP_HELVETICA_18,
                       line, 0.56f, 0.98f, 0.76f);

  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Recorde: %.2fs  |  %.0f m",
                  static_cast<double>(snapshot.rescueBestTime),
                  static_cast<double>(snapshot.distanceTraveled));
  } else {
    std::snprintf(line, sizeof(line), "Recorde: --  |  %.0f m",
                  static_cast<double>(snapshot.distanceTraveled));
  }
  glColor3f(0.88f, 0.93f, 0.96f);
  drawBitmapString(leftX + 14.0f, leftTop - 52.0f, GLUT_BITMAP_HELVETICA_12, line);

  const float pillY0 = leftBottom + 10.0f;
  const float pillY1 = pillY0 + 24.0f;
  drawRoundedRect(leftX + 12.0f, pillY0, leftX + leftW - 12.0f, pillY1, 12.0f,
                  0.17f, 0.21f, 0.22f, 0.88f);
  drawBoneIcon2D(leftX + 30.0f, 0.5f * (pillY0 + pillY1), 0.85f, 0.98f, 0.82f,
                 0.32f);
  std::snprintf(line, sizeof(line), "Coletados: %d (usados: %d)",
                snapshot.treatsCollectedTotal, snapshot.treatsUsedTotal);
  glColor3f(0.98f, 0.88f, 0.56f);
  drawBitmapString(leftX + 48.0f, pillY0 + 7.0f, GLUT_BITMAP_HELVETICA_12, line);

  if (snapshot.verticalDebugCourseEnabled ||
      snapshot.trampolineDebugCourseEnabled) {
    const float badgeTop = leftBottom - 8.0f;
    const float badgeBottom = badgeTop - 24.0f;
    if (snapshot.trampolineDebugCourseEnabled) {
      drawCozyPanel(HudRect(leftX, badgeBottom, leftX + leftW, badgeTop), 10.0f,
                    0.14f, 0.24f, 0.12f, 0.90f, 0.78f, 0.98f, 0.28f, 0.96f);
      glColor3f(0.88f, 1.0f, 0.44f);
      drawBitmapString(leftX + 12.0f, badgeBottom + 7.0f,
                       GLUT_BITMAP_HELVETICA_12,
                       "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawCozyPanel(HudRect(leftX, badgeBottom, leftX + leftW, badgeTop), 10.0f,
                    0.09f, 0.23f, 0.30f, 0.90f, 0.30f, 0.94f, 0.98f, 0.95f);
      glColor3f(0.46f, 0.98f, 1.0f);
      drawBitmapString(leftX + 12.0f, badgeBottom + 7.0f,
                       GLUT_BITMAP_HELVETICA_12,
                       "[F4] PISTA VERTICAL DEBUG");
    }
  }

  // 2. Cartao central cozy de inventario de petiscos, cooldown e atracao
  const float midW = 326.0f;
  const float midH = 74.0f;
  const float midX = (w - midW) * 0.5f;
  const float midTop = h - 14.0f;
  const float midBottom = midTop - midH;

  float midBr = 0.80f, midBg = 0.82f, midBb = 0.80f;
  if (snapshot.dogAttracted) {
    midBr = 1.0f; midBg = 0.86f; midBb = 0.28f;
  } else if (snapshot.treatInventory > 0 &&
             snapshot.treatCooldownRemaining <= 0.0f &&
             snapshot.dogWithinTreatRange) {
    midBr = 0.36f; midBg = 0.95f; midBb = 0.64f;
  }
  drawCozyPanel(HudRect(midX, midBottom, midX + midW, midTop), 16.0f, 0.12f,
                0.15f, 0.19f, 0.82f, midBr, midBg, midBb, 0.92f);

  if (snapshot.dogAttracted) {
    std::snprintf(line, sizeof(line), "ATRAIDO! -35%% vel (%.1fs)",
                  static_cast<double>(snapshot.dogAiAttractedTimer));
    drawCenteredBoldString(HudRect(midX, midTop - 24.0f, midX + midW, midTop - 4.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 1.0f, 0.88f,
                           0.32f, false);
  } else if (snapshot.treatCooldownRemaining > 0.0f) {
    std::snprintf(line, sizeof(line), "Petiscos %d/%d  |  Recarga: %.1fs",
                  snapshot.treatInventory, snapshot.treatMaxInventory,
                  static_cast<double>(snapshot.treatCooldownRemaining));
    drawCenteredBoldString(HudRect(midX, midTop - 24.0f, midX + midW, midTop - 4.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 0.98f, 0.78f,
                           0.46f, false);
  } else if (snapshot.treatInventory > 0 && snapshot.dogWithinTreatRange) {
    std::snprintf(line, sizeof(line), "Petiscos %d/%d - [E / Clique] ATRAIR!",
                  snapshot.treatInventory, snapshot.treatMaxInventory);
    drawCenteredBoldString(HudRect(midX, midTop - 24.0f, midX + midW, midTop - 4.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 0.46f, 0.98f,
                           0.70f, false);
  } else if (snapshot.treatInventory > 0) {
    std::snprintf(line, sizeof(line), "Petiscos %d/%d (Aproxime-se <= 20m)",
                  snapshot.treatInventory, snapshot.treatMaxInventory);
    drawCenteredBoldString(HudRect(midX, midTop - 24.0f, midX + midW, midTop - 4.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 0.94f, 0.86f,
                           0.66f, false);
  } else {
    std::snprintf(line, sizeof(line), "Petiscos 0/%d (Colete ossinhos na pista)",
                  snapshot.treatMaxInventory);
    drawCenteredBoldString(HudRect(midX, midTop - 24.0f, midX + midW, midTop - 4.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 0.90f, 0.93f,
                           0.96f, false);
  }

  // 5 slots arredondados com icone de ossinho
  const float slotStartX = midX + 18.0f;
  const float slotW = 50.0f;
  const float slotGap = 10.0f;
  const float slotY0 = midBottom + 24.0f;
  const float slotY1 = slotY0 + 18.0f;
  for (int i = 0; i < snapshot.treatMaxInventory; ++i) {
    const float sx0 = slotStartX + static_cast<float>(i) * (slotW + slotGap);
    const float sx1 = sx0 + slotW;
    const bool filled = (i < snapshot.treatInventory);
    drawRoundedRect(sx0, slotY0, sx1, slotY1, 9.0f,
                    filled ? 0.34f : 0.16f, filled ? 0.27f : 0.19f,
                    filled ? 0.14f : 0.24f, 0.94f);
    drawRoundedRectOutline(sx0, slotY0, sx1, slotY1, 9.0f,
                           filled ? 0.98f : 0.56f, filled ? 0.80f : 0.62f,
                           filled ? 0.30f : 0.70f, filled ? 0.92f : 0.55f, 1.2f);
    drawBoneIcon2D(0.5f * (sx0 + sx1), 0.5f * (slotY0 + slotY1), 0.78f,
                   filled ? 0.98f : 0.38f, filled ? 0.82f : 0.42f,
                   filled ? 0.30f : 0.48f, filled ? 1.0f : 0.65f);
  }

  // Indicador compacto de alcance (<= 20m)
  if (snapshot.dogWithinTreatRange) {
    drawCenteredBoldString(HudRect(midX, midBottom + 4.0f, midX + midW, midBottom + 20.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f,
                           "No alcance do petisco (<= 20m)", 0.50f, 0.96f,
                           0.70f, false);
  } else {
    drawCenteredBoldString(HudRect(midX, midBottom + 4.0f, midX + midW, midBottom + 20.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f,
                           "Fora de alcance (> 20m)", 0.98f, 0.66f,
                           0.46f, false);
  }

  // 3. Banner cozy de CAPTURA DISPONIVEL / feedback
  float bannerTop = midBottom - 8.0f;
  if (snapshot.canCaptureDog && snapshot.gameState == GameState::Playing) {
    const float capW = 396.0f;
    const float capX = (w - capW) * 0.5f;
    const float capBottom = bannerTop - 34.0f;
    drawCozyPanel(HudRect(capX, capBottom, capX + capW, bannerTop), 16.0f,
                  0.14f, 0.64f, 0.34f, 0.95f, 0.88f, 1.0f, 0.76f, 1.0f);
    drawCenteredBoldString(HudRect(capX, capBottom, capX + capW, bannerTop),
                           GLUT_BITMAP_HELVETICA_18, -6.0f,
                           "F OU CLIQUE DIR PARA CAPTURAR!", 1.0f, 0.98f,
                           0.86f);
    bannerTop = capBottom - 6.0f;
  }

  if (snapshot.playerRecovering) {
    const float alertW = 260.0f;
    const float alertX = (w - alertW) * 0.5f;
    const float alertBottom = bannerTop - 24.0f;
    drawCozyPanel(HudRect(alertX, alertBottom, alertX + alertW, bannerTop),
                  12.0f, 0.64f, 0.19f, 0.16f, 0.90f, 1.0f, 0.68f, 0.56f, 0.92f);
    std::snprintf(line, sizeof(line), "TROPECO! -40%% vel (%.1fs)",
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    drawCenteredBoldString(HudRect(alertX, alertBottom, alertX + alertW, bannerTop),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line, 1.0f, 0.95f,
                           0.90f, false);
    bannerTop = alertBottom - 6.0f;
  } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
    const float toastW = 248.0f;
    const float toastX = (w - toastW) * 0.5f;
    const float toastBottom = bannerTop - 24.0f;
    drawCozyPanel(HudRect(toastX, toastBottom, toastX + toastW, bannerTop),
                  12.0f, 0.15f, 0.50f, 0.30f, 0.90f, 0.64f, 0.98f, 0.74f, 0.92f);
    drawCenteredBoldString(HudRect(toastX, toastBottom, toastX + toastW, bannerTop),
                           GLUT_BITMAP_HELVETICA_12, -4.0f,
                           "RECUPERADO! Tolerancia restaurada", 0.94f, 1.0f,
                           0.95f, false);
    bannerTop = toastBottom - 6.0f;
  }

  if (snapshot.rescueFeedbackTimer > 0.0f &&
      snapshot.rescueFeedbackMessage[0] != '\0') {
    const float msgW = 340.0f;
    const float msgX = (w - msgW) * 0.5f;
    const float msgBottom = bannerTop - 24.0f;
    drawCozyPanel(HudRect(msgX, msgBottom, msgX + msgW, bannerTop), 12.0f,
                  0.13f, 0.16f, 0.22f, 0.88f, 0.96f, 0.82f, 0.38f, 0.88f);
    drawCenteredBoldString(HudRect(msgX, msgBottom, msgX + msgW, bannerTop),
                           GLUT_BITMAP_HELVETICA_12, -4.0f,
                           snapshot.rescueFeedbackMessage, 1.0f, 0.94f, 0.72f,
                           false);
  }

  // 4. Indicador cozy de vulnerabilidade e distancia do cachorro
  drawVulnerabilityAndPursuitWidget(snapshot, width, height);
}

void HUD::drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot &snapshot,
                                            int width, int height) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  const float panelW = 264.0f;
  const float panelH = 104.0f;
  const float x0 = w - panelW - 16.0f;
  const float top = h - 14.0f;
  const float y0 = top - panelH;

  const bool danger = (snapshot.gameMode == GameMode::Rescue)
                          ? snapshot.dogEscapeDanger
                          : snapshot.ownerDangerClose;

  float br = 0.60f, bg = 0.86f, bb = 0.70f;
  if (danger || snapshot.playerVulnerable) {
    br = 0.98f; bg = 0.40f; bb = 0.28f;
  }
  drawCozyPanel(HudRect(x0, y0, x0 + panelW, top), 14.0f, 0.13f, 0.14f, 0.19f,
                0.80f, br, bg, bb, 0.90f);

  // Dois medalhoes circulares com icones de pata (tolerancia 2/2 vs 1/2)
  drawDisc2D(x0 + 26.0f, top - 24.0f, 13.0f, 0.96f, 0.58f, 0.44f, 0.20f);
  drawPawIcon(x0 + 26.0f, top - 24.0f, 8.8f, true);

  const bool secondActive = !snapshot.playerVulnerable;
  drawDisc2D(x0 + 56.0f, top - 24.0f, 13.0f,
             secondActive ? 0.96f : 0.34f, secondActive ? 0.58f : 0.36f,
             secondActive ? 0.44f : 0.42f, secondActive ? 0.20f : 0.18f);
  drawPawIcon(x0 + 56.0f, top - 24.0f, 8.8f, secondActive);

  char line[128];
  if (snapshot.playerVulnerable) {
    std::snprintf(line, sizeof(line), "VULNERAVEL %.1fs",
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining));
    drawBoldBitmapString(x0 + 78.0f, top - 28.0f, GLUT_BITMAP_HELVETICA_12,
                         line, 1.0f, 0.56f, 0.32f, false);
  } else {
    std::snprintf(line, sizeof(line), "Estavel (2/2)");
    drawBoldBitmapString(x0 + 78.0f, top - 28.0f, GLUT_BITMAP_HELVETICA_12,
                         line, 0.58f, 0.96f, 0.70f, false);
  }

  // Barra arredondada da janela de tolerancia / vulnerabilidade
  const float vBarX0 = x0 + 14.0f;
  const float vBarX1 = x0 + panelW - 14.0f;
  const float vBarY0 = top - 52.0f;
  const float vBarY1 = top - 42.0f;
  if (snapshot.playerVulnerable) {
    const float ratio = clamp(snapshot.vulnerabilityTimeRemaining /
                                  config::kVulnerabilityDuration,
                              0.0f, 1.0f);
    drawCozyProgressBar(vBarX0, vBarY0, vBarX1, vBarY1, ratio, 0.96f, 0.36f,
                        0.22f, 0.98f, 0.56f, 0.44f);
  } else {
    drawCozyProgressBar(vBarX0, vBarY0, vBarX1, vBarY1, 1.0f, 0.32f, 0.80f,
                        0.50f, 0.56f, 0.88f, 0.68f);
  }

  // Indicador compacto de perseguicao adaptado ao modo
  const float clampedDist =
      (snapshot.chaseDistance > 0.0f) ? snapshot.chaseDistance : 0.0f;
  const float pBarY0 = y0 + 10.0f;
  const float pBarY1 = y0 + 20.0f;

  if (snapshot.gameMode == GameMode::Rescue) {
    if (snapshot.dogEscapeDanger) {
      std::snprintf(line, sizeof(line), "FUGA IMINENTE! %.1f/%.0fm",
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      drawBoldBitmapString(x0 + 14.0f, y0 + 27.0f, GLUT_BITMAP_HELVETICA_12,
                           line, 1.0f, 0.38f, 0.30f, false);
    } else {
      std::snprintf(line, sizeof(line), "Distancia: %.1f m (max %.0fm)",
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      glColor3f(0.95f, 0.91f, 0.78f);
      drawBitmapString(x0 + 14.0f, y0 + 27.0f, GLUT_BITMAP_HELVETICA_12, line);
    }

    const float escapeRatio =
        clamp(clampedDist / snapshot.maxEscapeDistance, 0.04f, 1.0f);
    if (snapshot.dogEscapeDanger) {
      drawCozyProgressBar(vBarX0, pBarY0, vBarX1, pBarY1, escapeRatio, 0.96f,
                          0.26f, 0.22f, 1.0f, 0.50f, 0.42f);
    } else if (clampedDist <= 5.0f) {
      drawCozyProgressBar(vBarX0, pBarY0, vBarX1, pBarY1, escapeRatio, 0.30f,
                          0.90f, 0.54f, 0.64f, 0.94f, 0.74f);
    } else {
      drawCozyProgressBar(vBarX0, pBarY0, vBarX1, pBarY1, escapeRatio, 0.94f,
                          0.72f, 0.32f, 0.92f, 0.82f, 0.56f);
    }
  } else {
    if (snapshot.ownerDangerClose) {
      std::snprintf(line, sizeof(line), "PERIGO! Tutora a %.1fm!",
                    static_cast<double>(clampedDist));
      drawBoldBitmapString(x0 + 14.0f, y0 + 27.0f, GLUT_BITMAP_HELVETICA_12,
                           line, 1.0f, 0.38f, 0.30f, false);
    } else {
      std::snprintf(line, sizeof(line), "Tutora: %.1f m atras",
                    static_cast<double>(clampedDist));
      glColor3f(0.95f, 0.89f, 0.75f);
      drawBitmapString(x0 + 14.0f, y0 + 27.0f, GLUT_BITMAP_HELVETICA_12, line);
    }

    const float proximity = clamp(1.0f - (clampedDist / 16.0f), 0.06f, 1.0f);
    if (snapshot.ownerDangerClose) {
      drawCozyProgressBar(vBarX0, pBarY0, vBarX1, pBarY1, proximity, 0.96f,
                          0.26f, 0.22f, 1.0f, 0.52f, 0.44f);
    } else {
      drawCozyProgressBar(vBarX0, pBarY0, vBarX1, pBarY1, proximity, 0.94f,
                          0.72f, 0.32f, 0.90f, 0.80f, 0.56f);
    }
  }
}

void HUD::drawDebugPanel(const DebugHudSnapshot &snapshot, int width,
                         int height) const {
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
  std::snprintf(line, sizeof(line), "Pega Toto! | %s | Controle: %s [F3]",
                gameModeName(snapshot.gameMode),
                characterTypeName(snapshot.controlledCharacter));
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  const char *breedLabel = (snapshot.selectedDogName[0] != '\0')
                               ? snapshot.selectedDogName
                               : "Poodle";
  std::snprintf(line, sizeof(line), "Cachorro: %s (%d/%d) | Asset: %s",
                breedLabel, snapshot.selectedDogIndex + 1,
                (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount
                                                  : 1,
                snapshot.selectedDogModelPath);
  glColor3f(0.86f, 0.94f, 0.98f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(
      line, sizeof(line), "Estado: %s | Cam: %s | FPS: %.1f | Dif: %.0f%%",
      gameStateName(snapshot.gameState), cameraModeName(snapshot.cameraMode),
      static_cast<double>(snapshot.fps),
      static_cast<double>(snapshot.difficultyFactor * 100.0f));
  glColor3f(0.95f, 0.97f, 1.0f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(line, sizeof(line),
                  "DogAI FSM: %s | Fx: %d->%d | Vel Dog: %.2f | Vel Tut: %.2f",
                  dogStateName(snapshot.dogAiState), snapshot.dogAiLane,
                  snapshot.dogAiTargetLane,
                  static_cast<double>(snapshot.dogAiSpeed),
                  static_cast<double>(snapshot.playerSpeed));
    glColor3f(1.0f, 0.86f, 0.50f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Dist Long: %.2fm | Dist Lat: %.2fm | CapDisp:%s Bloq:%s",
                  static_cast<double>(snapshot.chaseDistance),
                  static_cast<double>(snapshot.lateralDistance),
                  snapshot.canCaptureDog ? "SIM" : "NAO",
                  snapshot.captureBlockedByObstacle ? "SIM" : "NAO");
    glColor3f(0.86f, 0.98f, 0.82f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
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
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Esc:%.2fs Cd:%.2fs | Atra:%.2fs | RecDog:%.2fs",
                  static_cast<double>(snapshot.dogAiEscapeTimer),
                  static_cast<double>(snapshot.dogAiEscapeCooldown),
                  static_cast<double>(snapshot.dogAiAttractedTimer),
                  static_cast<double>(snapshot.dogAiRecoverTimer));
    glColor3f(0.96f, 0.82f, 0.80f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Petiscos: %d/%d Cd:%.1fs | Vuln:%.2fs Pen:%.2fs",
                  snapshot.treatInventory, snapshot.treatMaxInventory,
                  static_cast<double>(snapshot.treatCooldownRemaining),
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining),
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    glColor3f(0.96f, 0.90f, 0.70f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Tutora(P): X=%.2f Y=%.2f Z=%.2f | Fx:%d->%d Slide:%d",
                  static_cast<double>(snapshot.playerPosition.x),
                  static_cast<double>(snapshot.playerPosition.y),
                  static_cast<double>(snapshot.playerPosition.z),
                  snapshot.playerLane, snapshot.playerTargetLane,
                  snapshot.playerDucking ? 1 : 0);
    glColor3f(0.90f, 0.96f, 1.0f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line), "DogAI Pos: X=%.2f Z=%.2f | Tempo: %.2fs",
                  static_cast<double>(snapshot.dogAiPosition.x),
                  static_cast<double>(snapshot.dogAiPosition.z),
                  static_cast<double>(snapshot.matchElapsedTime));
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;
  } else {
    std::snprintf(
        line, sizeof(line), "OwnerAI FSM: %s | Faixa: %d -> %d | Vel: %.2f m/s",
        ownerStateName(snapshot.ownerState), snapshot.ownerLane,
        snapshot.ownerTargetLane, static_cast<double>(snapshot.ownerSpeed));
    glColor3f(1.0f, 0.86f, 0.50f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line), "Dist Long: %.2f m | Dist Lat: %.2f m",
                  static_cast<double>(snapshot.chaseDistance),
                  static_cast<double>(snapshot.lateralDistance));
    glColor3f(0.95f, 0.92f, 0.80f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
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
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Recover IA: %.2fs | Vulnerab. Dog: %.2fs | Penal: %.2fs",
                  static_cast<double>(snapshot.ownerRecoverTimer),
                  static_cast<double>(snapshot.vulnerabilityTimeRemaining),
                  static_cast<double>(snapshot.penaltyTimeRemaining));
    glColor3f(0.96f, 0.80f, 0.80f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(line, sizeof(line),
                  "Cachorro: X=%.2f Y=%.2f Z=%.2f | Vel: %.2f | Fx:%d->%d",
                  static_cast<double>(snapshot.playerPosition.x),
                  static_cast<double>(snapshot.playerPosition.y),
                  static_cast<double>(snapshot.playerPosition.z),
                  static_cast<double>(snapshot.playerSpeed),
                  snapshot.playerLane, snapshot.playerTargetLane);
    glColor3f(0.90f, 0.96f, 1.0f);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
    ty -= step;

    std::snprintf(
        line, sizeof(line), "Tutora Pos: X=%.2f Z=%.2f | Chao:%d Agach:%d",
        static_cast<double>(snapshot.ownerPosition.x),
        static_cast<double>(snapshot.ownerPosition.z),
        snapshot.playerGrounded ? 1 : 0, snapshot.playerDucking ? 1 : 0);
    drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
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
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Salto: Y0=%.2fm Apex=%.2fm Imp=%.2f tVoo=%.2fs | Tramp:#%lu",
                static_cast<double>(snapshot.playerLaunchHeight),
                static_cast<double>(snapshot.playerPredictedApexY),
                static_cast<double>(snapshot.playerAppliedBoostImpulse),
                static_cast<double>(snapshot.playerTimeSinceLaunch),
                static_cast<unsigned long>(snapshot.playerLastTrampolineId));
  glColor3f(0.86f, 1.0f, 0.44f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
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
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Vert(IA): Y=%.2fm Vy=%.2f | %s %s | |dY|=%.2fm",
                static_cast<double>(snapshot.aiHeight),
                static_cast<double>(snapshot.aiVerticalVelocity),
                snapshot.aiGrounded ? "GND" : "AIR",
                surfaceTypeName(snapshot.aiSurfaceType),
                static_cast<double>(snapshot.verticalSeparation));
  glColor3f(0.98f, 0.88f, 0.62f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Estrut: Plat=%d Ramp=%d Tramp=%d Muro=%d | %s",
                snapshot.activePlatforms, snapshot.activeRamps,
                snapshot.activeTrampolines, snapshot.activeHighWalls,
                verticalPatternName(snapshot.activeVerticalPattern));
  glColor3f(0.84f, 0.92f, 1.0f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "Segs: %d (recicl: %d) | Obst: %d | Bisc: %d | Col: %d",
                snapshot.activeSegments, snapshot.recycledSegments,
                snapshot.activeObstacles, snapshot.activeBiscuits,
                snapshot.totalCollisions);
  glColor3f(0.84f, 0.96f, 0.84f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line), "Resultado: %s",
                (snapshot.gameState == GameState::Victory)
                    ? "Vitoria (Cachorro Resgatado)"
                    : gameOverReasonName(snapshot.gameOverReason));
  glColor3f(1.0f, 0.68f, 0.62f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  std::snprintf(line, sizeof(line),
                "[F1]Luz:%s [F2]Shd:%s [F4]Vert:%s [F5]Tramp:%s | ForaPool:%s",
                snapshot.renderOptions.lightingEnabled ? "ON" : "OFF",
                snapshot.renderOptions.smoothShading ? "SMOOTH" : "FLAT",
                snapshot.verticalDebugCourseEnabled ? "ON" : "OFF",
                snapshot.trampolineDebugCourseEnabled ? "ON" : "OFF",
                snapshot.ownerOutsideActiveWorld ? "SIM" : "NAO");
  glColor3f(0.76f, 0.82f, 0.90f);
  drawBitmapString(tx, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= step;

  drawBitmapString(
      tx, ty, GLUT_BITMAP_HELVETICA_12,
      "3D: Lim=Tramp Rosa=Muro Ouro=Arco Cian=Dog/Rmp Azl=Veic Vrd=Plt");
}

void HUD::drawPauseBanner(int width, int height,
                          HudHitAction hoveredAction) const {
  const HudRect card = pauseCardRect(width, height);
  const float cx = (card.x0 + card.x1) * 0.5f;

  drawCozyPanel(card, 16.0f, 0.06f, 0.08f, 0.12f, 0.92f, 1.0f, 0.88f, 0.45f,
                0.84f);

  drawCenteredStrokeTitle(cx, card.y1 - 40.0f, 20.0f, 2.3f, "PAUSADO", 1.0f,
                          0.90f, 0.50f);

  drawPillButton(pauseButtonRect(width, height, 0), GLUT_BITMAP_HELVETICA_12,
                 "Retomar", PillVariant::Primary, false,
                 hoveredAction == HudHitAction::PauseResume);
  drawPillButton(pauseButtonRect(width, height, 1), GLUT_BITMAP_HELVETICA_12,
                 "Reiniciar", PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::PauseRestart);
  drawPillButton(pauseButtonRect(width, height, 2), GLUT_BITMAP_HELVETICA_12,
                 "Menu", PillVariant::Ghost, false,
                 hoveredAction == HudHitAction::PauseMenu);
}

void HUD::drawGameOverScreen(const DebugHudSnapshot &snapshot, int width,
                             int height, HudHitAction hoveredAction) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Durante a cutscene de Game Over (captura no Modo Fuga ou tombo/fuga no Modo
  // Resgate), mantem a cena 3D livre por ~1.75s com faixa discreta e depois
  // exibe o card na esquerda para que o jogador continue vendo a animacao final
  // na direita!
  if (isEndScreenCutsceneStrip(snapshot)) {
    const char *bannerText = "A TUTORA PEGOU O CACHORRO!";
    if (snapshot.gameMode == GameMode::Rescue) {
      bannerText = (snapshot.gameOverReason == GameOverReason::DogEscaped)
                       ? "O CACHORRO FUGIU PARA LONGE!"
                       : "TROPECO! O CACHORRO ESCAPOU!";
    }
    const float bannerW = 390.0f;
    const float bannerH = 44.0f;
    const float bx0 = (w - bannerW) * 0.5f;
    const float by1 = h - 20.0f;
    const float by0 = by1 - bannerH;
    const HudRect bannerRect(bx0, by0, bx0 + bannerW, by1);
    drawCozyPanel(bannerRect, 14.0f, 0.08f, 0.10f, 0.15f, 0.88f, 0.98f, 0.54f,
                  0.34f, 0.92f);
    drawCenteredBoldString(bannerRect, GLUT_BITMAP_HELVETICA_18, -6.0f,
                           bannerText, 1.0f, 0.84f, 0.52f);

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawPillButton(playAgainRect, GLUT_BITMAP_HELVETICA_12, "Jogar Novamente",
                   PillVariant::Primary, false,
                   hoveredAction == HudHitAction::EndPlayAgain);
    drawPillButton(menuRect, GLUT_BITMAP_HELVETICA_12, "Menu",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::EndMenu);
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
  const char *dogLabel = (snapshot.selectedDogName[0] != '\0')
                             ? snapshot.selectedDogName
                             : "Bela";
  const char *dogBreedLabel = (snapshot.selectedDogBreedName[0] != '\0')
                                  ? snapshot.selectedDogBreedName
                                  : "Poodle";
  const char *ownerLabel = (snapshot.selectedOwnerName[0] != '\0')
                               ? snapshot.selectedOwnerName
                               : "Clara";
  std::snprintf(line, sizeof(line), "%s (%s) | Tutora: %s", dogLabel,
                dogBreedLabel, ownerLabel);
  glColor3f(0.76f, 0.88f, 0.96f);
  drawBitmapString(x0 + 28.0f, y1 - 62.0f, GLUT_BITMAP_HELVETICA_12, line);

  std::snprintf(line, sizeof(line), "Motivo: %s",
                gameOverReasonName(snapshot.gameOverReason));
  glColor3f(1.0f, 0.84f, 0.68f);
  drawBitmapString(x0 + 28.0f, y1 - 82.0f, GLUT_BITMAP_HELVETICA_12, line);

  float sy = y1 - 114.0f;
  const float step = 23.0f;

  if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(line, sizeof(line), "Tempo de corrida: %.2f s",
                  static_cast<double>(snapshot.matchElapsedTime));
    drawBoldBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_18, line, 1.0f,
                         0.92f, 0.56f);
    sy -= step + 4.0f;

    std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                  static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.92f, 0.96f, 0.98f);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line),
                  "Petiscos coletados: %d  |  Utilizados: %d",
                  snapshot.treatsCollectedTotal, snapshot.treatsUsedTotal);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    if (snapshot.hasRescueRecord) {
      std::snprintf(line, sizeof(line), "Melhor tempo de resgate: %.2f s",
                    static_cast<double>(snapshot.rescueBestTime));
    } else {
      std::snprintf(line, sizeof(line),
                    "Melhor tempo de resgate: sem recorde ainda");
    }
    glColor3f(0.82f, 0.92f, 1.0f);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
  } else {
    std::snprintf(line, sizeof(line), "Pontuacao final: %d", snapshot.score);
    drawBoldBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_18, line, 1.0f,
                         0.92f, 0.56f);
    sy -= step + 4.0f;

    std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                  static_cast<double>(snapshot.distanceTraveled));
    glColor3f(0.92f, 0.96f, 0.98f);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Biscoitos coletados: %d",
                  snapshot.biscuitsCollected);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
    sy -= step;

    std::snprintf(line, sizeof(line), "Recorde: %d", snapshot.highScore);
    glColor3f(0.82f, 0.92f, 1.0f);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);

    if (snapshot.isNewRecord) {
      drawBoldBitmapString(x0 + 188.0f, sy, GLUT_BITMAP_HELVETICA_18,
                           "NOVO RECORDE!", 0.32f, 0.98f, 0.58f);
    }
  }

  HudRect playAgainRect;
  HudRect menuRect;
  endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
  drawPillButton(playAgainRect, GLUT_BITMAP_HELVETICA_12, "Jogar Novamente",
                 PillVariant::Primary, false,
                 hoveredAction == HudHitAction::EndPlayAgain);
  drawPillButton(menuRect, GLUT_BITMAP_HELVETICA_12, "Menu", PillVariant::Ghost,
                 false, hoveredAction == HudHitAction::EndMenu);
}

void HUD::drawVictoryScreen(const DebugHudSnapshot &snapshot, int width,
                            int height, HudHitAction hoveredAction) const {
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
    drawCenteredBoldString(bannerRect, GLUT_BITMAP_HELVETICA_18, -6.0f,
                           "CACHORRO RESGATADO!", 0.44f, 1.0f, 0.68f);

    HudRect playAgainRect;
    HudRect menuRect;
    endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
    drawPillButton(playAgainRect, GLUT_BITMAP_HELVETICA_12, "Jogar Novamente",
                   PillVariant::Primary, false,
                   hoveredAction == HudHitAction::EndPlayAgain, true);
    drawPillButton(menuRect, GLUT_BITMAP_HELVETICA_12, "Menu",
                   PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::EndMenu, true);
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

  drawCenteredStrokeTitle(cx, y1 - 40.0f, 17.5f, 2.2f, "CACHORRO RESGATADO!",
                          0.40f, 0.98f, 0.64f);

  char line[160];
  const char *dogLabel = (snapshot.selectedDogName[0] != '\0')
                             ? snapshot.selectedDogName
                             : "Bela";
  const char *dogBreedLabel = (snapshot.selectedDogBreedName[0] != '\0')
                                  ? snapshot.selectedDogBreedName
                                  : "Poodle";
  const char *ownerLabel = (snapshot.selectedOwnerName[0] != '\0')
                               ? snapshot.selectedOwnerName
                               : "Clara";
  std::snprintf(line, sizeof(line), "%s (%s) | Tutora: %s", dogLabel,
                dogBreedLabel, ownerLabel);
  glColor3f(0.94f, 0.96f, 0.86f);
  drawCenteredBitmapString(HudRect(x0, y1 - 70.0f, x1, y1 - 52.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line);

  float sy = y1 - 96.0f;
  const float step = 22.0f;

  std::snprintf(line, sizeof(line), "Tempo total: %.2f segundos",
                static_cast<double>(snapshot.matchElapsedTime));
  drawBoldBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_18, line, 1.0f,
                       0.92f, 0.52f);
  sy -= step + 4.0f;

  std::snprintf(line, sizeof(line), "Distancia percorrida: %.1f m",
                static_cast<double>(snapshot.distanceTraveled));
  glColor3f(0.92f, 0.96f, 0.98f);
  drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Petiscos coletados: %d",
                snapshot.treatsCollectedTotal);
  drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Petiscos utilizados: %d",
                snapshot.treatsUsedTotal);
  drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
  sy -= step;

  std::snprintf(line, sizeof(line), "Quantidade de colisoes: %d",
                snapshot.totalCollisions);
  drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);
  sy -= step;

  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s",
                  static_cast<double>(snapshot.rescueBestTime));
  } else {
    std::snprintf(line, sizeof(line), "Melhor tempo: %.2f s",
                  static_cast<double>(snapshot.matchElapsedTime));
  }
  glColor3f(0.82f, 0.94f, 1.0f);
  drawBitmapString(x0 + 30.0f, sy, GLUT_BITMAP_HELVETICA_12, line);

  if (snapshot.isNewRecord) {
    drawBoldBitmapString(x0 + 225.0f, sy, GLUT_BITMAP_HELVETICA_18,
                         "NOVO RECORDE!", 1.0f, 0.88f, 0.28f);
  }

  HudRect playAgainRect;
  HudRect menuRect;
  endScreenActionRects(snapshot, width, height, playAgainRect, menuRect);
  drawPillButton(playAgainRect, GLUT_BITMAP_HELVETICA_12, "Jogar Novamente",
                 PillVariant::Primary, false,
                 hoveredAction == HudHitAction::EndPlayAgain, true);
  drawPillButton(menuRect, GLUT_BITMAP_HELVETICA_12, "Menu", PillVariant::Ghost,
                 false, hoveredAction == HudHitAction::EndMenu, true);
}

void HUD::drawIntroCutsceneOverlay(const DebugHudSnapshot &snapshot, int width,
                                   int height) const {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const float t = snapshot.introAnimTime;
  const float denom = config::kIntroCutsceneDuration - 2.30f;
  const float retractU =
      (denom > 1e-4f) ? clamp((t - 2.30f) / denom, 0.0f, 1.0f) : 1.0f;
  const float smoothRetract = retractU * retractU * (3.0f - 2.0f * retractU);
  const float barHeight = lerp(54.0f, 0.0f, smoothRetract);

  if (barHeight <= 1.0f) {
    return;
  }

  // Barras sutis de cinema no topo e na base durante a abertura
  drawFilledRect(0.0f, h - barHeight, w, h, 0.04f, 0.05f, 0.08f, 0.92f);
  drawFilledRect(0.0f, 0.0f, w, barHeight, 0.04f, 0.05f, 0.08f, 0.92f);

  if (barHeight < 22.0f) {
    return;
  }

  const char *ownerName = (snapshot.selectedOwnerName[0] != '\0')
                              ? snapshot.selectedOwnerName
                              : "Clara";
  const char *dogName =
      (snapshot.selectedDogName[0] != '\0') ? snapshot.selectedDogName : "Bela";
  const char *dogBreed = (snapshot.selectedDogBreedName[0] != '\0')
                             ? snapshot.selectedDogBreedName
                             : "Poodle";

  char cue[160];
  if (t < config::kIntroPhase1WalkEnd) {
    std::snprintf(cue, sizeof(cue),
                  "%s passeia tranquilamente com %s (%s)...", ownerName, dogName,
                  dogBreed);
    glColor3f(0.98f, 0.94f, 0.82f);
  } else if (t < config::kIntroPhase2BreakEnd) {
    std::snprintf(cue, sizeof(cue),
                  "Oh nao! %s viu uma borboleta e se soltou!", dogName);
    glColor3f(1.00f, 0.84f, 0.38f);
  } else if (snapshot.gameMode == GameMode::Rescue) {
    std::snprintf(cue, sizeof(cue), "Pega o %s!", dogName);
    glColor3f(0.48f, 0.96f, 0.94f);
  } else {
    std::snprintf(cue, sizeof(cue), "Fuja pela vizinhanca!");
    glColor3f(0.48f, 0.96f, 0.94f);
  }

  drawCenteredBitmapString(HudRect(0.0f, 0.0f, w, barHeight),
                           GLUT_BITMAP_HELVETICA_18, -5.0f, cue);

  const char *skipHint = "[ESPACO / CLIQUE] Pular";
  const int skipW = glutBitmapLength(
      GLUT_BITMAP_HELVETICA_12,
      reinterpret_cast<const unsigned char *>(skipHint));
  glColor3f(0.76f, 0.82f, 0.90f);
  drawBitmapString(w - static_cast<float>(skipW) - 20.0f, barHeight * 0.5f - 4.0f,
                   GLUT_BITMAP_HELVETICA_12, skipHint);
}

void HUD::drawPawIcon(float cx, float cy, float size, bool active) {
  const float r = active ? 0.96f : 0.34f;
  const float g = active ? 0.56f : 0.36f;
  const float b = active ? 0.42f : 0.40f;
  const float a = active ? 0.95f : 0.55f;

  drawFilledRect(cx - size * 0.65f, cy - size * 0.55f, cx + size * 0.65f,
                 cy + size * 0.25f, r, g, b, a);
  drawFilledRect(cx - size * 0.78f, cy + size * 0.35f, cx - size * 0.32f,
                 cy + size * 0.82f, r, g, b, a);
  drawFilledRect(cx - size * 0.22f, cy + size * 0.50f, cx + size * 0.22f,
                 cy + size * 0.98f, r, g, b, a);
  drawFilledRect(cx + size * 0.32f, cy + size * 0.35f, cx + size * 0.78f,
                 cy + size * 0.82f, r, g, b, a);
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

void HUD::drawBitmapString(float x, float y, void *font, const char *text) {
  if (text == nullptr) {
    return;
  }
  const int ix = static_cast<int>(std::floor(x + 0.5f));
  const int iy = static_cast<int>(std::floor(y + 0.5f));
  glRasterPos2i(ix, iy);
  for (const char *p = text; *p != '\0'; ++p) {
    glutBitmapCharacter(font, static_cast<unsigned char>(*p));
  }
}

void HUD::drawCenteredBitmapString(const HudRect &rect, void *font,
                                   float baselineOffsetY, const char *text) {
  if (text == nullptr) {
    return;
  }
  const int pixelWidth =
      glutBitmapLength(font, reinterpret_cast<const unsigned char *>(text));
  const float cx = (rect.x0 + rect.x1) * 0.5f;
  const float cy = (rect.y0 + rect.y1) * 0.5f;
  drawBitmapString(cx - static_cast<float>(pixelWidth) * 0.5f,
                   cy + baselineOffsetY, font, text);
}

void HUD::drawUiButton(const HudRect &rect, void *font, const char *label,
                       bool primary, bool hovered, bool emeraldTheme) {
  drawPillButton(rect, font, label,
                 primary ? PillVariant::Primary : PillVariant::Secondary, false,
                 hovered, emeraldTheme);
}

} // namespace paw
