// =============================================================================
//  RadialLut — coordonnées polaires précalculées pour chaque pixel (rayon Q4
//  et angle sur 1024 pas), partagées par WaveEffect et SpeedEffect.
//  300 Ko en PSRAM, calculées UNE fois : plus aucun sqrt/atan2 par pixel.
// =============================================================================
#pragma once
#include <stdint.h>

struct PolarPx {
  uint16_t rQ4;     // rayon × 16
  uint16_t angle;   // 0..1023
};

class RadialLut {
 public:
  bool begin(int w, int h);
  const PolarPx* row(int y) const { return lut_ + y * w_; }
  int maxRadius() const { return maxR_; }      // rayon entier max (demi-diagonale)
  int cx() const { return cx_; }
  int cy() const { return cy_; }

 private:
  PolarPx* lut_ = nullptr;
  int w_ = 0, h_ = 0, cx_ = 0, cy_ = 0, maxR_ = 0;
};
