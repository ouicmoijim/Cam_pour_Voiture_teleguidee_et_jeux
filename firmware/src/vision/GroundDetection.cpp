#include "vision/GroundDetection.h"
#include "vision/CameraModel.h"
#include "core/FastMath.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <math.h>

using namespace cfg;

// Allocation unique au démarrage : SRAM interne d'abord (plus rapide), sinon PSRAM.
static void* allocFast(size_t n) {
  void* p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (p) memset(p, 0, n);
  return p;
}

bool GroundResult::footprintIsGround(int u, int v, int r) const {
  return pixelIsGround(u, v) && pixelIsGround(u - r, v) && pixelIsGround(u + r, v) &&
         pixelIsGround(u, v - r / 2) && pixelIsGround(u, v + r / 2);
}

bool GroundDetection::begin(const CameraModel* cam) {
  cam_ = cam;
  luma_ = (uint8_t*)allocFast(LUMA_W * LUMA_H);
  fY_ = (uint8_t*)allocFast(GD_CELLS);
  fCb_ = (uint8_t*)allocFast(GD_CELLS);
  fCr_ = (uint8_t*)allocFast(GD_CELLS);
  fT_ = (uint8_t*)allocFast(GD_CELLS);
  prob_ = (uint8_t*)allocFast(GD_CELLS);
  bin_ = (uint8_t*)allocFast(GD_CELLS);
  tmp_ = (uint8_t*)allocFast(GD_CELLS);
  queue_ = (uint16_t*)allocFast(GD_CELLS * sizeof(uint16_t));
  if (!luma_ || !fY_ || !fCb_ || !fCr_ || !fT_ || !prob_ || !bin_ || !tmp_ || !queue_) return false;
  for (int c = 0; c < GD_W; ++c) topF_[c] = (float)GD_H;

  // Rangée minimale où le sol est géométriquement possible.
  float hv = cam_->horizonV() + GD_HORIZON_MARGIN_PX;
  minGroundRow_ = fm::clamp((int)ceilf(hv / GD_CELL), 0, GD_H - 1);
  return true;
}

// ---------------------------------------------------------------------------
// 1. Réduction en une seule passe sur l'image (lecture PSRAM séquentielle).
//    Pour chaque rangée de cellules (4 lignes) on accumule R,G,B sur 80
//    cellules, et on produit 2 lignes de luminance 160 px au passage.
// ---------------------------------------------------------------------------
void GroundDetection::downsample(const uint16_t* frame) {
  uint32_t aR[GD_W], aG[GD_W], aB[GD_W];
  for (int cy = 0; cy < GD_H; ++cy) {
    memset(aR, 0, sizeof(aR));
    memset(aG, 0, sizeof(aG));
    memset(aB, 0, sizeof(aB));
    for (int sub = 0; sub < 2; ++sub) {
      int ly = cy * 2 + sub;
      const uint16_t* r0 = frame + (ly * 2) * FRAME_W;
      const uint16_t* r1 = r0 + FRAME_W;
      uint8_t* lrow = luma_ + ly * LUMA_W;
      for (int lx = 0; lx < LUMA_W; ++lx) {
        uint32_t p0 = __builtin_bswap16(r0[2 * lx]), p1 = __builtin_bswap16(r0[2 * lx + 1]);
        uint32_t p2 = __builtin_bswap16(r1[2 * lx]), p3 = __builtin_bswap16(r1[2 * lx + 1]);
        uint32_t R = (p0 >> 11) + (p1 >> 11) + (p2 >> 11) + (p3 >> 11);                   // 0..124
        uint32_t G = ((p0 >> 5) & 63) + ((p1 >> 5) & 63) + ((p2 >> 5) & 63) + ((p3 >> 5) & 63);  // 0..252
        uint32_t B = (p0 & 31) + (p1 & 31) + (p2 & 31) + (p3 & 31);                         // 0..124
        uint32_t Y = (158 * R + 152 * G + 60 * B) >> 8;  // ≈ 0.299R8+0.587G8+0.114B8
        lrow[lx] = (uint8_t)(Y > 255 ? 255 : Y);
        aR[lx >> 1] += R;
        aG[lx >> 1] += G;
        aB[lx >> 1] += B;
      }
    }
    for (int cx = 0; cx < GD_W; ++cx) {
      int i = cy * GD_W + cx;
      int r = (int)((aR[cx] * 33) >> 6);   // somme 16 px 5 bits → 8 bits
      int g = (int)((aG[cx] * 65) >> 8);   // somme 16 px 6 bits → 8 bits
      int b = (int)((aB[cx] * 33) >> 6);
      r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b;
      int Y = (77 * r + 150 * g + 29 * b) >> 8;
      int Cb = 128 + ((-43 * r - 85 * g + 128 * b) >> 8);
      int Cr = 128 + ((128 * r - 107 * g - 21 * b) >> 8);
      fY_[i] = (uint8_t)Y;
      fCb_[i] = (uint8_t)fm::clamp(Cb, 0, 255);
      fCr_[i] = (uint8_t)fm::clamp(Cr, 0, 255);
    }
  }
}

