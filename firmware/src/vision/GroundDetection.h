// =============================================================================
//  GroundDetection — reconnaissance du sol, légère et stable, sans IA.
//
//  Algorithme (≈ 3-5 ms par image sur un cœur) :
//   1. Réduction : 320x240 → grille 80x60 cellules (couleur moyenne YCbCr)
//      + image de luminance 160x120 (réutilisée par l'odométrie visuelle).
//   2. Texture : gradient local par cellule (le sol est en général lisse /
//      régulier, les objets et les bords ont plus de contraste).
//   3. Modèle de sol : gaussienne (moyenne + variance) sur (Y, Cb, Cr, texture),
//      apprise en continu sur une "graine" = bas-centre de l'image (juste
//      devant la voiture), avec rejet des valeurs aberrantes (un objet devant
//      la voiture ne pollue pas le modèle).
//   4. Classification : distance de Mahalanobis (diagonale) → probabilité.
//      La luminance a un poids faible → robuste aux ombres.
//      La géométrie de la caméra interdit tout sol au-dessus de l'horizon.
//   5. Stabilité : moyenne temporelle de la probabilité + hystérésis.
//   6. Nettoyage : filtre majoritaire 3x3, puis croissance de région depuis
//      le bas (seul le sol connecté à la voiture est gardé).
//   7. Limites : frontière haute du sol par colonne, filtrée (médiane spatiale
//      + lissage temporel) → zone visible du sol et ses bords.
// =============================================================================
#pragma once
#include <stdint.h>
#include "Config.h"

class CameraModel;

struct GroundResult {
  static constexpr int W = cfg::GD_W;
  static constexpr int H = cfg::GD_H;

  uint8_t  prob[cfg::GD_CELLS];   // probabilité lissée 0-255
  uint8_t  mask[cfg::GD_CELLS];   // 1 = sol (connecté à la voiture)
  int16_t  top[W];                // 1re rangée de sol continu par colonne (H = aucun)
  int16_t  horizonRow = H;        // médiane des frontières
  uint16_t groundCount = 0;
  float    coverage = 0.f;        // fraction de l'image qui est du sol
  float    confidence = 0.f;      // adéquation graine / modèle (0-1)
  uint8_t  sceneLuma = 128;       // luminance moyenne de la scène
  uint8_t  groundLuma = 128;      // luminance moyenne du sol
  uint8_t  groundR = 128, groundG = 128, groundB = 128;
  uint32_t frameId = 0;
  bool     valid = false;

  inline bool cellIsGround(int cx, int cy) const {
    if ((unsigned)cx >= (unsigned)W || (unsigned)cy >= (unsigned)H) return false;
    return mask[cy * W + cx] && cy >= top[cx];
  }
  inline bool pixelIsGround(int u, int v) const { return cellIsGround(u / cfg::GD_CELL, v / cfg::GD_CELL); }
  // Vrai si les 5 points (centre + 4 voisins à r px) sont du sol.
  bool footprintIsGround(int u, int v, int r) const;
};

class GroundDetection {
 public:
  bool begin(const CameraModel* cam);
  void process(const uint16_t* frame, GroundResult& out);
  const uint8_t* luma() const { return luma_; }       // 160x120 de la dernière image
  uint32_t lastMicros() const { return lastUs_; }
  void resetModel() { modelInit_ = false; }

 private:
  void downsample(const uint16_t* frame);
  void computeTexture();
  void updateModel(GroundResult& out);
  float distance2(int i) const;
  void classify();
  void cleanup(GroundResult& out);
  void boundaries(GroundResult& out);
  void statistics(GroundResult& out);

  const CameraModel* cam_ = nullptr;
  uint8_t* luma_ = nullptr;        // LUMA_W * LUMA_H
  uint8_t* fY_ = nullptr;          // caractéristiques par cellule
  uint8_t* fCb_ = nullptr;
  uint8_t* fCr_ = nullptr;
  uint8_t* fT_ = nullptr;
  uint8_t* prob_ = nullptr;        // état temporel
  uint8_t* bin_ = nullptr;
  uint8_t* tmp_ = nullptr;
  uint16_t* queue_ = nullptr;      // file de la croissance de région
  float topF_[cfg::GD_W];
  int   minGroundRow_ = 0;         // rangée de cellule sous l'horizon géométrique

  float mean_[4] = {0, 0, 0, 0};
  float var_[4] = {1, 1, 1, 1};
  bool  modelInit_ = false;
  int   reinitCount_ = 0;
  uint32_t frameId_ = 0;
  uint32_t lastUs_ = 0;
};
