#include "core/Gfx.h"
#include "core/Color.h"
#include "core/Font5x7.h"
#include "core/FastMath.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

namespace gfx {

using fm::clamp;

// --------------------------------------------------------------- Lignes ----
void hline(Canvas& c, int x0, int x1, int y, uint16_t col, uint8_t a) {
  if ((unsigned)y >= (unsigned)c.h || a == 0) return;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (x1 < 0 || x0 >= c.w) return;
  x0 = clamp(x0, 0, c.w - 1);
  x1 = clamp(x1, 0, c.w - 1);
  uint16_t* p = c.row(y) + x0;
  int n = x1 - x0 + 1;
  if (a >= 32) {
    for (int i = 0; i < n; ++i) p[i] = col;
  } else {
    for (int i = 0; i < n; ++i) p[i] = color::blend(p[i], col, a);
  }
}

void vline(Canvas& c, int x, int y0, int y1, uint16_t col, uint8_t a) {
  if ((unsigned)x >= (unsigned)c.w || a == 0) return;
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  y0 = clamp(y0, 0, c.h - 1);
  y1 = clamp(y1, 0, c.h - 1);
  for (int y = y0; y <= y1; ++y) {
    uint16_t* p = c.row(y) + x;
    *p = (a >= 32) ? col : color::blend(*p, col, a);
  }
}

void fillRect(Canvas& c, int x, int y, int w, int h, uint16_t col, uint8_t a) {
  if (w <= 0 || h <= 0) return;
  int y0 = fm::maxv(y, 0), y1 = fm::minv(y + h, c.h);
  for (int yy = y0; yy < y1; ++yy) hline(c, x, x + w - 1, yy, col, a);
}

void rect(Canvas& c, int x, int y, int w, int h, int t, uint16_t col) {
  fillRect(c, x, y, w, t, col);
  fillRect(c, x, y + h - t, w, t, col);
  fillRect(c, x, y + t, t, h - 2 * t, col);
  fillRect(c, x + w - t, y + t, t, h - 2 * t, col);
}

// Retrait horizontal d'un coin arrondi pour la rangée yy (0..h-1).
static inline int cornerInset(int yy, int h, int r) {
  int d = -1;
  if (yy < r) d = r - yy;
  else if (yy >= h - r) d = yy - (h - r) + 1;
  if (d < 0) return 0;
  float dy = (float)d - 0.5f;
  float dx = sqrtf(fm::maxv(0.f, (float)(r * r) - dy * dy));
  return r - (int)(dx + 0.5f);
}

static void roundRectRows(Canvas& c, int x, int y, int w, int h, int r, uint16_t top, uint16_t bot,
                          int splitY, uint8_t a) {
  if (w <= 0 || h <= 0) return;
  r = fm::minv(r, fm::minv(w, h) / 2);
  for (int yy = 0; yy < h; ++yy) {
    int in = cornerInset(yy, h, r);
    hline(c, x + in, x + w - 1 - in, y + yy, (y + yy < splitY) ? top : bot, a);
  }
}

void fillRoundRect(Canvas& c, int x, int y, int w, int h, int r, uint16_t col, uint8_t a) {
  roundRectRows(c, x, y, w, h, r, col, col, y, a);
}

void panel(Canvas& c, int x, int y, int w, int h, int r, uint16_t top, uint16_t bottom,
           uint16_t outline, int ow, uint8_t a) {
  roundRectRows(c, x, y, w, h, r, outline, outline, y, a);
  int ix = x + ow, iy = y + ow, iw = w - 2 * ow, ih = h - 2 * ow;
  roundRectRows(c, ix, iy, iw, ih, fm::maxv(1, r - ow), top, bottom, iy + ih / 2, a);
  // reflet brillant en haut (look plastique / jouet)
  int hr = fm::maxv(1, r - ow - 1);
  hline(c, ix + hr, ix + iw - 1 - hr, iy + 1, color::pal::WHITE, a >= 32 ? 14 : a / 2);
  hline(c, ix + hr + 1, ix + iw - 2 - hr, iy + 2, color::pal::WHITE, a >= 32 ? 7 : a / 4);
}

// -------------------------------------------------------------- Cercles ----
void fillCircle(Canvas& c, int cx, int cy, int r, uint16_t col, uint8_t a) {
  fillEllipse(c, cx, cy, r, r, col, a);
}

void fillEllipse(Canvas& c, int cx, int cy, int rx, int ry, uint16_t col, uint8_t a) {
  if (rx <= 0 || ry <= 0) return;
  float ry2 = (ry + 0.5f) * (ry + 0.5f);
  for (int dy = -ry; dy <= ry; ++dy) {
    int y = cy + dy;
    if ((unsigned)y >= (unsigned)c.h) continue;
    float k = 1.f - (float)(dy * dy) / ry2;
    if (k <= 0.f) continue;
    int dx = (int)((rx + 0.5f) * sqrtf(k));
    hline(c, cx - dx, cx + dx, y, col, a);
  }
}

void ring(Canvas& c, int cx, int cy, int rOut, int rIn, uint16_t col, uint8_t a) {
  float ro2 = (rOut + 0.5f) * (rOut + 0.5f), ri2 = (rIn + 0.5f) * (rIn + 0.5f);
  for (int dy = -rOut; dy <= rOut; ++dy) {
    int y = cy + dy;
    if ((unsigned)y >= (unsigned)c.h) continue;
    float d2 = (float)(dy * dy);
    int xo = (int)sqrtf(fm::maxv(0.f, ro2 - d2));
    if (d2 >= ri2) {
      hline(c, cx - xo, cx + xo, y, col, a);
    } else {
      int xi = (int)sqrtf(ri2 - d2);
      hline(c, cx - xo, cx - xi, y, col, a);
      hline(c, cx + xi, cx + xo, y, col, a);
    }
  }
}

void arc(Canvas& c, int cx, int cy, int rIn, int rOut, float a0, float a1, uint16_t col, uint8_t a) {
  int x0 = fm::maxv(cx - rOut, 0), x1 = fm::minv(cx + rOut, c.w - 1);
  int y0 = fm::maxv(cy - rOut, 0), y1 = fm::minv(cy + rOut, c.h - 1);
  float ro2 = (float)(rOut * rOut), ri2 = (float)(rIn * rIn);
  for (int y = y0; y <= y1; ++y) {
    float dy = (float)(y - cy);
    uint16_t* p = c.row(y);
    for (int x = x0; x <= x1; ++x) {
      float dx = (float)(x - cx);
      float d2 = dx * dx + dy * dy;
      if (d2 > ro2 || d2 < ri2) continue;
      float ang = atan2f(dy, dx) * 57.2957795f;
      while (ang < a0) ang += 360.f;
      while (ang >= a0 + 360.f) ang -= 360.f;
      if (ang <= a1) p[x] = (a >= 32) ? col : color::blend(p[x], col, a);
    }
  }
}

// ---------------------------------------------------- Lignes et polygones --
void line(Canvas& c, int x0, int y0, int x1, int y1, uint16_t col, uint8_t a) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (int guard = 0; guard < 4096; ++guard) {
    if (c.inside(x0, y0)) {
      uint16_t* p = c.row(y0) + x0;
      *p = (a >= 32) ? col : color::blend(*p, col, a);
    }
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void fillTriangle(Canvas& c, float x0, float y0, float x1, float y1, float x2, float y2,
                  uint16_t col, uint8_t a) {
  // tri par y croissant
  if (y0 > y1) { float t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
  if (y1 > y2) { float t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
  if (y0 > y1) { float t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
  int ys = fm::maxv((int)ceilf(y0 - 0.5f), 0);
  int ye = fm::minv((int)floorf(y2 - 0.5f), c.h - 1);
  if (y2 - y0 < 1e-4f) return;
  for (int y = ys; y <= ye; ++y) {
    float fy = (float)y + 0.5f;
    float xa = x0 + (x2 - x0) * (fy - y0) / (y2 - y0);
    float xb;
    if (fy < y1) xb = (y1 - y0 < 1e-4f) ? x1 : x0 + (x1 - x0) * (fy - y0) / (y1 - y0);
    else         xb = (y2 - y1 < 1e-4f) ? x1 : x1 + (x2 - x1) * (fy - y1) / (y2 - y1);
    if (xa > xb) { float t = xa; xa = xb; xb = t; }
    hline(c, (int)ceilf(xa - 0.5f), (int)floorf(xb - 0.5f), y, col, a);
  }
}

void thickLine(Canvas& c, float x0, float y0, float x1, float y1, float th, uint16_t col, uint8_t a) {
  float dx = x1 - x0, dy = y1 - y0;
  float len = sqrtf(dx * dx + dy * dy);
  if (len < 1e-3f) { fillCircle(c, (int)x0, (int)y0, (int)(th * 0.5f), col, a); return; }
  float nx = -dy / len * th * 0.5f, ny = dx / len * th * 0.5f;
  fillTriangle(c, x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, col, a);
  fillTriangle(c, x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, col, a);
}

void star(Canvas& c, float cx, float cy, float rOut, float rIn, int n, float rotDeg, uint16_t col) {
  float step = 3.14159265f / (float)n;
  float rot = rotDeg * 0.0174532925f - 1.5707963f;
  for (int i = 0; i < 2 * n; ++i) {
    float a0 = rot + step * i, a1 = rot + step * (i + 1);
    float r0 = (i & 1) ? rIn : rOut, r1 = (i & 1) ? rOut : rIn;
    fillTriangle(c, cx, cy, cx + r0 * cosf(a0), cy + r0 * sinf(a0), cx + r1 * cosf(a1), cy + r1 * sinf(a1), col);
  }
}

void checker(Canvas& c, int x, int y, int w, int h, int cell, int offset, uint16_t c1, uint16_t c2) {
  int y0 = fm::maxv(y, 0), y1 = fm::minv(y + h, c.h);
  int x0 = fm::maxv(x, 0), x1 = fm::minv(x + w, c.w);
  for (int yy = y0; yy < y1; ++yy) {
    uint16_t* p = c.row(yy);
    int ry = (yy - y) / cell;
    for (int xx = x0; xx < x1; ++xx) {
      int rx = (xx - x + offset) / cell;
      p[xx] = ((rx + ry) & 1) ? c2 : c1;
    }
  }
}

// ---------------------------------------------------------------- Texte ----
int textHeight(float s) { return (int)lrintf(font::GLYPH_H * s); }

int textWidth(const char* s, float scale, float spacing) {
  int n = (int)strlen(s);
  if (n == 0) return 0;
  return (int)lrintf(((float)(n * font::ADVANCE - 1) + spacing * (float)(n - 1)) * scale);
}

// Dessine les blocs d'une chaîne. grow > 0 = passe de contour (blocs élargis).
static void textPass(Canvas& c, float x, int y, const char* s, float sc, float spacing, int grow,
                     uint16_t top, uint16_t bot) {
  float pen = x;
  for (const char* q = s; *q; ++q) {
    const uint8_t* g = font::glyph(*q);
    for (int i = 0; i < font::GLYPH_W; ++i) {
      uint8_t bits = g[i];
      if (!bits) continue;
      int bx0 = (int)lrintf(pen + i * sc), bx1 = (int)lrintf(pen + (i + 1) * sc);
      for (int j = 0; j < font::GLYPH_H; ++j) {
        if (!((bits >> j) & 1)) continue;
        int by0 = y + (int)lrintf(j * sc), by1 = y + (int)lrintf((j + 1) * sc);
        fillRect(c, bx0 - grow, by0 - grow, bx1 - bx0 + 2 * grow, by1 - by0 + 2 * grow, j < 4 ? top : bot);
      }
    }
    pen += (font::ADVANCE + spacing) * sc;
  }
}

void text(Canvas& c, int x, int y, const char* s, const TextStyle& st, Align al) {
  int w = textWidth(s, st.scale, st.spacing);
  float fx = (float)x;
  if (al == Align::Center) fx -= w * 0.5f;
  else if (al == Align::Right) fx -= (float)w;
  if (st.shadow) textPass(c, fx + st.shadow, y + st.shadow, s, st.scale, st.spacing, st.outlineW, st.outline, st.outline);
  if (st.outlineW) textPass(c, fx, y, s, st.scale, st.spacing, st.outlineW, st.outline, st.outline);
  textPass(c, fx, y, s, st.scale, st.spacing, 0, st.top, st.bottom);
}

}  // namespace gfx