// 2. Texture = variations internes (2x2 échantillons de luminance) + écart
//    avec les cellules voisines.
void GroundDetection::computeTexture() {
  for (int cy = 0; cy < GD_H; ++cy) {
    const uint8_t* l0 = luma_ + (cy * 2) * LUMA_W;
    const uint8_t* l1 = l0 + LUMA_W;
    for (int cx = 0; cx < GD_W; ++cx) {
      int a = l0[2 * cx], b = l0[2 * cx + 1], c = l1[2 * cx], d = l1[2 * cx + 1];
      int t = abs(a - b) + abs(c - d) + abs(a - c) + abs(b - d);
      int i = cy * GD_W + cx;
      int y = fY_[i];
      if (cx + 1 < GD_W) t += abs(y - fY_[i + 1]);
      if (cy + 1 < GD_H) t += abs(y - fY_[i + GD_W]);
      fT_[i] = (uint8_t)(t > 255 ? 255 : t);
    }
  }
}

float GroundDetection::distance2(int i) const {
  float dY = fY_[i] - mean_[0], dCb = fCb_[i] - mean_[1], dCr = fCr_[i] - mean_[2];
  float dT = fT_[i] - mean_[3];
  if (dT < 0.f) dT = 0.f;  // plus lisse que le modèle : jamais pénalisé
  return GD_W_LUMA * dY * dY / var_[0] +
         GD_W_CHROMA * (dCb * dCb / var_[1] + dCr * dCr / var_[2]) +
         GD_W_TEXTURE * dT * dT / var_[3];
}

