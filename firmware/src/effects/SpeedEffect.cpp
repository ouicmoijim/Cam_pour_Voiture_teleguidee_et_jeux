#include "effects/SpeedEffect.h"
#include "core/Color.h"
#include <math.h>

using namespace cfg;

void SpeedEffect::prepare(uint32_t now, float I) {
  const int R = fm::minv(lut_->maxRadius(), MAX_R - 1);
  const float s = bulge * I;
  for (int r = 0; r < MAX_R; ++r) {
    float rho = fm::minv((float)r / (float)R, 1.f);
    float k = 1.f - s * (1.f - rho * rho);
    k_[r] = (int32_t)(k * 4096.f);
    // flou radial : 2e échantillon plus près du centre, seulement en périphérie
    float b = rho > 0.45f ? blur * I * powf((rho - 0.45f) / 0.55f, 2.f) : 0.f;
    kBlur_[r] = (b >= 1.f && r > 0) ? (int32_t)((k - b / (float)r) * 4096.f) : 0;
    float v = vignette * I * rho * rho * rho;
    vig_[r] = (uint8_t)fm::clamp((int)(v * 32.f), 0, 32);
  }

  // Lignes de vitesse : naissent vers le milieu, accélèrent vers les bords.
  float dt = lastMs_ ? fm::minv((now - lastMs_) * 0.001f, 0.1f) : 0.f;
  lastMs_ = now;
  for (int i = 0; i < FX_SPEED_LINES; ++i) {
    Line& l = lines_[i];
    if (!l.alive || l.rho > 1.15f) {
      l.alive = rng_.chance(0.3f + 0.7f * I);
      l.angle = rng_.uniform(0.f, fm::TWO_PI_F);
      l.rho = rng_.uniform(0.30f, 0.65f);
      l.len = rng_.uniform(0.06f, 0.12f) + 0.18f * I;
      l.speed = rng_.uniform(1.2f, 2.4f);
      continue;
    }
    l.rho += dt * l.speed * (1.f + 3.f * I) * (0.4f + l.rho);
  }
}

void SpeedEffect::renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) {
  const int cx = lut_->cx(), cy = lut_->cy();
  for (int y = y0; y < y1; ++y) {
    const PolarPx* lr = lut_->row(y);
    uint16_t* out = dst + y * FRAME_W;
    const int dy = y - cy;
    for (int x = 0; x < FRAME_W; ++x) {
      const int ri = lr[x].rQ4 >> 4;
      const int dx = x - cx;
      const int32_t k = k_[ri];
      int sx = cx + ((dx * k) >> 12), sy = cy + ((dy * k) >> 12);
      uint16_t p = src[fm::clamp(sy, 0, FRAME_H - 1) * FRAME_W + fm::clamp(sx, 0, FRAME_W - 1)];
      const int32_t kb = kBlur_[ri];
      if (kb) {
        int bx = cx + ((dx * kb) >> 12), by = cy + ((dy * kb) >> 12);
        p = color::half(p, src[fm::clamp(by, 0, FRAME_H - 1) * FRAME_W + fm::clamp(bx, 0, FRAME_W - 1)]);
      }
      if (vig_[ri]) p = color::blend(p, 0, vig_[ri]);
      out[x] = p;
    }
  }
}

void SpeedEffect::post(Canvas& c, uint32_t now, float I) {
  (void)now;
  if (I < 0.15f) return;
  const float R = (float)lut_->maxRadius();
  const float cx = (float)lut_->cx(), cy = (float)lut_->cy();
  const uint8_t a = (uint8_t)fm::clamp((int)(8 + 22 * I), 0, 32);
  for (int i = 0; i < FX_SPEED_LINES; ++i) {
    const Line& l = lines_[i];
    if (!l.alive) continue;
    float ca = cosf(l.angle), sa = sinf(l.angle);
    float r0 = l.rho * R, r1 = (l.rho + l.len) * R;
    float th = 1.f + 2.f * l.rho * I;
    gfx::thickLine(c, cx + ca * r0, cy + sa * r0, cx + ca * r1, cy + sa * r1, th, color::pal::WHITE, a);
  }
}
