// =============================================================================
//  GameTypes.h — types partagés par la logique de jeu et l'interface.
// =============================================================================
#pragma once
#include <stdint.h>
#include "Config.h"
#include "sprites/GifManager.h"

enum class EntityKind : uint8_t { Coin, ItemBox, Hazard, GlitchTrap, BoostPad };
enum class RenderMode : uint8_t { Billboard, Decal };
enum class PowerUp : uint8_t { None = 0, Turbo, Shield, Mega, Count };
enum class RaceState : uint8_t { Title, Countdown, Racing, Finished };

// Une ligne de game/SpawnTable.cpp = un type d'objet qui peut apparaître.
struct SpawnDef {
  const char*      sprite;       // nom du fichier .spr (sans extension)
  PlaceholderShape placeholder;  // forme de test si le fichier manque
  EntityKind       kind;
  RenderMode       mode;
  float            sizeM;        // hauteur (billboard) ou côté (decal), en mètres
  float            hoverM;       // flottement au-dessus du sol
  uint32_t         lifetimeMs;
  uint16_t         weight;       // probabilité relative d'apparition
  int16_t          points;
};

enum class EntityState : uint8_t { Appearing, Alive, Collected, Vanishing };

struct Entity {
  bool        active = false;
  uint8_t     def = 0;
  int16_t     sprite = -1;
  EntityState state = EntityState::Appearing;
  float       x = 0, z = 0, rot = 0;   // repère voiture (m, rad)
  float       visibility = 1.f;        // 1 = posé sur du sol visible
  uint32_t    bornMs = 0, stateMs = 0;
  uint16_t    animOffset = 0;          // désynchronise les animations
  int16_t     sx = 0, sy = 0;          // dernière position écran (popups)
};

struct Popup {
  bool     active = false;
  char     text[12] = {0};
  int16_t  x = 0, y = 0;
  uint16_t color = 0xFFFF;
  uint32_t startMs = 0;
};

struct Banner {
  bool     active = false;
  char     text[16] = {0};
  uint16_t top = 0xFFFF, bottom = 0xFFFF;
  uint32_t startMs = 0, durationMs = 0;
};

constexpr int MAX_POPUPS = 6;

// Tout ce que l'interface a besoin de savoir, figé une fois par image.
struct GameSnapshot {
  RaceState state = RaceState::Title;
  uint32_t  stateElapsedMs = 0;
  uint32_t  timeLeftMs = cfg::GAME_RACE_MS;
  int32_t   score = 0, best = 0;
  int16_t   coins = 0, combo = 0;
  bool      newBest = false;
  float     speedKmh = 0.f;
  float     speedRatio = 0.f;          // 0-1 pour la jauge
  PowerUp   held = PowerUp::None;
  bool      rouletteActive = false;
  PowerUp   rouletteShow = PowerUp::None;
  uint32_t  turboLeftMs = 0, shieldLeftMs = 0, megaLeftMs = 0, stunLeftMs = 0;
  uint8_t   activeEntities = 0;
  Popup     popups[MAX_POPUPS];
  Banner    banner;
};

const char* powerUpName(PowerUp p);