// 3. Apprentissage du modèle sur la graine (bas-centre).
void GroundDetection::updateModel(GroundResult& out) {
  const int c0 = (int)(GD_W * (0.5f - GD_SEED_HALF_WIDTH));
  const int c1 = (int)(GD_W * (0.5f + GD_SEED_HALF_WIDTH));
  const int r0 = GD_H - GD_SEED_ROWS;
  const float floors[4] = {GD_MIN_VAR_LUMA, GD_MIN_VAR_CHROMA, GD_MIN_VAR_CHROMA, GD_MIN_VAR_TEXTURE};

  // Modèle prêt : on ne garde que les cellules compatibles (rejet des objets
  // posés devant la voiture). Modèle absent : on prend toute la graine.
  const bool gate = modelInit_;
  float s[4] = {0, 0, 0, 0}, s2[4] = {0, 0, 0, 0};
  int n = 0, total = 0;
  for (int r = r0; r < GD_H; ++r) {
    for (int c = c0; c < c1; ++c) {
      int i = r * GD_W + c;
      ++total;
      if (gate && distance2(i) > GD_DIST_OUT) continue;
      float f[4] = {(float)fY_[i], (float)fCb_[i], (float)fCr_[i], (float)fT_[i]};
      for (int k = 0; k < 4; ++k) { s[k] += f[k]; s2[k] += f[k] * f[k]; }
      ++n;
    }
  }
  float ratio = total ? (float)n / (float)total : 0.f;

  if (!modelInit_) {
    if (n == 0) return;
    for (int k = 0; k < 4; ++k) {
      mean_[k] = (float)(s[k] / n);
      var_[k] = fm::maxv((float)(s2[k] / n - mean_[k] * mean_[k]) * 2.0f, floors[k]);
    }
    modelInit_ = true;
    reinitCount_ = 0;
    out.confidence = 1.f;
    return;
  }

  // Le sol devant la voiture ne ressemble plus au modèle (nouvelle pièce,
  // nouveau revêtement) : on attend un peu puis on réapprend de zéro.
  if (ratio < GD_MODEL_REINIT_RATIO) {
    if (++reinitCount_ > GD_MODEL_REINIT_FRAMES) modelInit_ = false;
    out.confidence = ratio;
    return;
  }
  reinitCount_ = 0;
  for (int k = 0; k < 4; ++k) {
    float m = (float)(s[k] / n);
    float v = (float)(s2[k] / n) - m * m;
    mean_[k] += GD_MODEL_ALPHA * (m - mean_[k]);
    var_[k] += GD_MODEL_ALPHA * (v * 2.0f - var_[k]);  // ×2 : marge de tolérance
    if (var_[k] < floors[k]) var_[k] = floors[k];
  }
  out.confidence = ratio;
}

// 4 + 5. Probabilité instantanée → lissage temporel → hystérésis.
void GroundDetection::classify() {
  const float span = GD_DIST_OUT - GD_DIST_IN;
  for (int r = 0; r < GD_H; ++r) {
    for (int c = 0; c < GD_W; ++c) {
      int i = r * GD_W + c;
      int p;
      if (r < minGroundRow_) {
        p = 0;
      } else {
        float d = distance2(i);
        if (d <= GD_DIST_IN) p = 255;
        else if (d >= GD_DIST_OUT) p = 0;
        else p = (int)(255.f * (GD_DIST_OUT - d) / span);
      }
      int pr = prob_[i];
      pr = (pr * (256 - GD_TEMPORAL_ALPHA) + p * GD_TEMPORAL_ALPHA) >> 8;
      prob_[i] = (uint8_t)pr;
      uint8_t thr = bin_[i] ? GD_THRESH_OFF : GD_THRESH_ON;
      bin_[i] = pr > thr ? 1 : 0;
    }
  }
}

// 6. Filtre majoritaire 3x3 puis croissance de région depuis la rangée du bas.
void GroundDetection::cleanup(GroundResult& out) {
  for (int r = 0; r < GD_H; ++r) {
    for (int c = 0; c < GD_W; ++c) {
      int cnt = 0, tot = 0;
      for (int dr = -1; dr <= 1; ++dr) {
        int rr = r + dr;
        if (rr < 0 || rr >= GD_H) continue;
        for (int dc = -1; dc <= 1; ++dc) {
          int cc = c + dc;
          if (cc < 0 || cc >= GD_W) continue;
          cnt += bin_[rr * GD_W + cc];
          ++tot;
        }
      }
      tmp_[r * GD_W + c] = (cnt * 2 > tot) ? 1 : 0;
    }
  }

  memset(out.mask, 0, GD_CELLS);
  int head = 0, tail = 0;
  const int bottom = (GD_H - 1) * GD_W;
  for (int c = 0; c < GD_W; ++c) {
    if (tmp_[bottom + c]) { out.mask[bottom + c] = 1; queue_[tail++] = (uint16_t)(bottom + c); }
  }
  while (head < tail) {
    int i = queue_[head++];
    int r = i / GD_W, c = i - r * GD_W;
    const int nb[4] = {i - 1, i + 1, i - GD_W, i + GD_W};
    const bool ok[4] = {c > 0, c < GD_W - 1, r > 0, r < GD_H - 1};
    for (int k = 0; k < 4; ++k) {
      if (!ok[k]) continue;
      int j = nb[k];
      if (tmp_[j] && !out.mask[j]) { out.mask[j] = 1; queue_[tail++] = (uint16_t)j; }
    }
  }
}

