// =============================================================================
//  CameraModel — géométrie sténopé d'une caméra fixe au-dessus d'un sol plat.
//
//  Repère voiture (mètres) : x = droite, z = devant, sol en y = 0.
//  Caméra à la hauteur H, inclinée vers le bas d'un angle θ, sans roulis.
//  Conséquence très utile : chaque RANGÉE d'image correspond à une distance z
//  constante, et x varie linéairement le long de la rangée → l'homographie
//  sol↔image se calcule par rangée avec une seule division.
// =============================================================================
#pragma once

class CameraModel {
 public:
  void configure(float hfovDeg, float heightM, float pitchDeg, int w, int h);

  // Sol → image. depth = profondeur caméra (pour l'échelle). false si derrière.
  bool groundToImage(float x, float z, float& u, float& v, float& depth) const;
  // Image → sol. false si le pixel regarde au-dessus de l'horizon.
  bool imageToGround(float u, float v, float& x, float& z) const;
  // Pour une rangée v : distance z et pente dx/du (x = (u - cx) * slope).
  bool rowToGround(float v, float& z, float& xPerPixel) const;

  float horizonV() const { return horizonV_; }
  float fx() const { return fx_; }
  float cx() const { return cx_; }
  float cy() const { return cy_; }
  float height() const { return h_; }
  float sinPitch() const { return sp_; }
  float cosPitch() const { return cp_; }

 private:
  float fx_ = 1, fy_ = 1, cx_ = 0, cy_ = 0, h_ = 0.1f, sp_ = 0, cp_ = 1, horizonV_ = 0;
};
