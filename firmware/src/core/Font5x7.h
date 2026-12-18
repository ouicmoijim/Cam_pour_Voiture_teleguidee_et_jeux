// =============================================================================
//  Font5x7.h — police bitmap 5x7 (ASCII 0x20 à 0x5A, minuscules → majuscules).
//  Chaque caractère = 5 colonnes, bit 0 = rangée du haut.
// =============================================================================
#pragma once
#include <stdint.h>

namespace font {
constexpr int GLYPH_W = 5;
constexpr int GLYPH_H = 7;
constexpr int ADVANCE = 6;     // 5 colonnes + 1 d'espacement
// Renvoie les 5 colonnes du glyphe (espace si caractère inconnu).
const uint8_t* glyph(char c);
}  // namespace font
