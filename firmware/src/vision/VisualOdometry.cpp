#include "vision/VisualOdometry.h"
#include "vision/CameraModel.h"
#include "vision/GroundDetection.h"
#include "core/FastMath.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <math.h>

using namespace cfg;

bool VisualOdometry::begin(const CameraModel* cam) {
  cam_ = cam;
  prev_ = (uint8_t*)heap_caps_malloc(LUMA_W * LUMA_H, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!prev_) prev_ = (uint8_t*)heap_caps_malloc(LUMA_W * LUMA_H, MALLOC_CAP_SPIRAM);
  return prev_ != nullptr;
}

// Somme des gradients (sous-échantillonnée 1/2) : un patch uniforme ne se suit pas.
int VisualOdometry::contrast(const uint8_t* img, int px, int py) const {
  int sum = 0;
  for (int y = 0; y < VO_PATCH - 1; y += 2) {
    const uint8_t* r = img + (py + y) * LUMA_W + px;
    const uint8_t* rn = r + LUMA_W;
    for (int x = 0; x < VO_PATCH - 1; x += 2) sum += abs(r[x] - r[x + 1]) + abs(r[x] - rn[x]);
  }
  return sum;
}

// Appariement de blocs exhaustif ±VO_SEARCH, SAD avec abandon anticipé,
// puis raffinement sous-pixel par parabole sur chaque axe.
bool VisualOdometry::trackPatch(const uint8_t* cur, int px, int py, float& du, float& dv) const {
  constexpr int S = VO_SEARCH, N = 2 * VO_SEARCH + 1;
  uint32_t sad[N][N];
  uint32_t best = UINT32_MAX;
  int bx = 0, by = 0;
  for (int dy = -S; dy <= S; ++dy) {
    for (int dx = -S; dx <= S; ++dx) {
      uint32_t s = 0;
      for (int y = 0; y < VO_PATCH && s < best; ++y) {
        const uint8_t* a = prev_ + (py + y) * LUMA_W + px;
        const uint8_t* b = cur + (py + y + dy) * LUMA_W + px + dx;
        for (int x = 0; x < VO_PATCH; ++x) s += (uint32_t)abs((int)a[x] - (int)b[x]);
      }
      sad[dy + S][dx + S] = s;
      if (s < best) { best = s; bx = dx; by = dy; }
    }
  }
  // Ambiguïté : le meilleur doit être nettement meilleur que la moyenne.
  if (best > (uint32_t)(VO_PATCH * VO_PATCH * 18)) return false;
  float fx = (float)bx, fy = (float)by;
  int ix = bx + S, iy = by + S;
  if (ix > 0 && ix < N - 1) {
    float l = (float)sad[iy][ix - 1], c = (float)sad[iy][ix], r = (float)sad[iy][ix + 1];
    float den = l - 2.f * c + r;
    if (den > 1e-3f) fx += fm::clamp(0.5f * (l - r) / den, -0.5f, 0.5f);
  }
  if (iy > 0 && iy < N - 1) {
    float u = (float)sad[iy - 1][ix], c = (float)sad[iy][ix], d = (float)sad[iy + 1][ix];
    float den = u - 2.f * c + d;
    if (den > 1e-3f) fy += fm::clamp(0.5f * (u - d) / den, -0.5f, 0.5f);
  }
  du = fx;
  dv = fy;
  return true;
}

static float median(float* v, int n) {
  for (int a = 1; a < n; ++a) {
    float x = v[a];
    int b = a - 1;
    while (b >= 0 && v[b] > x) { v[b + 1] = v[b]; --b; }
    v[b + 1] = x;
  }
  return v[n / 2];
}

