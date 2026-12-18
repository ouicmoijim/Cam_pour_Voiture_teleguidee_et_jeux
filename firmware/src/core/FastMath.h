// =============================================================================
//  FastMath.h — maths rapides : table de sinus Q15, aléatoire xorshift,
//  interpolations / easing pour les animations.
// =============================================================================
#pragma once
#include <stdint.h>
#include <math.h>

namespace fm {

constexpr int   SIN_SIZE = 1024;          // 1024 pas = un tour complet
constexpr int   SIN_MASK = SIN_SIZE - 1;
constexpr float TWO_PI_F = 6.28318530718f;

extern int16_t g_sin[SIN_SIZE];           // Q15 (32767 = 1.0)

void init();                              // remplit g_sin (appel unique au démarrage)

static inline int32_t sinQ15(int32_t a) { return g_sin[a & SIN_MASK]; }
static inline int32_t cosQ15(int32_t a) { return g_sin[(a + SIN_SIZE / 4) & SIN_MASK]; }

template <typename T> static inline T clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T> static inline T minv(T a, T b) { return a < b ? a : b; }
template <typename T> static inline T maxv(T a, T b) { return a > b ? a : b; }
static inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float saturate(float t) { return t < 0.f ? 0.f : (t > 1.f ? 1.f : t); }

// Easing (t ∈ [0,1])
static inline float easeOutCubic(float t) { t = 1.f - t; return 1.f - t * t * t; }
static inline float easeInCubic(float t) { return t * t * t; }
static inline float easeOutBack(float t) {            // dépasse puis revient : effet "pop"
  const float c1 = 1.70158f, c3 = c1 + 1.f;
  float u = t - 1.f;
  return 1.f + c3 * u * u * u + c1 * u * u;
}
static inline float easeOutElastic(float t) {
  if (t <= 0.f) return 0.f;
  if (t >= 1.f) return 1.f;
  return powf(2.f, -10.f * t) * sinf((t * 10.f - 0.75f) * (TWO_PI_F / 3.f)) + 1.f;
}

// Générateur aléatoire xorshift32 : rapide, déterministe, sans état global.
struct Rng {
  uint32_t s = 0x9E3779B9u;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  // entier dans [lo, hi] inclus
  int32_t range(int32_t lo, int32_t hi) { return lo + (int32_t)(next() % (uint32_t)(hi - lo + 1)); }
  float uniform() { return (next() >> 8) * (1.0f / 16777216.0f); }      // [0,1)
  float uniform(float lo, float hi) { return lo + (hi - lo) * uniform(); }
  bool chance(float p) { return uniform() < p; }
};

}  // namespace fm
