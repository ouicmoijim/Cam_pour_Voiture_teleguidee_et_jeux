// =============================================================================
//  SpriteRenderer — dessin des animations "dans" la scène réelle.
//
//  Deux modes :
//   • Billboard : sprite debout sur le sol (pièces, boîtes…), taille réglée
//     par la distance (perspective), ombre portée projetée sur le plan du sol.
//   • Decal : sprite couché À PLAT sur le sol (flaque, flèche, zone turbo),
//     déformé en vraie perspective par homographie inverse rangée par rangée,
//     et masqué là où la détection dit "pas du sol" (occlusion par obstacles).
//  Intégration visuelle : luminosité calée sur l'éclairage de la scène, voile
//  de distance (fog) vers la couleur du sol, fondu d'apparition/disparition.
// =============================================================================
#pragma once
#include <stdint.h>
#include "core/Gfx.h"
#include "sprites/GifManager.h"

class CameraModel;
struct GroundResult;

struct SpriteLook {
  uint8_t  alpha = 32;          // opacité globale 0..32
  uint16_t brightness = 256;    // Q8 (256 = inchangé)
  uint16_t fogColor = 0;
  uint8_t  fog = 0;             // 0..32 mélange vers fogColor
  bool     flipX = false;
};

struct ScreenRect {
  int x = 0, y = 0, w = 0, h = 0;
  bool visible = false;
  int cx() const { return x + w / 2; }
  int cy() const { return y + h / 2; }
};

namespace SpriteRenderer {

void drawScaled(Canvas& c, const SpriteFrameView& f, int x, int y, int dw, int dh, const SpriteLook& look);

ScreenRect drawBillboard(Canvas& c, const CameraModel& cam, const AnimatedSprite& spr, int frame,
                         float x, float z, float worldH, float liftM, const SpriteLook& look);

void drawShadow(Canvas& c, const CameraModel& cam, float x, float z, float radiusM, uint8_t alpha);

ScreenRect drawDecal(Canvas& c, const CameraModel& cam, const SpriteFrameView& f, float x, float z,
                     float sizeM, float rotRad, const SpriteLook& look, const GroundResult* ground);

}  // namespace SpriteRenderer
