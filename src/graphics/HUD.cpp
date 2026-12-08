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
                         borderG, borderB, borderA, 1.5f);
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
  float cardW = 560.0f;
  float cardH = 374.0f;
  if (screen == MenuScreen::Instructions) {
    cardW = 800.0f;
    cardH = 548.0f;
  } else if (screen == MenuScreen::ModeSelect) {
    cardW = 580.0f;
    cardH = 290.0f;
  } else if (screen == MenuScreen::DogSelect) {
    cardW = 720.0f;
    cardH = 424.0f;
  } else if (screen == MenuScreen::Records) {
    cardW = 540.0f;
    cardH = 316.0f;
  } else if (screen == MenuScreen::Achievements) {
    cardW = 780.0f;
    cardH = 496.0f;
  }
  const float cx = static_cast<float>(width) * 0.5f;
  const float cy = static_cast<float>(height) * 0.5f;
  return HudRect(cx - cardW * 0.5f, cy - cardH * 0.5f, cx + cardW * 0.5f,
                 cy + cardH * 0.5f);
}

HudRect mainMenuQuickModeRect(const HudRect &card, int index) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  const float boxW = 242.0f;
  const float gap = 18.0f;
  const float totalW = boxW * 2.0f + gap;
  const float bx0 =
      (cx - totalW * 0.5f) + static_cast<float>(index) * (boxW + gap);
  return HudRect(bx0, card.y1 - 196.0f, bx0 + boxW, card.y1 - 92.0f);
}

HudRect mainMenuButtonRect(const HudRect &card, int index) {
  const float cx = (card.x0 + card.x1) * 0.5f;
  if (index == 0) {
    return HudRect(cx - 122.0f, card.y1 - 258.0f, cx + 122.0f,
                   card.y1 - 212.0f);
  }
  const float btnW = 114.0f;
  const float gap = 12.0f;
  const float totalW = btnW * 4.0f + gap * 3.0f;
  const float startX = cx - totalW * 0.5f;
  const float bx0 = startX + static_cast<float>(index - 1) * (btnW + gap);
  return HudRect(bx0, card.y0 + 26.0f, bx0 + btnW, card.y0 + 60.0f);
}

HudRect subMenuTopBackRect(const HudRect &card) {
  return HudRect(card.x0 + 18.0f, card.y1 - 44.0f, card.x0 + 102.0f,
                 card.y1 - 16.0f);
}

HudRect instructionsReplayRect(const HudRect &card) {
  return HudRect(card.x1 - 154.0f, card.y1 - 44.0f, card.x1 - 18.0f,
                 card.y1 - 16.0f);
}

HudRect instructionsTabRect(const HudRect &card, int index) {
  const float marginX = 24.0f;
  const float gap = 12.0f;
  const float availW = (card.x1 - card.x0) - marginX * 2.0f;
  const float tabW = (availW - gap * 2.0f) / 3.0f;
  const float tx0 =
      card.x0 + marginX + static_cast<float>(index) * (tabW + gap);
  return HudRect(tx0, card.y1 - 102.0f, tx0 + tabW, card.y1 - 68.0f);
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

void drawKeyCap(float x0, float y0, float x1, float y1, const char *keyText,
                float accR, float accG, float accB) {
  drawRoundedRect(x0, y0 - 2.0f, x1, y1 - 2.0f, 7.0f, 0.04f, 0.06f, 0.10f,
                  0.92f);
  drawRoundedRect(x0, y0, x1, y1, 7.0f, 0.17f, 0.22f, 0.31f, 0.96f);
  drawRoundedRectOutline(x0, y0, x1, y1, 7.0f, accR, accG, accB, 0.90f, 1.3f);
  const int tw =
      glutBitmapLength(GLUT_BITMAP_HELVETICA_12,
                       reinterpret_cast<const unsigned char *>(keyText));
  const float tx = 0.5f * (x0 + x1) - static_cast<float>(tw) * 0.5f;
  const float ty = 0.5f * (y0 + y1) - 4.0f;
  glColor3f(0.98f, 0.98f, 1.0f);
  const int ix = static_cast<int>(std::floor(tx + 0.5f));
  const int iy = static_cast<int>(std::floor(ty + 0.5f));
  glRasterPos2i(ix, iy);
  for (const char *p = keyText; *p != '\0'; ++p) {
    glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12,
                        static_cast<unsigned char>(*p));
  }
}

