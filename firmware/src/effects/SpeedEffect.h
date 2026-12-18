// =============================================================================
//  SpeedEffect — sensation de vitesse : fisheye centré (le centre grossit
//  comme si le champ de vision s'élargissait et qu'on fonçait dedans), flou
//  radial en périphérie, vignettage, et lignes de vitesse animées qui filent
//  vers les bords. L'intensité suit la vitesse estimée (setBase) + les turbos.
//  Le remappage n'utilise qu'une table par rayon : r_src = r · k(r),
//  k(ρ) = 1 − s·(1 − ρ²) → bord fixe, centre agrandi de 1/(1−s).
// =============================================================================
#pragma once
#include "effects/Effect.h"
#include "effects/RadialLut.h"
#include "core/FastMath.h"
#include "Config.h"

class SpeedEffect : public Effect {
 public:
  explicit SpeedEffect(const RadialLut* lut) : lut_(lut) {}
  const char* name() const override { return "speed"; }
  void prepare(uint32_t nowMs, float intensity) override;
  void renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) override;
  void post(Canvas& dst, uint32_t nowMs, float intensity) override;

  float bulge = cfg::FX_SPEED_MAX_BULGE;
  float blur = cfg::FX_SPEED_BLUR;
  float vignette = cfg::FX_SPEED_VIGNETTE;

 private:
  static constexpr int MAX_R = 256;
  struct Line { float angle, rho, len, speed; bool alive; };
  const RadialLut* lut_;
  int32_t k_[MAX_R];        // facteur d'échelle Q12
  int32_t kBlur_[MAX_R];    // facteur du 2e échantillon (flou) Q12, 0 = pas de flou
  uint8_t vig_[MAX_R];      // assombrissement 0..32
  Line lines_[cfg::FX_SPEED_LINES] = {};
  fm::Rng rng_;
  uint32_t lastMs_ = 0;
};
