// =============================================================================
//  GlitchEffect — perturbation numérique : bandes horizontales décalées,
//  séparation des canaux RGB, déchirures verticales, inversion, postérisation,
//  bruit et macro-blocs corrompus. Le motif est re-tiré au hasard toutes les
//  40-140 ms (saccades), plus souvent et plus fort quand l'intensité monte.
//  Tout est pré-calculé PAR RANGÉE dans prepare() → renderRows() ne fait que
//  des lectures/masques (les canaux se combinent sans déballer le pixel).
// =============================================================================
#pragma once
#include "effects/Effect.h"
#include "core/FastMath.h"
#include "Config.h"

class GlitchEffect : public Effect {
 public:
  const char* name() const override { return "glitch"; }
  void prepare(uint32_t nowMs, float intensity) override;
  void renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) override;
  void post(Canvas& dst, uint32_t nowMs, float intensity) override;

 private:
  enum : uint8_t { M_INVERT = 1, M_POSTER = 2, M_NOISE = 4, M_DROP = 8, M_SCAN = 16 };
  void reseed(float intensity);

  fm::Rng rng_;
  uint32_t nextReseedMs_ = 0;
  uint32_t noiseSeed_ = 1;
  int16_t rowSrc_[cfg::FRAME_H];
  int16_t rowShift_[cfg::FRAME_H];
  int8_t  rowSplit_[cfg::FRAME_H];
  uint8_t rowMode_[cfg::FRAME_H];
  uint16_t rowDropColor_[cfg::FRAME_H];

  struct Block { int16_t x, y, w, h; uint16_t color; uint8_t alpha; };
  static constexpr int MAX_BLOCKS = 8;
  Block blocks_[MAX_BLOCKS];
  int nBlocks_ = 0;
};