MotionEstimate VisualOdometry::process(const uint8_t* luma, const GroundResult& g, uint32_t nowUs) {
  MotionEstimate m;
  if (!hasPrev_) {
    memcpy(prev_, luma, LUMA_W * LUMA_H);
    hasPrev_ = true;
    prevUs_ = nowUs;
    return m;
  }
  m.dt = (float)(nowUs - prevUs_) * 1e-6f;
  prevUs_ = nowUs;

  // Grille de candidats dans la moitié basse (sol proche = précis).
  constexpr int ROWS = 4, COLS = 6;
  const int margin = VO_SEARCH + 1;
  const int yMin = fm::maxv(LUMA_H / 2 - 6, margin);
  const int yMax = LUMA_H - VO_PATCH - margin;
  const int xMin = margin, xMax = LUMA_W - VO_PATCH - margin;

  Match matches[VO_MAX_PATCHES];
  int nm = 0;
  for (int r = 0; r < ROWS && nm < VO_MAX_PATCHES; ++r) {
    int py = yMin + (yMax - yMin) * r / (ROWS - 1);
    for (int c = 0; c < COLS && nm < VO_MAX_PATCHES; ++c) {
      int px = xMin + (xMax - xMin) * c / (COLS - 1);
      // centre du patch en pixels pleine résolution
      float u1 = (px + VO_PATCH * 0.5f) * 2.f, v1 = (py + VO_PATCH * 0.5f) * 2.f;
      if (!g.pixelIsGround((int)u1, (int)v1)) continue;
      if (contrast(prev_, px, py) < VO_MIN_CONTRAST) continue;
      float x1, z1;
      if (!cam_->imageToGround(u1, v1, x1, z1) || z1 > VO_MAX_Z_M) continue;
      float du, dv;
      if (!trackPatch(luma, px, py, du, dv)) continue;
      float x2, z2;
      if (!cam_->imageToGround(u1 + du * 2.f, v1 + dv * 2.f, x2, z2)) continue;
      matches[nm++] = {x1, z1, x2, z2};
    }
  }
  lastPatches_ = nm;
  memcpy(prev_, luma, LUMA_W * LUMA_H);

  if (nm < VO_MIN_INLIERS) {
    speed_ *= 0.97f;   // pas assez d'info : la vitesse décroît doucement
    return m;
  }

  // Rejet des aberrations : écart à la médiane des déplacements.
  float ddx[VO_MAX_PATCHES], ddz[VO_MAX_PATCHES];
  for (int i = 0; i < nm; ++i) { ddx[i] = matches[i].x2 - matches[i].x1; ddz[i] = matches[i].z2 - matches[i].z1; }
  float tx[VO_MAX_PATCHES], tz[VO_MAX_PATCHES];
  memcpy(tx, ddx, sizeof(float) * nm);
  memcpy(tz, ddz, sizeof(float) * nm);
  float mx = median(tx, nm), mz = median(tz, nm);

  // Procruste 2D sur les inliers : q ≈ R(φ)·p + b
  float px = 0, pz = 0, qx = 0, qz = 0;
  int ni = 0;
  bool in[VO_MAX_PATCHES];
  for (int i = 0; i < nm; ++i) {
    in[i] = fabsf(ddx[i] - mx) < VO_OUTLIER_M && fabsf(ddz[i] - mz) < VO_OUTLIER_M;
    if (!in[i]) continue;
    px += matches[i].x1; pz += matches[i].z1; qx += matches[i].x2; qz += matches[i].z2;
    ++ni;
  }
  if (ni < VO_MIN_INLIERS) { speed_ *= 0.97f; return m; }
  px /= ni; pz /= ni; qx /= ni; qz /= ni;
  float sxx = 0, sxz = 0;
  for (int i = 0; i < nm; ++i) {
    if (!in[i]) continue;
    float ax = matches[i].x1 - px, az = matches[i].z1 - pz;
    float bx = matches[i].x2 - qx, bz = matches[i].z2 - qz;
    sxx += ax * bx + az * bz;
    sxz += ax * bz - az * bx;
  }
  float phi = fm::clamp(atan2f(sxz, sxx), -0.3f, 0.3f);
  m.c = cosf(phi);
  m.s = sinf(phi);
  m.bx = qx - (m.c * px - m.s * pz);
  m.bz = qz - (m.s * px + m.c * pz);
  m.inliers = ni;
  m.valid = true;

  if (m.dt > 1e-3f) {
    float v = m.forward() / m.dt;
    if (v < 0.f) v = 0.f;            // marche arrière ignorée pour le compteur
    if (v > 15.f) v = speed_;        // valeur physiquement absurde
    speed_ += VO_SPEED_SMOOTH * (v - speed_);
  }
  return m;
}