void drawMissionListBox(const DebugHudSnapshot &snapshot, float x0, float y0,
                        float x1, float y1) {
  drawRoundedRect(x0, y0, x1, y1, 10.0f, 0.10f, 0.14f, 0.22f, 0.90f);
  drawRoundedRectOutline(x0, y0, x1, y1, 10.0f, 0.44f, 0.78f, 0.92f, 0.55f,
                         1.2f);
  drawBoldBitmapString(x0 + 12.0f, y1 - 16.0f, GLUT_BITMAP_HELVETICA_12,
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
    const int ix = static_cast<int>(std::floor(x0 + 12.0f + 0.5f));
    const int iy = static_cast<int>(std::floor(ry + 0.5f));
    glRasterPos2i(ix, iy);
    for (const char *p = row; *p != '\0'; ++p) {
      glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12,
                          static_cast<unsigned char>(*p));
    }
    ry -= 18.0f;
  }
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
      if (mainMenuQuickModeRect(card, 0).contains(hudX, hudY)) {
        return HudHitAction::MainQuickEscape;
      }
      if (mainMenuQuickModeRect(card, 1).contains(hudX, hudY)) {
        return HudHitAction::MainQuickRescue;
      }
      const HudHitAction actions[5] = {
          HudHitAction::MainPlay, HudHitAction::MainInstructions,
          HudHitAction::MainRecords, HudHitAction::MainAchievements,
          HudHitAction::MainExit};
      for (int i = 0; i < 5; ++i) {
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
    if (snapshot.menuScreen == MenuScreen::Instructions) {
      if (subMenuTopBackRect(card).contains(hudX, hudY)) {
        return HudHitAction::MenuBack;
      }
      if (instructionsReplayRect(card).contains(hudX, hudY)) {
        return HudHitAction::InstrReplayTutorial;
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
    if (snapshot.menuScreen == MenuScreen::Records ||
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

  // Efeito de fumaca na tela ao quebrar o escudo (mascara a remocao dos obstaculos)
  if (snapshot.shieldSmokeIntensity > 0.005f) {
    const float w = static_cast<float>(viewportWidth);
    const float h = static_cast<float>(viewportHeight);
    const float inten = clamp(snapshot.shieldSmokeIntensity, 0.0f, 1.0f);
    const float spread = 1.0f - inten;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Veu suave central cobrindo a pista no pico da fumaca
    glColor4f(0.86f, 0.94f, 0.96f, 0.62f * inten);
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
    const SmokePuff kPuffs[18] = {
        {0.50f, 0.48f, 0.24f,  0.00f,  0.04f, false},
        {0.34f, 0.45f, 0.22f, -0.14f,  0.03f, true },
        {0.66f, 0.45f, 0.22f,  0.14f,  0.03f, true },
        {0.20f, 0.52f, 0.20f, -0.18f,  0.08f, false},
        {0.80f, 0.52f, 0.20f,  0.18f,  0.08f, false},
        {0.42f, 0.62f, 0.21f, -0.07f,  0.12f, false},
        {0.58f, 0.62f, 0.21f,  0.07f,  0.12f, false},
        {0.28f, 0.30f, 0.22f, -0.15f, -0.08f, false},
        {0.72f, 0.30f, 0.22f,  0.15f, -0.08f, false},
        {0.50f, 0.26f, 0.23f,  0.00f, -0.10f, true },
        {0.14f, 0.28f, 0.19f, -0.16f, -0.06f, true },
        {0.86f, 0.28f, 0.19f,  0.16f, -0.06f, true },
        {0.18f, 0.72f, 0.18f, -0.14f,  0.14f, true },
        {0.82f, 0.72f, 0.18f,  0.14f,  0.14f, true },
        {0.50f, 0.75f, 0.19f,  0.00f,  0.15f, false},
        {0.36f, 0.55f, 0.17f, -0.09f,  0.06f, true },
        {0.64f, 0.55f, 0.17f,  0.09f,  0.06f, true },
        {0.50f, 0.40f, 0.20f,  0.00f, -0.03f, false}
    };
    const float baseDim = (w < h) ? w : h;
    for (int i = 0; i < 18; ++i) {
      const float cx = (kPuffs[i].nx + kPuffs[i].dx * spread) * w;
      const float cy = (kPuffs[i].ny + kPuffs[i].dy * spread) * h;
      const float r = kPuffs[i].rad * baseDim * (0.85f + 0.45f * spread);
      const float cr = kPuffs[i].cyanTint ? 0.72f : 0.94f;
      const float cg = kPuffs[i].cyanTint ? 0.94f : 0.97f;
      const float cb = kPuffs[i].cyanTint ? 0.98f : 0.99f;
      glBegin(GL_TRIANGLE_FAN);
      glColor4f(cr, cg, cb, 0.82f * inten);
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
                         int height, HudHitAction hoveredAction) {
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

  if (snapshot.menuScreen != MenuScreen::Instructions) {
    drawCenteredStrokeTitle(cx, y1 - 44.0f, 24.0f, 2.5f, "PEGA TOT\xC3\x93!",
                            1.0f, 0.88f, 0.46f);
  }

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
    drawCenteredBoldString(
        HudRect(x0, y1 - 74.0f, x1, y1 - 52.0f), GLUT_BITMAP_HELVETICA_18,
        -6.0f, "ESCOLHA OS PERSONAGENS", rescueMode ? 0.40f : 0.45f,
        rescueMode ? 0.96f : 0.94f, rescueMode ? 0.66f : 0.98f);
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

    drawCenteredBoldString(
        HudRect(px0, py1 + 2.0f, px1, py1 + 20.0f), GLUT_BITMAP_HELVETICA_12,
        -4.0f, "CACHORRO", dogFocused ? 1.00f : 0.72f,
        dogFocused ? 0.88f : 0.78f, dogFocused ? 0.44f : 0.86f);
    drawRoundedRect(px0, py0, px1, py1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(
        px0, py0, px1, py1, 12.0f, dogFocused ? 0.98f : 0.50f,
        dogFocused ? 0.82f : 0.60f, dogFocused ? 0.42f : 0.72f,
        dogFocused ? 0.96f : 0.55f, dogFocused ? 2.0f : 1.2f);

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
                              : "Toto";
    const char *dogBreed = (snapshot.selectedDogBreedName[0] != '\0')
                               ? snapshot.selectedDogBreedName
                               : "Poodle";
    const int dogCount =
        (snapshot.selectableDogCount > 0) ? snapshot.selectableDogCount : 1;
    const int dogIndex =
        (snapshot.selectedDogIndex >= 0 && snapshot.selectedDogIndex < dogCount)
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

    drawCenteredBoldString(
        HudRect(ox0, oy1 + 2.0f, ox1, oy1 + 20.0f), GLUT_BITMAP_HELVETICA_12,
        -4.0f, "TUTORA", ownerFocused ? 0.42f : 0.72f,
        ownerFocused ? 0.96f : 0.78f, ownerFocused ? 0.68f : 0.86f);
    drawRoundedRect(ox0, oy0, ox1, oy1, 12.0f, 0.11f, 0.16f, 0.24f, 0.95f);
    drawRoundedRectOutline(
        ox0, oy0, ox1, oy1, 12.0f, ownerFocused ? 0.40f : 0.50f,
        ownerFocused ? 0.96f : 0.60f, ownerFocused ? 0.66f : 0.72f,
        ownerFocused ? 0.96f : 0.55f, ownerFocused ? 2.0f : 1.2f);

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
    drawPillButton(instructionsReplayRect(card), GLUT_BITMAP_HELVETICA_12,
                   "Rever Guia Lento", PillVariant::Secondary, false,
                   hoveredAction == HudHitAction::InstrReplayTutorial, true);

    drawCenteredBoldString(
        HudRect(x0 + 110.0f, y1 - 48.0f, x1 - 160.0f, y1 - 16.0f),
        GLUT_BITMAP_HELVETICA_18, -6.0f, "GUIA ILUSTRADO - PEGA TOTO!", 0.45f,
        0.94f, 0.98f);

    const char *tabLabels[3] = {"1. Controles & Pista", "2. Modo Fuga & Itens",
                                "3. Modo Resgate & Acoes"};
    const HudHitAction tabActions[3] = {HudHitAction::InstrTab0,
                                        HudHitAction::InstrTab1,
                                        HudHitAction::InstrTab2};
    const int activeTab = clamp(snapshot.instructionsTab, 0, 2);
    for (int t = 0; t < 3; ++t) {
      drawPillButton(
          instructionsTabRect(card, t), GLUT_BITMAP_HELVETICA_12, tabLabels[t],
          (activeTab == t) ? PillVariant::Primary : PillVariant::Secondary,
          activeTab == t, hoveredAction == tabActions[t], (t == 2));
    }

    const float contentX0 = x0 + 24.0f;
    const float contentX1 = x1 - 24.0f;
    const float contentY0 = card.y0 + 20.0f;
    const float contentY1 = y1 - 114.0f;
    const float colW = (contentX1 - contentX0 - 16.0f) * 0.5f;

    if (activeTab == 0) {
      // Faixa superior de controles ilustrados
      const float keysTop = contentY1;
      const float keysBot = keysTop - 134.0f;
      drawRoundedRect(contentX0, keysBot, contentX1, keysTop, 12.0f, 0.12f,
                      0.17f, 0.25f, 0.92f);
      drawRoundedRectOutline(contentX0, keysBot, contentX1, keysTop, 12.0f,
                             0.42f, 0.86f, 0.98f, 0.60f, 1.4f);
      drawBoldBitmapString(contentX0 + 16.0f, keysTop - 22.0f,
                           GLUT_BITMAP_HELVETICA_12,
                           "CONTROLES ESSENCIAIS (TOQUE/CLIQUE OU TECLADO)",
                           0.48f, 0.94f, 0.98f);

      const struct {
        const char *key;
        const char *title;
        const char *desc;
        float r, g, b;
      } kControls[4] = {
          {"A / D", "Trocar Faixa", "Move entre Esq/Cen/Dir", 0.38f, 0.90f,
           0.98f},
          {"W / ESP", "Saltar", "Pula cones e rampas", 0.98f, 0.84f, 0.34f},
          {"S / BAIXO", "Agachar / Cair", "Passa barreiras & fast-fall", 0.42f,
           0.96f, 0.64f},
          {"C  |  P", "Camera / Pausa", "Alterna visao ou pausa", 0.94f, 0.68f,
           0.96f}};
      const float kItemW = ((contentX1 - contentX0) - 32.0f) / 4.0f;
      for (int k = 0; k < 4; ++k) {
        const float kx = contentX0 + 16.0f + static_cast<float>(k) * kItemW;
        drawKeyCap(kx, keysTop - 72.0f, kx + 92.0f, keysTop - 40.0f,
                   kControls[k].key, kControls[k].r, kControls[k].g,
                   kControls[k].b);
        drawBoldBitmapString(kx, keysTop - 92.0f, GLUT_BITMAP_HELVETICA_12,
                             kControls[k].title, kControls[k].r, kControls[k].g,
                             kControls[k].b);
        glColor3f(0.86f, 0.92f, 0.96f);
        drawBitmapString(kx, keysTop - 110.0f, GLUT_BITMAP_HELVETICA_12,
                         kControls[k].desc);
      }

      // 3 cards visuais de pista vertical e eventos dinamicos
      const float rowTop = keysBot - 14.0f;
      const float rowBot = contentY0;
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

        // Mini-diagrama geometrico no topo do card
        const float iconX0 = cx0 + 14.0f;
        const float iconY0 = rowTop - 88.0f;
        drawRoundedRect(iconX0, iconY0, cx1 - 14.0f, rowTop - 16.0f, 8.0f,
                        0.08f, 0.11f, 0.17f, 0.95f);
        if (c == 0) {
          drawMiniTriangle(iconX0 + 18.0f, iconY0 + 14.0f, iconX0 + 78.0f,
                           iconY0 + 14.0f, iconX0 + 78.0f, iconY0 + 48.0f,
                           0.92f, 0.68f, 0.28f, 0.95f);
          drawRoundedRect(iconX0 + 78.0f, iconY0 + 14.0f, cx1 - 32.0f,
                          iconY0 + 50.0f, 4.0f, 0.34f, 0.58f, 0.86f, 0.95f);
          drawBoldBitmapString(cx0 + 14.0f, rowTop - 112.0f,
                               GLUT_BITMAP_HELVETICA_12, "RAMPAS & VEICULOS",
                               0.98f, 0.84f, 0.40f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedBitmapString(cx0 + 14.0f, ty, card3W - 28.0f, 16.0f,
                                  GLUT_BITMAP_HELVETICA_12,
                                  "Suba rampas para correr em cima de vans e "
                                  "caminhoes. Cuidado com a frente!",
                                  0.0f);
        } else if (c == 1) {
          drawRoundedRect(iconX0 + 24.0f, iconY0 + 14.0f, iconX0 + 72.0f,
                          iconY0 + 28.0f, 6.0f, 0.20f, 0.88f, 0.96f, 0.95f);
          drawRoundedRect(cx1 - 74.0f, iconY0 + 14.0f, cx1 - 32.0f,
                          iconY0 + 58.0f, 4.0f, 0.86f, 0.36f, 0.26f, 0.95f);
          drawBoldBitmapString(cx0 + 14.0f, rowTop - 112.0f,
                               GLUT_BITMAP_HELVETICA_12, "TRAMPOLINS & MUROS",
                               0.36f, 0.94f, 0.98f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedBitmapString(cx0 + 14.0f, ty, card3W - 28.0f, 16.0f,
                                  GLUT_BITMAP_HELVETICA_12,
                                  "Trampolins lancam automaticamente por cima "
                                  "de muros altos (sem pular no topo!).",
                                  0.0f);
        } else {
          drawRoundedRect(iconX0 + 20.0f, iconY0 + 16.0f, iconX0 + 68.0f,
                          iconY0 + 28.0f, 6.0f, 0.46f, 0.30f, 0.16f, 0.95f);
          drawRoundedRect(cx1 - 68.0f, iconY0 + 20.0f, cx1 - 34.0f,
                          iconY0 + 52.0f, 12.0f, 0.94f, 0.38f, 0.24f, 0.95f);
          drawBoldBitmapString(cx0 + 14.0f, rowTop - 112.0f,
                               GLUT_BITMAP_HELVETICA_12, "DESAFIOS DA RUA",
                               0.98f, 0.66f, 0.42f);
          glColor3f(0.90f, 0.94f, 0.98f);
          float ty = rowTop - 134.0f;
          drawWrappedBitmapString(cx0 + 14.0f, ty, card3W - 28.0f, 16.0f,
                                  GLUT_BITMAP_HELVETICA_12,
                                  "Desvie de lama, irrigadores, bolas rolantes "
                                  "e cancelas temporizadas.",
                                  0.0f);
        }
      }
      return;
    }

    if (activeTab == 1) {
      // 4 cards visuais de Modo Fuga (Coleira, Superpulo, Superfaro,
      // Travessura+Combos)
      const float rowH = (contentY1 - contentY0 - 14.0f) * 0.5f;
      const struct {
        const char *title;
        const char *badge;
        const char *body;
        float r, g, b;
      } kEscapeCards[4] = {{"COLEIRA PROTETORA", "15s  |  Escudo",
                            "Absorve 1 colisao frontal com deslocamento seguro "
                            "para a faixa livre.",
                            0.22f, 0.90f, 0.96f},
                           {"SUPERPULO (BOTINHAS)", "8s  |  Salto +26%",
                            "Botinhas no cachorro aumentam o salto para "
                            "alcancar tetos de vans e caixas.",
                            0.26f, 0.92f, 0.58f},
                           {"SUPERFARO", "10s  |  Alcance 4m",
                            "Ondas olfativas atraem biscoitos proximos "
                            "automaticamente (bloqueado por muros).",
                            1.00f, 0.80f, 0.26f},
                           {"TRAVESSURA [E] & COMBO", "+30% vel  |  1x..4x",
                            "Quebra caixas de papelao, folhas e lixeiras! "
                            "Acoes validas multiplicam seus pontos.",
                            0.98f, 0.54f, 0.36f}};

      for (int idx = 0; idx < 4; ++idx) {
        const int col = idx % 2;
        const int row = idx / 2;
        const float cx0 = contentX0 + static_cast<float>(col) * (colW + 16.0f);
        const float cy1 = contentY1 - static_cast<float>(row) * (rowH + 14.0f);
        const float cy0 = cy1 - rowH;
        const float r = kEscapeCards[idx].r;
        const float g = kEscapeCards[idx].g;
        const float b = kEscapeCards[idx].b;

        drawRoundedRect(cx0, cy0, cx0 + colW, cy1, 12.0f, 0.13f, 0.18f, 0.27f,
                        0.94f);
        drawRoundedRectOutline(cx0, cy0, cx0 + colW, cy1, 12.0f, r, g, b, 0.80f,
                               1.5f);

        // Icone ilustrado no lado esquerdo
        const float iconCx = cx0 + 44.0f;
        const float iconCy = 0.5f * (cy0 + cy1);
        drawRoundedRect(cx0 + 16.0f, iconCy - 28.0f, cx0 + 72.0f,
                        iconCy + 28.0f, 12.0f, r * 0.25f, g * 0.25f, b * 0.25f,
                        0.92f);
        drawRoundedRectOutline(cx0 + 16.0f, iconCy - 28.0f, cx0 + 72.0f,
                               iconCy + 28.0f, 12.0f, r, g, b, 0.95f, 1.5f);
        drawPawIcon(iconCx, iconCy - 2.0f, 14.0f, true);

        drawBoldBitmapString(cx0 + 88.0f, cy1 - 30.0f, GLUT_BITMAP_HELVETICA_18,
                             kEscapeCards[idx].title, r, g, b);
        drawBoldBitmapString(cx0 + 88.0f, cy1 - 52.0f, GLUT_BITMAP_HELVETICA_12,
                             kEscapeCards[idx].badge, 0.98f, 0.92f, 0.72f);
        glColor3f(0.90f, 0.94f, 0.98f);
        float ty = cy1 - 78.0f;
        drawWrappedBitmapString(cx0 + 88.0f, ty, colW - 104.0f, 17.0f,
                                GLUT_BITMAP_HELVETICA_12,
                                kEscapeCards[idx].body, 0.0f);
      }
      return;
    }

    // Tab 2: 4 cards visuais de Modo Resgate
    const float rowH = (contentY1 - contentY0 - 14.0f) * 0.5f;
    const struct {
      const char *key;
      const char *title;
      const char *badge;
      const char *body;
      float r, g, b;
    } kRescueCards[4] = {{"E / ESQ", "PETISCO CONVENCIONAL",
                          "Ate 5  |  20m  |  2s",
                          "Reduz a velocidade do cachorro em 35% por 2s "
                          "(funciona ate em plataformas).",
                          0.98f, 0.80f, 0.28f},
                         {"T", "BRINQUEDO FAVORITO", "Ate 2  |  20m  |  3s",
                          "Item coletavel especial! Atracao mais longa (-35% "
                          "vel por 3s) sem perder ritmo.",
                          1.00f, 0.44f, 0.64f},
                         {"Q", "CHAMAR PELO NOME", "12m  |  Recarga 12s",
                          "Habilidade direta! Faz o cachorro hesitar por 1s "
                          "sem precisar gastar itens.",
                          0.42f, 0.90f, 0.98f},
                         {"F / DIR", "CAPTURA MANUAL", "Objetivo  |  Antes 40m",
                          "Aproxime-se na mesma faixa/altura sem obstaculo no "
                          "caminho e pressione [F]!",
                          0.34f, 0.98f, 0.64f}};

    for (int idx = 0; idx < 4; ++idx) {
      const int col = idx % 2;
      const int row = idx / 2;
      const float cx0 = contentX0 + static_cast<float>(col) * (colW + 16.0f);
      const float cy1 = contentY1 - static_cast<float>(row) * (rowH + 14.0f);
      const float cy0 = cy1 - rowH;
      const float r = kRescueCards[idx].r;
      const float g = kRescueCards[idx].g;
      const float b = kRescueCards[idx].b;

      drawRoundedRect(cx0, cy0, cx0 + colW, cy1, 12.0f, 0.11f, 0.19f, 0.22f,
                      0.94f);
      drawRoundedRectOutline(cx0, cy0, cx0 + colW, cy1, 12.0f, r, g, b, 0.82f,
                             1.5f);

      drawKeyCap(cx0 + 16.0f, cy1 - 56.0f, cx0 + 82.0f, cy1 - 22.0f,
                 kRescueCards[idx].key, r, g, b);
      drawBoldBitmapString(cx0 + 94.0f, cy1 - 34.0f, GLUT_BITMAP_HELVETICA_18,
                           kRescueCards[idx].title, r, g, b);
      drawBoldBitmapString(cx0 + 94.0f, cy1 - 56.0f, GLUT_BITMAP_HELVETICA_12,
                           kRescueCards[idx].badge, 0.98f, 0.92f, 0.72f);
      glColor3f(0.90f, 0.95f, 0.96f);
      float ty = cy1 - 84.0f;
      drawWrappedBitmapString(cx0 + 18.0f, ty, colW - 36.0f, 17.0f,
                              GLUT_BITMAP_HELVETICA_12, kRescueCards[idx].body,
                              0.0f);
    }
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

    // Resumo de Conquistas & Selecao Atual
    const char *dogLabel = (snapshot.selectedDogName[0] != '\0')
                               ? snapshot.selectedDogName
                               : "Toto";
    std::snprintf(
        line, sizeof(line), "Conquistas: %d/%d  |  Cachorro atual: %s (%s)",
        snapshot.unlockedAchievementCount,
        (snapshot.achievementCount > 0) ? snapshot.achievementCount : 8,
        dogLabel,
        (snapshot.selectedDogBreedName[0] != '\0')
            ? snapshot.selectedDogBreedName
            : "Poodle");
    glColor3f(0.84f, 0.92f, 0.98f);
    drawCenteredBitmapString(
        HudRect(x0 + 24.0f, card.y0 + 18.0f, x1 - 24.0f, card.y0 + 52.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f, line);
    return;
  }

  if (snapshot.menuScreen == MenuScreen::Achievements) {
    drawPillButton(subMenuTopBackRect(card), GLUT_BITMAP_HELVETICA_12,
                   "< Voltar", PillVariant::Ghost, false,
                   hoveredAction == HudHitAction::MenuBack);

    std::snprintf(line, sizeof(line), "CONQUISTAS  (%d / %d DESBLOQUEADAS)",
                  snapshot.unlockedAchievementCount,
                  (snapshot.achievementCount > 0) ? snapshot.achievementCount
                                                  : 8);
    drawCenteredBoldString(
        HudRect(x0 + 100.0f, y1 - 86.0f, x1 - 40.0f, y1 - 56.0f),
        GLUT_BITMAP_HELVETICA_18, -6.0f, line, 0.42f, 0.96f, 0.72f);

    const float gx0 = x0 + 24.0f;
    const float gx1 = x1 - 24.0f;
    const float gy0 = card.y0 + 22.0f;
    const float gy1 = y1 - 96.0f;
    const float colW = (gx1 - gx0 - 16.0f) * 0.5f;
    const float rowH = (gy1 - gy0 - 30.0f) * 0.25f;

    const int count =
        (snapshot.achievementCount < 8) ? snapshot.achievementCount : 8;
    for (int i = 0; i < count; ++i) {
      const int col = i % 2;
      const int row = i / 2;
      const float ax0 = gx0 + static_cast<float>(col) * (colW + 16.0f);
      const float ay1 = gy1 - static_cast<float>(row) * (rowH + 10.0f);
      const float ay0 = ay1 - rowH;
      const HudAchievementSummary &ach = snapshot.achievements[i];
      const bool unlocked = ach.unlocked;

      drawRoundedRect(ax0, ay0, ax0 + colW, ay1, 10.0f,
                      unlocked ? 0.12f : 0.10f, unlocked ? 0.23f : 0.14f,
                      unlocked ? 0.20f : 0.21f, 0.94f);
      drawRoundedRectOutline(ax0, ay0, ax0 + colW, ay1, 10.0f,
                             unlocked ? 0.34f : 0.45f, unlocked ? 0.96f : 0.54f,
                             unlocked ? 0.64f : 0.68f, unlocked ? 0.92f : 0.45f,
                             1.3f);

      drawPawIcon(ax0 + 24.0f, ay1 - 26.0f, 10.0f, unlocked);
      drawBoldBitmapString(ax0 + 46.0f, ay1 - 24.0f, GLUT_BITMAP_HELVETICA_12,
                           ach.title, unlocked ? 0.48f : 0.92f,
                           unlocked ? 0.98f : 0.94f, unlocked ? 0.68f : 0.98f);

      if (unlocked) {
        drawBoldBitmapString(ax0 + colW - 118.0f, ay1 - 24.0f,
                             GLUT_BITMAP_HELVETICA_12, "DESBLOQUEADA", 1.0f,
                             0.88f, 0.34f);
      } else {
        std::snprintf(line, sizeof(line), "%d / %d", ach.progress, ach.target);
        glColor3f(0.76f, 0.84f, 0.94f);
        drawBitmapString(ax0 + colW - 58.0f, ay1 - 24.0f,
                         GLUT_BITMAP_HELVETICA_12, line);
      }

      glColor3f(0.84f, 0.90f, 0.96f);
      drawBitmapString(ax0 + 46.0f, ay1 - 44.0f, GLUT_BITMAP_HELVETICA_12,
                       ach.description);

      const float pbX0 = ax0 + 46.0f;
      const float pbX1 = ax0 + colW - 14.0f;
      const float pbY0 = ay0 + 8.0f;
      const float pbY1 = pbY0 + 8.0f;
      drawFilledRect(pbX0, pbY0, pbX1, pbY1, 0.16f, 0.20f, 0.28f, 0.92f);
      const float ratio = (ach.target > 0)
                              ? clamp(static_cast<float>(ach.progress) /
                                          static_cast<float>(ach.target),
                                      0.0f, 1.0f)
                              : 0.0f;
      if (ratio > 0.005f) {
        drawFilledRect(pbX0, pbY0, pbX0 + (pbX1 - pbX0) * ratio, pbY1,
                       unlocked ? 0.34f : 0.98f, unlocked ? 0.96f : 0.78f,
                       unlocked ? 0.64f : 0.28f, 0.95f);
      }
    }
    return;
  }

  // MenuScreen::Main (modos rapidos clicaveis + JOGAR + 4 opcoes)
  if (snapshot.hasRescueRecord) {
    std::snprintf(
        line, sizeof(line),
        "Fuga: %d pts  |  Resgate: %.2fs  |  Conquistas: %d/%d",
        snapshot.highScore, static_cast<double>(snapshot.rescueBestTime),
        snapshot.unlockedAchievementCount,
        (snapshot.achievementCount > 0) ? snapshot.achievementCount : 8);
  } else {
    std::snprintf(line, sizeof(line),
                  "Fuga: %d pts  |  Resgate: --  |  Conquistas: %d/%d",
                  snapshot.highScore, snapshot.unlockedAchievementCount,
                  (snapshot.achievementCount > 0) ? snapshot.achievementCount
                                                  : 8);
  }
  glColor3f(0.98f, 0.84f, 0.46f);
  drawCenteredBitmapString(HudRect(x0, y1 - 80.0f, x1, y1 - 60.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, line);

  for (int m = 0; m < 2; ++m) {
    const HudRect qRect = mainMenuQuickModeRect(card, m);
    const bool rescue = (m == 1);
    const bool hov = rescue ? (hoveredAction == HudHitAction::MainQuickRescue)
                            : (hoveredAction == HudHitAction::MainQuickEscape);
    const HudRect box(qRect.x0, qRect.y0 + (hov ? 2.0f : 0.0f), qRect.x1,
                      qRect.y1 + (hov ? 2.0f : 0.0f));
    drawRoundedRect(box.x0, box.y0, box.x1, box.y1, 12.0f,
                    rescue ? (hov ? 0.16f : 0.11f) : (hov ? 0.25f : 0.19f),
                    rescue ? (hov ? 0.30f : 0.22f) : (hov ? 0.22f : 0.17f),
                    rescue ? (hov ? 0.26f : 0.20f) : (hov ? 0.15f : 0.13f),
                    0.94f);
    drawRoundedRectOutline(box.x0, box.y0, box.x1, box.y1, 12.0f,
                           rescue ? 0.36f : 1.00f, rescue ? 0.96f : 0.80f,
                           rescue ? 0.64f : 0.30f, hov ? 0.98f : 0.72f,
                           hov ? 1.8f : 1.3f);
    drawCenteredBoldString(
        HudRect(box.x0, box.y1 - 36.0f, box.x1, box.y1 - 12.0f),
        GLUT_BITMAP_HELVETICA_18, -5.0f, rescue ? "MODO RESGATE" : "MODO FUGA",
        rescue ? 0.44f : 1.00f, rescue ? 0.98f : 0.86f, rescue ? 0.68f : 0.38f);
    glColor3f(0.92f, 0.95f, 0.98f);
    drawCenteredBitmapString(
        HudRect(box.x0 + 8.0f, box.y1 - 60.0f, box.x1 - 8.0f, box.y1 - 40.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f,
        rescue ? "Controle a Tutora (Capturar [F])"
               : "Controle o Cachorro (Travessura [E])");
    glColor3f(0.76f, 0.86f, 0.94f);
    drawCenteredBitmapString(
        HudRect(box.x0 + 8.0f, box.y0 + 10.0f, box.x1 - 8.0f, box.y0 + 32.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f,
        rescue ? "Petisco [E] + Brinquedo [T] + [Q]"
               : "Coleira + Botinhas + Superfaro");
  }

  drawPillButton(mainMenuButtonRect(card, 0), GLUT_BITMAP_HELVETICA_18, "JOGAR",
                 PillVariant::Primary, snapshot.menuSelectedOption == 0,
                 hoveredAction == HudHitAction::MainPlay);

  const char *secondaryLabels[4] = {"Instrucoes", "Recordes", "Conquistas",
                                    "Sair"};
  const HudHitAction secondaryActions[4] = {
      HudHitAction::MainInstructions, HudHitAction::MainRecords,
      HudHitAction::MainAchievements, HudHitAction::MainExit};
  for (int i = 0; i < 4; ++i) {
    drawPillButton(mainMenuButtonRect(card, i + 1), GLUT_BITMAP_HELVETICA_12,
                   secondaryLabels[i], PillVariant::Ghost,
                   snapshot.menuSelectedOption == (i + 1),
                   hoveredAction == secondaryActions[i]);
  }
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
    drawBoldBitmapString(textX, topY - 17.0f, GLUT_BITMAP_HELVETICA_12,
                         fx.label, fx.r, fx.g, fx.b);

    std::snprintf(timerBuf, sizeof(timerBuf), "%.1fs",
                  static_cast<double>(fx.remaining));
    const float timerW = static_cast<float>(glutBitmapLength(
        GLUT_BITMAP_HELVETICA_12,
        reinterpret_cast<const unsigned char *>(timerBuf)));
    drawBoldBitmapString(x1 - timerW - 8.0f, topY - 17.0f,
                         GLUT_BITMAP_HELVETICA_12, timerBuf, 0.98f, 0.98f,
                         0.94f);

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
  drawBoldBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_18, line, 1.0f,
                       0.90f, 0.54f);
  if (snapshot.comboMultiplier > 1) {
    char comboTag[24];
    std::snprintf(comboTag, sizeof(comboTag), "%dx", snapshot.comboMultiplier);
    drawRoundedRect(leftX + leftW - 46.0f, ty - 4.0f, leftX + leftW - 10.0f,
                    ty + 15.0f, 7.0f, 0.98f, 0.64f, 0.16f, 0.96f);
    drawCenteredBoldString(HudRect(leftX + leftW - 46.0f, ty - 4.0f,
                                   leftX + leftW - 10.0f, ty + 15.0f),
                           GLUT_BITMAP_HELVETICA_12, -4.0f, comboTag, 0.08f,
                           0.08f, 0.12f, false);
  }
  ty -= 21.0f;

  std::snprintf(line, sizeof(line), "Recorde: %d", snapshot.highScore);
  glColor3f(0.84f, 0.92f, 1.0f);
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Distancia: %.0f m  |  Biscoitos: %d",
                static_cast<double>(snapshot.distanceTraveled),
                snapshot.biscuitsCollected);
  glColor3f(0.95f, 0.93f, 0.84f);
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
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
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);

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
      drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f,
                       GLUT_BITMAP_HELVETICA_12, "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f,
                     0.30f, 0.88f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f,
                      0.98f, 0.95f);
      glColor3f(0.42f, 0.98f, 1.0f);
      drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f,
                       GLUT_BITMAP_HELVETICA_12, "[F4] PISTA VERTICAL DEBUG");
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
  drawBitmapString(barPanelX + 12.0f, barPanelTop - 19.0f,
                   GLUT_BITMAP_HELVETICA_12, line);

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
    drawCenteredBitmapString(
        HudRect(alertX, alertBottom, alertX + alertW, toastTop),
        GLUT_BITMAP_HELVETICA_12, -4.0f, line);
    toastTop = alertBottom - 6.0f;
  } else if (snapshot.recoveryFeedbackTimer > 0.0f) {
    const float toastW = 240.0f;
    const float toastX = (w - toastW) * 0.5f;
    const float toastBottom = toastTop - 22.0f;
    drawRoundedRect(toastX, toastBottom, toastX + toastW, toastTop, 8.0f, 0.14f,
                    0.52f, 0.30f, 0.88f);
    glColor3f(0.92f, 1.0f, 0.94f);
    drawCenteredBitmapString(
        HudRect(toastX, toastBottom, toastX + toastW, toastTop),
        GLUT_BITMAP_HELVETICA_12, -4.0f, "Tolerancia restaurada!");
    toastTop = toastBottom - 6.0f;
  } else if (snapshot.comboBannerTimer > 0.0f &&
             snapshot.comboBannerText[0] != '\0') {
    const float cbW = 236.0f;
    const float cbX = (w - cbW) * 0.5f;
    const float cbBot = toastTop - 22.0f;
    drawRoundedRect(cbX, cbBot, cbX + cbW, toastTop, 8.0f, 0.92f, 0.56f, 0.14f,
                    0.92f);
    glColor3f(0.08f, 0.08f, 0.12f);
    drawCenteredBoldString(
        HudRect(cbX, cbBot, cbX + cbW, toastTop), GLUT_BITMAP_HELVETICA_12,
        -4.0f, snapshot.comboBannerText, 0.08f, 0.08f, 0.12f, false);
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
    drawCenteredBitmapString(HudRect(evX, evBot, evX + evW, toastTop),
                             GLUT_BITMAP_HELVETICA_12, -4.0f,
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
    drawPillButton(actRect, GLUT_BITMAP_HELVETICA_12, line,
                   PillVariant::Primary, true, hovAct, true);
  } else if (snapshot.mischiefReady) {
    drawPillButton(actRect, GLUT_BITMAP_HELVETICA_12, "[E] TRAVESSURA!",
                   PillVariant::Primary, true, hovAct, false);
  } else {
    std::snprintf(line, sizeof(line), "[E] Travessura %.0f%%",
                  static_cast<double>(snapshot.energy));
    drawPillButton(actRect, GLUT_BITMAP_HELVETICA_12, line,
                   PillVariant::Secondary, false, hovAct, false);
  }

  // 4. Bandeja destacada de power-ups/efeitos ativos no topo central (com icone e barra regressiva)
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
  drawBoldBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_18, line, 0.48f,
                       0.98f, 0.72f);
  ty -= 21.0f;

  if (snapshot.hasRescueRecord) {
    std::snprintf(line, sizeof(line), "Melhor Tempo: %.2fs",
                  static_cast<double>(snapshot.rescueBestTime));
  } else {
    std::snprintf(line, sizeof(line), "Melhor Tempo: --");
  }
  glColor3f(0.84f, 0.92f, 1.0f);
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Distancia: %.0f m",
                static_cast<double>(snapshot.distanceTraveled));
  glColor3f(0.94f, 0.96f, 0.98f);
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);
  ty -= 18.0f;

  std::snprintf(line, sizeof(line), "Petiscos: %d coletados | %d usados",
                snapshot.treatsCollectedTotal, snapshot.treatsUsedTotal);
  glColor3f(0.98f, 0.84f, 0.46f);
  drawBitmapString(leftX + 12.0f, ty, GLUT_BITMAP_HELVETICA_12, line);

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
      drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f,
                       GLUT_BITMAP_HELVETICA_12, "[F5] PISTA TRAMPOLIM DEBUG");
    } else {
      drawFilledRect(leftX, badgeBottom, leftX + leftW, badgeTop, 0.08f, 0.24f,
                     0.30f, 0.88f);
      drawRectOutline(leftX, badgeBottom, leftX + leftW, badgeTop, 0.26f, 0.94f,
                      0.98f, 0.95f);
      glColor3f(0.42f, 0.98f, 1.0f);
      drawBitmapString(leftX + 10.0f, badgeBottom + 6.0f,
                       GLUT_BITMAP_HELVETICA_12, "[F4] PISTA VERTICAL DEBUG");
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
                           GLUT_BITMAP_HELVETICA_18, -5.0f,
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
    drawBitmapString(midX + 12.0f, midTop - 20.0f, GLUT_BITMAP_HELVETICA_12,
                     line);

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
    drawCenteredBitmapString(
        HudRect(alertX, alertBottom, alertX + alertW, bannerTop),
        GLUT_BITMAP_HELVETICA_12, -4.0f, line);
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
    drawCenteredBitmapString(HudRect(msgX, msgBottom, msgX + msgW, bannerTop),
                             GLUT_BITMAP_HELVETICA_12, -4.0f,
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
        GLUT_BITMAP_HELVETICA_12, -4.0f, btnTitles[i], ready ? 0.98f : 0.84f,
        ready ? 0.98f : 0.88f, ready ? 0.90f : 0.94f);
    drawCenteredBoldString(
        HudRect(rBox.x0, rBox.y0 + 6.0f, rBox.x1, rBox.y0 + 28.0f),
        GLUT_BITMAP_HELVETICA_12, -4.0f, btnSub[i], ready ? 0.42f : 0.72f,
        ready ? 0.98f : 0.78f, ready ? 0.64f : 0.86f);
  }

  // 4. Bandeja destacada de efeitos ativos + Onboarding + widget superior direito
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

  drawBoldBitmapString(card.x0 + 14.0f, card.y1 - 22.0f,
                       GLUT_BITMAP_HELVETICA_12, title, 0.44f, 0.94f, 0.98f);
  glColor3f(0.96f, 0.96f, 0.98f);
  drawBitmapString(card.x0 + 14.0f, card.y0 + 20.0f, GLUT_BITMAP_HELVETICA_12,
                   cue);

  drawPillButton(playOnboardingSkipRect(width, height),
                 GLUT_BITMAP_HELVETICA_12, "[TAB] Pular",
                 PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::PlaySkipOnboarding);
}

