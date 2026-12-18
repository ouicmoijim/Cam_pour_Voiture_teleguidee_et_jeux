#include "sprites/SpriteRenderer.h"
#include "vision/CameraModel.h"
#include "vision/GroundDetection.h"
#include "core/Color.h"
#include "core/FastMath.h"
#include <math.h>

namespace SpriteRenderer {

// Composition d'un texel de sprite sur un pixel destination.
static inline void plot(uint16_t* dst, uint16_t col, uint8_t a8, const SpriteLook& L) {
  if (!a8) return;
  uint32_t a = ((uint32_t)a8 * L.alpha + 128) >> 8;   // 0..32
  if (!a) return;
  if (L.brightness != 256) col = color::scale(col, L.brightness);
  if (L.fog) col = color::blend(col, L.fogColor, L.fog);
  *dst = color::blend(*dst, col, a);
}

void drawScaled(Canvas& c, const SpriteFrameView& f, int x, int y, int dw, int dh, const SpriteLook& L) {
  if (!f.ok() || dw <= 0 || dh <= 0) return;
  int x0 = fm::maxv(x, 0), x1 = fm::minv(x + dw, c.w);
  int y0 = fm::maxv(y, 0), y1 = fm::minv(y + dh, c.h);
  if (x0 >= x1 || y0 >= y1) return;
  // pas en virgule fixe 16.16, échantillonnage au plus proche (net, pixel art)
  const uint32_t stepX = ((uint32_t)f.w << 16) / (uint32_t)dw;
  const uint32_t stepY = ((uint32_t)f.h << 16) / (uint32_t)dh;
  for (int yy = y0; yy < y1; ++yy) {
    int sy = (int)(((uint32_t)(yy - y) * stepY + (stepY >> 1)) >> 16);
    if (sy >= f.h) sy = f.h - 1;
    const uint16_t* srow = f.color + sy * f.w;
    const uint8_t* arow = f.alpha + sy * f.w;
    uint16_t* drow = c.row(yy);
    uint32_t sxF = (uint32_t)(x0 - x) * stepX + (stepX >> 1);
    for (int xx = x0; xx < x1; ++xx, sxF += stepX) {
      int sx = (int)(sxF >> 16);
      if (sx >= f.w) sx = f.w - 1;
      if (L.flipX) sx = f.w - 1 - sx;
      plot(drow + xx, srow[sx], arow[sx], L);
    }
  }
}

void drawShadow(Canvas& c, const CameraModel& cam, float x, float z, float r, uint8_t alpha) {
  float u, v, d, uL, vL, uR, vR, uN, vN, uF, vF;
  if (!cam.groundToImage(x, z, u, v, d)) return;
  if (!cam.groundToImage(x - r, z, uL, vL, d) || !cam.groundToImage(x + r, z, uR, vR, d)) return;
  if (!cam.groundToImage(x, z - r * 0.6f, uN, vN, d) || !cam.groundToImage(x, z + r * 0.6f, uF, vF, d)) return;
  int rx = (int)fabsf((uR - uL) * 0.5f), ry = (int)fmaxf(1.f, fabsf((vN - vF) * 0.5f));
  if (rx < 1) return;
  // ombre douce : halo clair + cœur plus sombre
  gfx::fillEllipse(c, (int)u, (int)v, rx, ry, color::pal::INK, alpha / 2);
  gfx::fillEllipse(c, (int)u, (int)v, rx * 2 / 3, fm::maxv(1, ry * 2 / 3), color::pal::INK, alpha / 2);
}

ScreenRect drawBillboard(Canvas& c, const CameraModel& cam, const AnimatedSprite& spr, int frame,
                         float x, float z, float worldH, float lift, const SpriteLook& L) {
  ScreenRect r;
  float u, v, depth;
  if (!cam.groundToImage(x, z, u, v, depth)) return r;
  float ppm = cam.fx() / depth;              // pixels par mètre à cette distance
  float sc = worldH * ppm / (float)spr.h;    // échelle texel → pixel
  int dh = (int)(spr.h * sc + 0.5f), dw = (int)(spr.w * sc + 0.5f);
  if (dh < 2 || dh > 3 * c.h) return r;
  r.x = (int)(u - spr.anchorX * sc);
  r.y = (int)(v - lift * ppm - spr.anchorY * sc);
  r.w = dw;
  r.h = dh;
  if (r.x >= c.w || r.y >= c.h || r.x + dw <= 0 || r.y + dh <= 0) return r;
  drawScaled(c, spr.frame(frame), r.x, r.y, dw, dh, L);
  r.visible = true;
  return r;
}

// Homographie inverse par rangée : la rangée v est à distance z constante et
// x = (u − cx)·k. Les coordonnées texture sont donc LINÉAIRES en u sur une
// rangée → 2 additions par pixel.
ScreenRect drawDecal(Canvas& c, const CameraModel& cam, const SpriteFrameView& f, float X, float Z,
                     float size, float rot, const SpriteLook& L, const GroundResult* g) {
  ScreenRect r;
  if (!f.ok()) return r;
  const float cr = cosf(rot), sr = sinf(rot), hs = size * 0.5f;
  float umin = 1e9f, umax = -1e9f, vmin = 1e9f, vmax = -1e9f;
  const float cs[4][2] = {{-hs, -hs}, {hs, -hs}, {hs, hs}, {-hs, hs}};
  for (int i = 0; i < 4; ++i) {
    float wx = X + cr * cs[i][0] - sr * cs[i][1];
    float wz = Z + sr * cs[i][0] + cr * cs[i][1];
    float u, v, d;
    if (!cam.groundToImage(wx, wz, u, v, d)) return r;
    umin = fminf(umin, u); umax = fmaxf(umax, u);
    vmin = fminf(vmin, v); vmax = fmaxf(vmax, v);
  }
  int y0 = fm::maxv((int)vmin, (int)ceilf(cam.horizonV()) + 1);
  y0 = fm::maxv(y0, 0);
  int y1 = fm::minv((int)vmax + 1, c.h - 1);
  int x0 = fm::maxv((int)umin, 0), x1 = fm::minv((int)umax + 1, c.w - 1);
  if (x0 > x1 || y0 > y1) return r;
  r = {x0, y0, x1 - x0 + 1, y1 - y0 + 1, true};

  const float invS = 1.f / size;
  for (int y = y0; y <= y1; ++y) {
    float zr, k;
    if (!cam.rowToGround((float)y + 0.5f, zr, k)) continue;
    float dz = zr - Z;
    float xg0 = ((float)x0 + 0.5f - cam.cx()) * k;
    float dx0 = xg0 - X;
    // repère local du décalque (rotation inverse)
    float lx = cr * dx0 + sr * dz, lz = -sr * dx0 + cr * dz;
    float sx = (lx * invS + 0.5f) * f.w, sy = (0.5f - lz * invS) * f.h;
    float dsx = cr * k * invS * f.w, dsy = sr * k * invS * f.h;   // ∂/∂u
    int32_t fsx = (int32_t)(sx * 65536.f), fsy = (int32_t)(sy * 65536.f);
    int32_t fdx = (int32_t)(dsx * 65536.f), fdy = (int32_t)(dsy * 65536.f);
    uint16_t* drow = c.row(y);
    for (int x = x0; x <= x1; ++x, fsx += fdx, fsy += fdy) {
      int tx = fsx >> 16, ty = fsy >> 16;
      if ((unsigned)tx >= (unsigned)f.w || (unsigned)ty >= (unsigned)f.h || fsx < 0 || fsy < 0) continue;
      if (g && !g->pixelIsGround(x, y)) continue;     // caché par un obstacle
      int i = ty * f.w + (L.flipX ? f.w - 1 - tx : tx);
      plot(drow + x, f.color[i], f.alpha[i], L);
    }
  }
  return r;
}

}  // namespace SpriteRenderer
