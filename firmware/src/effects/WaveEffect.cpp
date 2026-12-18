#include "effects/WaveEffect.h"
#include "core/FastMath.h"
#include "core/Color.h"
#include <math.h>

using namespace cfg;

void WaveEffect::prepare(uint32_t now, float I) {
  const float t = now * 0.001f;
  const int R = fm::minv(lut_->maxRadius(), MAX_R - 1);
  const float k = fm::TWO_PI_F * frequency;
  const float swirlNow = swirl * I * sinf(t * 0.9f);       // le tourbillon change de sens
  for (int r = 0; r <= R; ++r) {
    float rho = (float)r / (float)R;
    float inner = (1.f - rho) * (1.f - rho);
    float ang = swirlNow * inner + amplitude * I * sinf(r * k - t * speed);
    dAng_[r] = (int16_t)lrintf(ang);
    float dr = (float)r * 16.f * pulse * I * sinf(r * k * 0.5f - t * speed * 0.8f);
    dRad_[r] = (int16_t)lrintf(dr);
  }
  for (int r = R + 1; r < MAX_R; ++r) { dAng_[r] = dAng_[R]; dRad_[r] = 0; }
  for (int y = 0; y < FRAME_H; ++y)
    wob_[y] = (int8_t)lrintf(wobble * I * sinf(y * 0.05f + t * speed * 1.3f));
  ghost_ = FX_WAVE_GHOST && I > 0.4f;
  ghostAng_ = (int16_t)lrintf(14.f * I * sinf(t * 2.1f));
}

void WaveEffect::renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) {
  const int cx = lut_->cx(), cy = lut_->cy();
  for (int y = y0; y < y1; ++y) {
    const PolarPx* lr = lut_->row(y);
    uint16_t* out = dst + y * FRAME_W;
    const int wob = wob_[y];
    for (int x = 0; x < FRAME_W; ++x) {
      const int ri = lr[x].rQ4 >> 4;
      const int ang = lr[x].angle + dAng_[ri];
      const int32_t rr = (int32_t)lr[x].rQ4 + dRad_[ri];
      int sx = cx + ((rr * fm::cosQ15(ang)) >> 19) + wob;
      int sy = cy + ((rr * fm::sinQ15(ang)) >> 19);
      sx = fm::clamp(sx, 0, FRAME_W - 1);
      sy = fm::clamp(sy, 0, FRAME_H - 1);
      uint16_t p = src[sy * FRAME_W + sx];
      if (ghost_) {
        const int a2 = ang + ghostAng_;
        int gx = fm::clamp(cx + (int)((rr * fm::cosQ15(a2)) >> 19) - wob, 0, FRAME_W - 1);
        int gy = fm::clamp(cy + (int)((rr * fm::sinQ15(a2)) >> 19), 0, FRAME_H - 1);
        p = color::half(p, src[gy * FRAME_W + gx]);
      }
      out[x] = p;
    }
  }
}

void WaveEffect::post(Canvas& c, uint32_t now, float I) {
  if (I < 0.3f) return;
  // étoiles d'étourdissement qui tournent en ellipse au-dessus du centre
  const float t = now * 0.004f;
  const int n = 5;
  for (int i = 0; i < n; ++i) {
    float a = t + i * fm::TWO_PI_F / n;
    float x = c.w * 0.5f + cosf(a) * c.w * 0.22f;
    float y = c.h * 0.20f + sinf(a) * c.h * 0.05f;
    float sz = 5.f + 3.f * (sinf(a) + 1.f) * I;
    uint16_t col = (i & 1) ? color::pal::YELLOW : color::pal::WHITE;
    gfx::star(c, x, y, sz + 1.5f, (sz + 1.5f) * 0.45f, 5, a * 57.3f, color::pal::INK);
    gfx::star(c, x, y, sz, sz * 0.45f, 5, a * 57.3f, col);
  }
}