void HUD::drawVulnerabilityAndPursuitWidget(const DebugHudSnapshot &snapshot,
                                            int width, int height,
                                            HudHitAction hoveredAction) {
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);

  // Botao interativo de Pausa destacado no canto superior direito
  const HudRect pauseBtn = playPauseButtonRect(width, height);
  drawPillButton(pauseBtn, GLUT_BITMAP_HELVETICA_12, "[P] Pausa",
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
  drawBitmapString(x0 + 70.0f, top - 24.0f, GLUT_BITMAP_HELVETICA_12, line);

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
    if (snapshot.dogEscapeDanger) {
      std::snprintf(line, sizeof(line), "FUGA IMINENTE! %.1f / %.0fm",
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      glColor3f(1.0f, 0.32f, 0.26f);
    } else {
      std::snprintf(line, sizeof(line), "Cachorro: %.1f / %.0fm",
                    static_cast<double>(clampedDist),
                    static_cast<double>(snapshot.maxEscapeDistance));
      glColor3f(0.94f, 0.90f, 0.74f);
    }
    drawBitmapString(x0 + 12.0f, y0 + 23.0f, GLUT_BITMAP_HELVETICA_12, line);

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
    drawBitmapString(x0 + 12.0f, y0 + 23.0f, GLUT_BITMAP_HELVETICA_12, line);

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
    drawCenteredBoldString(mToast, GLUT_BITMAP_HELVETICA_12, -4.0f,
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
                             int height, HudHitAction hoveredAction) {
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

    std::snprintf(line, sizeof(line), "Recorde: %d  |  Melhor combo: %dx (%d)",
                  snapshot.highScore, snapshot.maxComboMultiplier,
                  snapshot.maxComboCount);
    glColor3f(0.82f, 0.92f, 1.0f);
    drawBitmapString(x0 + 28.0f, sy, GLUT_BITMAP_HELVETICA_12, line);

    if (snapshot.isNewRecord) {
      drawBoldBitmapString(x0 + 280.0f, y1 - 114.0f, GLUT_BITMAP_HELVETICA_18,
                           "NOVO RECORDE!", 0.32f, 0.98f, 0.58f);
    }
  }

  drawMissionListBox(snapshot, x0 + 24.0f, card.y0 + 68.0f, x1 - 24.0f,
                     card.y0 + 162.0f);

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
    drawBoldBitmapString(x0 + 280.0f, y1 - 96.0f, GLUT_BITMAP_HELVETICA_18,
                         "NOVO RECORDE!", 1.0f, 0.88f, 0.28f);
  }

  drawMissionListBox(snapshot, x0 + 24.0f, card.y0 + 68.0f, x1 - 24.0f,
                     card.y0 + 162.0f);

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

  char cue[160];
  float cr = 0.98f;
  float cg = 0.94f;
  float cb = 0.82f;
  if (t < config::kIntroPhase1WalkEnd) {
    std::snprintf(cue, sizeof(cue), "%s passeia com %s na coleira...",
                  ownerName, dogName);
  } else if (t < config::kIntroPhase2AttentionEnd) {
    std::snprintf(cue, sizeof(cue), "Olhe! Uma borboleta voou bem perto do %s!",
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
    std::snprintf(cue, sizeof(cue), "Corra e resgate o %s!", dogName);
    cr = 0.44f;
    cg = 0.98f;
    cb = 0.66f;
  } else {
    std::snprintf(cue, sizeof(cue), "Fuja pela vizinhanca!");
    cr = 0.98f;
    cg = 0.86f;
    cb = 0.38f;
  }

  drawBoldBitmapString(22.0f, barHeight * 0.5f - 5.0f, GLUT_BITMAP_HELVETICA_18,
                       cue, cr, cg, cb);

  drawPillButton(introSkipButtonRect(width), GLUT_BITMAP_HELVETICA_12,
                 "Pular >>", PillVariant::Secondary, false,
                 hoveredAction == HudHitAction::IntroSkip);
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
  const int tw =
      glutBitmapLength(GLUT_BITMAP_HELVETICA_12,
                       reinterpret_cast<const unsigned char *>(keyText));
  const float tx = 0.5f * (x0 + x1) - static_cast<float>(tw) * 0.5f;
  const float ty = 0.5f * (y0 + y1) - 4.0f;
  glColor3f(0.98f, 0.98f, 1.0f);
  const int ix = static_cast<int>(std::floor(tx + 0.5f));
  const int iy = static_cast<int>(std::floor(ty + 0.5f));
  glRasterPos2i(ix, iy);
  for (const char *p = keyText; *p != '\0'; ++p) {
    glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12,
                        static_cast<unsigned char>(*p));
  }
}

void drawMissionListBox(const DebugHudSnapshot &snapshot, float x0, float y0,
                        float x1, float y1) {
  drawRoundedRect(x0, y0, x1, y1, 10.0f, 0.10f, 0.14f, 0.22f, 0.90f);
  drawRoundedRectOutline(x0, y0, x1, y1, 10.0f, 0.44f, 0.78f, 0.92f, 0.55f,
                         1.2f);
  drawBoldBitmapString(x0 + 12.0f, y1 - 16.0f, GLUT_BITMAP_HELVETICA_12,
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
    const int ix = static_cast<int>(std::floor(x0 + 12.0f + 0.5f));
    const int iy = static_cast<int>(std::floor(ry + 0.5f));
    glRasterPos2i(ix, iy);
    for (const char *p = row; *p != '\0'; ++p) {
      glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12,
                          static_cast<unsigned char>(*p));
    }
    ry -= 18.0f;
  }
}

} // namespace paw
