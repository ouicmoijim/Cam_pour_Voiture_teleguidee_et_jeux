// =============================================================================
//  GifManager — bibliothèque d'animations (suites de 3-4 PNG → fichier .spr).
//
//  Les PNG/GIF sont convertis SUR LE PC par tools/png2spr.py en fichiers .spr
//  (pixels RGB565 déjà dans l'ordre caméra + plan alpha 8 bits) : aucun
//  décodeur PNG sur l'ESP32, chargement = simple lecture vers la PSRAM.
//
//  Format .spr (petit-boutiste) :
//    0  char[4]  "KSPR"          4  u16 version (1)
//    6  u16 largeur              8  u16 hauteur
//    10 u16 nb d'images         12  u16 flags (bit0 boucle, bit1 aller-retour)
//    14 u16 ancre X             16  u16 ancre Y   (pixel posé sur le sol)
//    18 ..31 réservé (0)
//    32 u16 durée[nb] (ms)
//    puis pour chaque image : couleurs u16[w*h] puis alpha u8[w*h]
//
//  Pour ajouter une animation : déposer "nom.spr" dans /sprites (SD ou
//  LittleFS) et la référencer par son nom dans game/SpawnTable.cpp.
//  Si un fichier manque, un placeholder procédural est généré en mémoire.
// =============================================================================
#pragma once
#include <stdint.h>
#include "Config.h"

class Storage;

enum class PlaceholderShape : uint8_t { Coin, ItemBox, Hazard, Boost, Ring };

struct SpriteFrameView {
  const uint16_t* color = nullptr;
  const uint8_t* alpha = nullptr;
  int w = 0, h = 0;
  bool ok() const { return color != nullptr; }
};

struct AnimatedSprite {
  char     name[20] = {0};
  uint16_t w = 0, h = 0;
  uint16_t frameCount = 0;
  uint16_t anchorX = 0, anchorY = 0;
  uint16_t flags = 1;
  uint16_t durations[cfg::SPR_MAX_FRAMES] = {0};
  uint32_t totalMs = 0;
  uint16_t* color = nullptr;      // frameCount * w * h (PSRAM)
  uint8_t*  alpha = nullptr;      // frameCount * w * h (PSRAM)
  bool placeholder = false;

  static constexpr uint16_t FLAG_LOOP = 1, FLAG_PINGPONG = 2;

  int frameAt(uint32_t elapsedMs) const;    // gère boucle / aller-retour / une fois
  bool finished(uint32_t elapsedMs) const { return !(flags & FLAG_LOOP) && elapsedMs >= totalMs; }
  SpriteFrameView frame(int i) const;
};

class GifManager {
 public:
  void begin(Storage* storage);
  int loadFile(void* fsPtr, const char* path);   // fs::FS*, renvoie id ou -1
  int find(const char* name) const;
  // Renvoie l'id du sprite "name" ; génère un placeholder s'il n'existe pas.
  int ensure(const char* name, PlaceholderShape shape, int size = 32);
  const AnimatedSprite* get(int id) const { return (id >= 0 && id < count_) ? &sprites_[id] : nullptr; }
  int count() const { return count_; }
  size_t memoryUsed() const { return used_; }

 private:
  int allocSlot(const char* name, int w, int h, int frames);
  void makePlaceholder(AnimatedSprite& s, PlaceholderShape shape);
  AnimatedSprite sprites_[cfg::SPR_MAX_SPRITES];
  int count_ = 0;
  size_t used_ = 0;
};
