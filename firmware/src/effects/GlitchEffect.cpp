#include "effects/GlitchEffect.h"
#include "core/Color.h"
#include <string.h>
#include <math.h>

using namespace cfg;

void GlitchEffect::reseed(float I) {
  // État neutre
  for (int y = 0; y < FRAME_H; ++y) {
    rowSrc_[y] = (int16_t)y;
    rowShift_[y] = 0;
    rowSplit_[y] = 0;
    rowMode_[y] = 0;
  }
  const int globalSplit = (int)(I * FX_GLITCH_MAX_SPLIT * 0.35f);
  // Roulement vertical de toute l'image (rare, comme un signal qui décroche)
  int roll = rng_.chance(0.10f * I) ? rng_.range(-30, 30) : 0;

  int y = 0;
  while (y < FRAME_H) {
    int bh = rng_.range(2, 6 + (int)(26 * rng_.uniform()));
    int y1 = fm::minv(y + bh, FRAME_H);
    bool active = rng_.chance(0.12f + 0.55f * I);
    int16_t shift = 0;
    int8_t split = (int8_t)globalSplit;
    uint8_t mode = 0;
    int tear = 0;
    uint16_t drop = 0;
    if (active) {
      float mag = rng_.chance(0.2f) ? 1.0f : 0.35f;      // quelques gros décalages
      shift = (int16_t)(rng_.uniform(-1.f, 1.f) * I * FX_GLITCH_MAX_SHIFT * mag);
      split = (int8_t)(I * FX_GLITCH_MAX_SPLIT * rng_.uniform(0.3f, 1.f));
      if (rng_.chance(0.08f * I)) mode |= M_INVERT;
      if (rng_.chance(0.15f * I)) mode |= M_POSTER;
      if (rng_.chance(0.12f * I)) mode |= M_NOISE;
      if (rng_.chance(0.04f * I)) {
        mode |= M_DROP;
        const uint16_t cols[4] = {color::pal::CYAN, color::pal::PINK, color::pal::GREEN, color::pal::WHITE};
        drop = cols[rng_.next() & 3];
      }
      if (rng_.chance(0.20f * I)) tear = rng_.range(-20, 20);
    }
    for (int yy = y; yy < y1; ++yy) {
      int s = yy + roll + tear;
      s = ((s % FRAME_H) + FRAME_H) % FRAME_H;
      rowSrc_[yy] = (int16_t)s;
      rowShift_[yy] = shift;
      rowSplit_[yy] = split;
      rowMode_[yy] = mode | ((I > 0.6f && (yy & 1)) ? M_SCAN : 0);
      rowDropColor_[yy] = drop;
    }
    y = y1;
  }

  // Macro-blocs corrompus (comme une compression vidéo qui lâche)
  nBlocks_ = (int)(I * MAX_BLOCKS * rng_.uniform());
  const uint16_t bc[5] = {color::pal::PINK, color::pal::CYAN, color::pal::GREEN, color::pal::BLACK, color::pal::PURPLE};
  for (int i = 0; i < nBlocks_; ++i) {
    Block& b = blocks_[i];
    b.w = (int16_t)(8 * rng_.range(1, 6));
    b.h = (int16_t)(8 * rng_.range(1, 3));
    b.x = (int16_t)(8 * rng_.range(0, FRAME_W / 8 - 1));
    b.y = (int16_t)(8 * rng_.range(0, FRAME_H / 8 - 1));
    b.color = bc[rng_.next() % 5];
    b.alpha = (uint8_t)rng_.range(10, 26);
  }
  noiseSeed_ = rng_.next() | 1;
}

void GlitchEffect::prepare(uint32_t now, float I) {
  if ((int32_t)(now - nextReseedMs_) >= 0) {
    reseed(I);
    float k = 1.6f - I;   // plus intense = plus saccadé
    uint32_t span = FX_GLITCH_RESEED_MAX_MS - FX_GLITCH_RESEED_MIN_MS;
    nextReseedMs_ = now + (uint32_t)((FX_GLITCH_RESEED_MIN_MS + rng_.next() % span) * k);
  }
}

static inline int clampX(int x) { return x < 0 ? 0 : (x >= FRAME_W ? FRAME_W - 1 : x); }

void GlitchEffect::renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) {
  using namespace color;
  constexpr uint16_t POSTER = swap16(0xE71C);   // 3 bits de poids fort par canal
  for (int y = y0; y < y1; ++y) {
    const uint16_t* row = src + rowSrc_[y] * FRAME_W;
    uint16_t* out = dst + y * FRAME_W;
    const int s = rowShift_[y], sp = rowSplit_[y];
    const uint8_t mode = rowMode_[y];
    if (s == 0 && sp == 0 && mode == 0) { memcpy(out, row, FRAME_W * 2); continue; }
    if (mode & M_DROP) {
      for (int x = 0; x < FRAME_W; ++x) out[x] = rowDropColor_[y];
      continue;
    }
    for (int x = 0; x < FRAME_W; ++x) {
      int xs = x - s;
      // séparation chromatique : R pris à droite, B à gauche, G au centre
      uint16_t p = (row[clampX(xs + sp)] & MASK_R) | (row[clampX(xs)] & MASK_G) | (row[clampX(xs - sp)] & MASK_B);
      if (mode & M_INVERT) p = (uint16_t)~p;
      if (mode & M_POSTER) p &= POSTER;
      if (mode & M_NOISE) {
        uint32_t hsh = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ noiseSeed_;
        hsh ^= hsh << 13; hsh ^= hsh >> 17; hsh ^= hsh << 5;
        if ((hsh & 3) == 0) p = (uint16_t)(hsh >> 12);
      }
      if (mode & M_SCAN) p = half(p, 0);
      out[x] = p;
    }
  }
}

void GlitchEffect::post(Canvas& c, uint32_t now, float I) {
  (void)now; (void)I;
  for (int i = 0; i < nBlocks_; ++i) {
    const Block& b = blocks_[i];
    gfx::fillRect(c, b.x, b.y, b.w, b.h, b.color, b.alpha);
  }
}
