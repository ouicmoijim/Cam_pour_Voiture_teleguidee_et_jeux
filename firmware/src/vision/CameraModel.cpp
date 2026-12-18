#include "vision/CameraModel.h"
#include <math.h>

void CameraModel::configure(float hfovDeg, float heightM, float pitchDeg, int w, int h) {
  cx_ = w * 0.5f;
  cy_ = h * 0.5f;
  fx_ = cx_ / tanf(hfovDeg * 0.5f * 0.0174532925f);
  fy_ = fx_;                         // pixels carrés
  h_ = heightM;
  sp_ = sinf(pitchDeg * 0.0174532925f);
  cp_ = cosf(pitchDeg * 0.0174532925f);
  // Horizon : rayon parallèle au sol ⇔ b·cosθ + sinθ = 0 ⇔ b = -tanθ.
  horizonV_ = cy_ - fy_ * (sp_ / cp_);
}

// Point sol P=(x,0,z), caméra en (0,H,0) :
//   zc = H·sinθ + z·cosθ    yc = H·cosθ − z·sinθ    xc = x
bool CameraModel::groundToImage(float x, float z, float& u, float& v, float& depth) const {
  float zc = h_ * sp_ + z * cp_;
  if (zc < 0.02f) return false;
  float yc = h_ * cp_ - z * sp_;
  u = cx_ + fx_ * x / zc;
  v = cy_ + fy_ * yc / zc;
  depth = zc;
  return true;
}

// Rayon (a, b, 1) avec a=(u-cx)/fx, b=(v-cy)/fy ; il touche le sol à
// t = H / (b·cosθ + sinθ) ; z = t·(cosθ − b·sinθ) ; x = a·t.
bool CameraModel::rowToGround(float v, float& z, float& xPerPixel) const {
  float b = (v - cy_) / fy_;
  float den = b * cp_ + sp_;
  if (den < 1e-3f) return false;
  float t = h_ / den;
  z = t * (cp_ - b * sp_);
  xPerPixel = t / fx_;
  return z > 0.f;
}

bool CameraModel::imageToGround(float u, float v, float& x, float& z) const {
  float k;
  if (!rowToGround(v, z, k)) return false;
  x = (u - cx_) * k;
  return true;
}
