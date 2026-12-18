// =============================================================================
//  Color.h — pixels RGB565 dans l'ORDRE D'OCTETS DE LA CAMÉRA.
//
//  esp32-camera livre le RGB565 "gros-boutiste" : octet 0 = RRRRRGGG,
//  octet 1 = GGGBBBBB. Lu comme uint16_t sur l'ESP32 (petit-boutiste), la
//  valeur est donc l'inverse du RGB565 "standard". On garde CE format partout
//  (caméra, sprites, effets, encodeur JPEG) → zéro conversion par image.
//  Masques des canaux dans ce format : R=0x00F8  G=0xE007  B=0x1F00.
// =============================================================================
#pragma once
#include <stdint.h>

namespace color {

constexpr uint16_t MASK_R = 0x00F8;
constexpr uint16_t MASK_G = 0xE007;
constexpr uint16_t MASK_B = 0x1F00;

constexpr uint16_t swap16(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

// RGB 8 bits → pixel caméra (constexpr : utilisable pour des constantes).
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return swap16((uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)));
}

// Pixel caméra → RGB565 standard / inverse.
static inline uint16_t toStd(uint16_t p) { return __builtin_bswap16(p); }
static inline uint16_t fromStd(uint16_t s) { return __builtin_bswap16(s); }

static inline void unpack(uint16_t p, uint8_t& r, uint8_t& g, uint8_t& b) {
  uint16_t v = toStd(p);
  r = (uint8_t)((v >> 8) & 0xF8); r |= r >> 5;
  g = (uint8_t)((v >> 3) & 0xFC); g |= g >> 6;
  b = (uint8_t)((v << 3) & 0xF8); b |= b >> 5;
}

// Luminance 0-255 approximative (sans expansion des bits bas, assez précis).
static inline uint8_t luma(uint16_t p) {
  uint16_t v = toStd(p);
  uint32_t r = (v >> 8) & 0xF8, g = (v >> 3) & 0xFC, b = (v << 3) & 0xF8;
  return (uint8_t)((r * 77 + g * 150 + b * 29) >> 8);
}

// Mélange alpha a ∈ [0,32] (0 = dst, 32 = src). Astuce 32 bits : les trois
// canaux sont écartés (G en haut) pour faire les 3 multiplications d'un coup.
// Somme a + (32-a) = 32 → aucun débordement entre champs (vérifié : G max
// = 63*32 << 21 = 0xFC000000).
static inline uint16_t blend(uint16_t dst, uint16_t src, uint32_t a) {
  if (a >= 32) return src;
  if (a == 0) return dst;
  uint32_t d = toStd(dst), s = toStd(src);
  d = (d | (d << 16)) & 0x07E0F81Fu;
  s = (s | (s << 16)) & 0x07E0F81Fu;
  uint32_t r = ((s * a + d * (32 - a)) >> 5) & 0x07E0F81Fu;
  return fromStd((uint16_t)(r | (r >> 16)));
}

// Mélange 50/50 très rapide, directement en format caméra.
// En format standard : ((a & 0xF7DE) >> 1) + ((b & 0xF7DE) >> 1).
static inline uint16_t half(uint16_t a, uint16_t b) {
  uint16_t sa = toStd(a), sb = toStd(b);
  return fromStd((uint16_t)(((sa & 0xF7DE) >> 1) + ((sb & 0xF7DE) >> 1)));
}

// Multiplie la luminosité : k en Q8 (256 = inchangé, 512 = x2, saturé).
static inline uint16_t scale(uint16_t p, uint32_t k) {
  uint32_t v = toStd(p);
  uint32_t r = ((v >> 11) & 0x1F) * k >> 8;
  uint32_t g = ((v >> 5) & 0x3F) * k >> 8;
  uint32_t b = (v & 0x1F) * k >> 8;
  if (r > 31) r = 31;
  if (g > 63) g = 63;
  if (b > 31) b = 31;
  return fromStd((uint16_t)((r << 11) | (g << 5) | b));
}

static inline uint16_t invert(uint16_t p) { return (uint16_t)~p; }

// Palette "cartoon" (couleurs saturées) utilisée par l'UI et les placeholders.
namespace pal {
constexpr uint16_t BLACK   = rgb(0, 0, 0);
constexpr uint16_t WHITE   = rgb(255, 255, 255);
constexpr uint16_t INK     = rgb(20, 12, 40);      // contour violet très sombre
constexpr uint16_t RED     = rgb(240, 40, 50);
constexpr uint16_t ORANGE  = rgb(255, 140, 0);
constexpr uint16_t YELLOW  = rgb(255, 220, 0);
constexpr uint16_t GOLD    = rgb(255, 180, 20);
constexpr uint16_t GREEN   = rgb(60, 220, 60);
constexpr uint16_t CYAN    = rgb(0, 220, 255);
constexpr uint16_t BLUE    = rgb(30, 90, 255);
constexpr uint16_t NAVY    = rgb(20, 30, 110);
constexpr uint16_t PURPLE  = rgb(170, 60, 255);
constexpr uint16_t PINK    = rgb(255, 80, 200);
constexpr uint16_t GREY    = rgb(130, 130, 150);
constexpr uint16_t DARK    = rgb(40, 40, 60);
}  // namespace pal

}  // namespace color