// 7. Frontière haute par colonne : médiane 5 colonnes + lissage temporel.
void GroundDetection::boundaries(GroundResult& out) {
  int16_t raw[GD_W];
  for (int c = 0; c < GD_W; ++c) {
    int r = GD_H - 1;
    if (!out.mask[r * GD_W + c]) { raw[c] = GD_H; continue; }
    while (r > 0 && out.mask[(r - 1) * GD_W + c]) --r;
    raw[c] = (int16_t)r;
  }
  for (int c = 0; c < GD_W; ++c) {
    int16_t w[5];
    int n = 0;
    for (int k = -2; k <= 2; ++k) w[n++] = raw[fm::clamp(c + k, 0, GD_W - 1)];
    for (int a = 1; a < 5; ++a) {         // tri par insertion (5 éléments)
      int16_t v = w[a];
      int b = a - 1;
      while (b >= 0 && w[b] > v) { w[b + 1] = w[b]; --b; }
      w[b + 1] = v;
    }
    float target = (float)w[2];
    // on accepte vite un sol qui recule (obstacle), plus lentement qu'il avance
    float k = (target > topF_[c]) ? 0.6f : GD_TOP_SMOOTH;
    topF_[c] += k * (target - topF_[c]);
    out.top[c] = (int16_t)lrintf(topF_[c]);
  }
  int16_t sorted[GD_W];
  memcpy(sorted, out.top, sizeof(sorted));
  for (int a = 1; a < GD_W; ++a) {
    int16_t v = sorted[a];
    int b = a - 1;
    while (b >= 0 && sorted[b] > v) { sorted[b + 1] = sorted[b]; --b; }
    sorted[b + 1] = v;
  }
  out.horizonRow = sorted[GD_W / 2];
}

void GroundDetection::statistics(GroundResult& out) {
  uint32_t n = 0, sumY = 0, allY = 0, sR = 0, sG = 0, sB = 0;
  for (int i = 0; i < GD_CELLS; ++i) {
    allY += fY_[i];
    int r = i / GD_W, c = i - r * GD_W;
    if (out.mask[i] && r >= out.top[c]) {
      ++n;
      sumY += fY_[i];
      // reconstruction RGB approximative depuis YCbCr (pour la teinte du sol)
      int y = fY_[i], cb = fCb_[i] - 128, cr = fCr_[i] - 128;
      sR += (uint32_t)fm::clamp(y + ((359 * cr) >> 8), 0, 255);
      sG += (uint32_t)fm::clamp(y - ((88 * cb + 183 * cr) >> 8), 0, 255);
      sB += (uint32_t)fm::clamp(y + ((454 * cb) >> 8), 0, 255);
    }
  }
  out.groundCount = (uint16_t)n;
  out.coverage = (float)n / (float)GD_CELLS;
  out.sceneLuma = (uint8_t)(allY / GD_CELLS);
  if (n) {
    out.groundLuma = (uint8_t)(sumY / n);
    out.groundR = (uint8_t)(sR / n);
    out.groundG = (uint8_t)(sG / n);
    out.groundB = (uint8_t)(sB / n);
  }
  out.valid = modelInit_ && n > (uint32_t)(GD_W * 2);
}

void GroundDetection::process(const uint16_t* frame, GroundResult& out) {
  uint32_t t0 = micros();
  downsample(frame);
  computeTexture();
  updateModel(out);
  classify();
  cleanup(out);
  boundaries(out);
  statistics(out);
  memcpy(out.prob, prob_, GD_CELLS);
  out.frameId = ++frameId_;
  lastUs_ = micros() - t0;
}
