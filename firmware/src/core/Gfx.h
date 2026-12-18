// =============================================================================
//  Gfx.h — dessin 2D logiciel sur un tampon RGB565 (format caméra).
//  Toutes les primitives coupent (clip) aux bords : on peut dessiner à moitié
//  hors écran sans risque. alpha = 0..32 (32 = opaque).
// =============================================================================
#pragma once
#include <stdint.h>

struct Canvas {
  uint16_t* px = nullptr;
  int w = 0, h = 0;
  inline uint16_t* row(int y) { return px + y * w; }
  inline bool inside(int x, int y) const { return (unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h; }
};

namespace gfx {

void hline(Canvas& c, int x0, int x1, int y, uint16_t col, uint8_t a = 32);
void vline(Canvas& c, int x, int y0, int y1, uint16_t col, uint8_t a = 32);
void fillRect(Canvas& c, int x, int y, int w, int h, uint16_t col, uint8_t a = 32);
void rect(Canvas& c, int x, int y, int w, int h, int thick, uint16_t col);
void fillRoundRect(Canvas& c, int x, int y, int w, int h, int r, uint16_t col, uint8_t a = 32);
void fillCircle(Canvas& c, int cx, int cy, int r, uint16_t col, uint8_t a = 32);
void ring(Canvas& c, int cx, int cy, int rOut, int rIn, uint16_t col, uint8_t a = 32);
void fillEllipse(Canvas& c, int cx, int cy, int rx, int ry, uint16_t col, uint8_t a = 32);
void line(Canvas& c, int x0, int y0, int x1, int y1, uint16_t col, uint8_t a = 32);
void thickLine(Canvas& c, float x0, float y0, float x1, float y1, float thick, uint16_t col, uint8_t a = 32);
void fillTriangle(Canvas& c, float x0, float y0, float x1, float y1, float x2, float y2,
                  uint16_t col, uint8_t a = 32);
// Secteur d'anneau entre deux angles (degrés, 0 = droite, sens horaire écran).
void arc(Canvas& c, int cx, int cy, int rIn, int rOut, float a0Deg, float a1Deg, uint16_t col, uint8_t a = 32);
void star(Canvas& c, float cx, float cy, float rOut, float rIn, int points, float rotDeg, uint16_t col);
void checker(Canvas& c, int x, int y, int w, int h, int cell, int offset, uint16_t c1, uint16_t c2);

// Panneau "cartoon" : contour épais sombre, remplissage deux tons, reflet.
void panel(Canvas& c, int x, int y, int w, int h, int r, uint16_t top, uint16_t bottom,
           uint16_t outline, int outlineW = 2, uint8_t a = 32);

// ---------------------------------------------------------------- Texte ----
enum class Align : uint8_t { Left, Center, Right };

struct TextStyle {
  float    scale    = 2.f;               // taille d'un pixel de police (peut être fractionnaire)
  uint16_t top      = 0xFFFF;            // couleur moitié haute du glyphe
  uint16_t bottom   = 0xFFFF;            // couleur moitié basse (dégradé cartoon)
  uint16_t outline  = 0x0000;
  int      outlineW = 1;                 // 0 = sans contour
  int      shadow   = 0;                 // décalage de l'ombre portée (px)
  float    spacing  = 0.f;               // espacement additionnel (px police)
};

int textWidth(const char* s, float scale, float spacing = 0.f);
int textHeight(float scale);
void text(Canvas& c, int x, int y, const char* s, const TextStyle& st, Align al = Align::Left);

}  // namespace gfx
