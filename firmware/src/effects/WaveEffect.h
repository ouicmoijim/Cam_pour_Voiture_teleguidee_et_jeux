// =============================================================================
//  WaveEffect — étourdissement : ondes circulaires qui se propagent depuis le
//  centre, tourbillon (spirale) plus fort au centre, pulsation radiale,
//  ondulation horizontale et "double vision" (image fantôme décalée).
//  Coût : tables par rayon recalculées par image (≈ 200 valeurs), puis
//  par pixel : 2 lectures de table sinus + 2 multiplications entières.
//  Surimpression cartoon : petites étoiles qui tournent en haut de l'écran.
// =============================================================================
#pragma once
#include "effects/Effect.h"
#include "effects/RadialLut.h"
#include "Config.h"

class WaveEffect : public Effect {
 public:
  explicit WaveEffect(const RadialLut* lut) : lut_(lut) {}
  const char* name() const override { return "wave"; }
  void prepare(uint32_t nowMs, float intensity) override;
  void renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) override;
  void post(Canvas& dst, uint32_t nowMs, float intensity) override;

  // Réglages à chaud (le futur "provocateur" pourra les moduler)
  float amplitude = cfg::FX_WAVE_AMPLITUDE;
  float frequency = cfg::FX_WAVE_FREQ;
  float speed = cfg::FX_WAVE_SPEED;
  float swirl = cfg::FX_WAVE_SWIRL;
  float pulse = cfg::FX_WAVE_PULSE;
  float wobble = cfg::FX_WAVE_WOBBLE_PX;

 private:
  static constexpr int MAX_R = 256;
  const RadialLut* lut_;
  int16_t dAng_[MAX_R];     // décalage d'angle par rayon (pas de 1/1024 tour)
  int16_t dRad_[MAX_R];     // décalage de rayon (Q4)
  int8_t  wob_[cfg::FRAME_H];
  int16_t ghostAng_ = 0;
  bool    ghost_ = false;
};
