// =============================================================================
//  VisualOdometry — estime le mouvement de la voiture À PARTIR DU SOL VU.
//
//  Des patches texturés du sol (image de luminance 160x120) sont suivis d'une
//  image à l'autre par appariement de blocs (SAD + raffinement sous-pixel).
//  Chaque patch est reprojeté sur le plan du sol (CameraModel) : on obtient des
//  paires de points 2D (avant / après) dans le repère voiture. Une transformée
//  rigide 2D (rotation + translation, méthode de Procruste) est ajustée sur les
//  paires après rejet des aberrations autour de la médiane.
//  → vitesse estimée (compteur) + déplacement des objets virtuels.
// =============================================================================
#pragma once
#include <stdint.h>
#include "Config.h"

class CameraModel;
struct GroundResult;

// Transformation du repère voiture entre deux instants : p' = R·p + b
// (p = position d'un point fixe du monde vu à l'instant précédent).
struct MotionEstimate {
  float c = 1.f, s = 0.f;        // cos / sin de la rotation
  float bx = 0.f, bz = 0.f;      // translation (m)
  float dt = 0.f;                // secondes couvertes
  int   inliers = 0;
  bool  valid = false;

  void reset() { c = 1.f; s = 0.f; bx = bz = 0.f; dt = 0.f; inliers = 0; valid = false; }
  void apply(float& x, float& z) const {
    float nx = c * x - s * z + bx;
    float nz = s * x + c * z + bz;
    x = nx; z = nz;
  }
  // this ← next ∘ this (accumule les images sautées par le pipeline)
  void compose(const MotionEstimate& n) {
    float nc = n.c * c - n.s * s, ns = n.s * c + n.c * s;
    float nbx = n.c * bx - n.s * bz + n.bx, nbz = n.s * bx + n.c * bz + n.bz;
    c = nc; s = ns; bx = nbx; bz = nbz;
    dt += n.dt;
    inliers = n.inliers;
    valid = valid || n.valid;
  }
  float forward() const { return -bz; }  // avance approximative (m)
};

class VisualOdometry {
 public:
  bool begin(const CameraModel* cam);
  MotionEstimate process(const uint8_t* luma, const GroundResult& ground, uint32_t nowUs);
  float speedMs() const { return speed_; }
  int lastPatches() const { return lastPatches_; }

 private:
  struct Match { float x1, z1, x2, z2; };
  bool trackPatch(const uint8_t* cur, int px, int py, float& du, float& dv) const;
  int contrast(const uint8_t* img, int px, int py) const;

  const CameraModel* cam_ = nullptr;
  uint8_t* prev_ = nullptr;
  bool hasPrev_ = false;
  uint32_t prevUs_ = 0;
  float speed_ = 0.f;
  int lastPatches_ = 0;
};
