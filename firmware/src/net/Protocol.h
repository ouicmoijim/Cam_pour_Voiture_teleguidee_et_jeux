// =============================================================================
//  Protocol.h — format des messages WebSocket entre l'ESP32 et l'app.
//  (Même description dans app/js/net/Connection.js : les garder identiques.)
//
//  ESP32 → app, message BINAIRE = une image :
//    0  u8  'K'          1  u8  'C'          2  u8  version (1)   3  u8  type (1 = JPEG)
//    4  u32 numéro d'image                    8  u32 instant de capture (µs, horloge ESP32)
//    12 u16 largeur      14 u16 hauteur       16… données JPEG
//  (petit-boutiste)
//
//  app → ESP32, message TEXTE = une commande, mots séparés par des espaces :
//    "ping <n>"          → réponse "pong <n>"  (mesure de l'aller-retour)
//    "cam <taille> <q>"  → taille 0-3 (QVGA, HVGA, VGA, SVGA), qualité JPEG 4-63
//    "info"              → réponse "info {json}" (taille, qualité, fps, débit)
//  Réservé au volet "controle" : "drv <seq> <gaz> <direction>".
//
//  ESP32 → app, message TEXTE : "pong <n>" ou "info {json}".
// =============================================================================
#pragma once
#include <stdint.h>

namespace proto {
constexpr uint8_t MAGIC0 = 'K', MAGIC1 = 'C', VERSION = 1;
constexpr uint8_t TYPE_JPEG = 1;
constexpr int HEADER_SIZE = 16;

static inline void putU16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void putU32(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static inline void writeHeader(uint8_t* p, uint32_t frameId, uint32_t captureUs, uint16_t w, uint16_t h) {
  p[0] = MAGIC0; p[1] = MAGIC1; p[2] = VERSION; p[3] = TYPE_JPEG;
  putU32(p + 4, frameId);
  putU32(p + 8, captureUs);
  putU16(p + 12, w);
  putU16(p + 14, h);
}
}  // namespace proto
