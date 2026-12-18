#include "game/SpawnTable.h"

// sprite       placeholder                  type                    rendu                 taille  flotte  vie(ms) poids pts
const SpawnDef kSpawnTable[] = {
  {"coin",     PlaceholderShape::Coin,    EntityKind::Coin,       RenderMode::Billboard, 0.07f, 0.015f, 14000, 60,  10},
  {"itembox",  PlaceholderShape::ItemBox, EntityKind::ItemBox,    RenderMode::Billboard, 0.09f, 0.030f, 16000, 14,   2},
  {"hazard",   PlaceholderShape::Hazard,  EntityKind::Hazard,     RenderMode::Billboard, 0.08f, 0.000f, 16000, 10, -20},
  {"glitchbug",PlaceholderShape::Ring,    EntityKind::GlitchTrap, RenderMode::Billboard, 0.07f, 0.040f, 12000,  6, -10},
  {"boostpad", PlaceholderShape::Boost,   EntityKind::BoostPad,   RenderMode::Decal,     0.28f, 0.000f, 16000, 10,   5},
};
const int kSpawnCount = sizeof(kSpawnTable) / sizeof(kSpawnTable[0]);

const char* powerUpName(PowerUp p) {
  switch (p) {
    case PowerUp::Turbo:  return "TURBO";
    case PowerUp::Shield: return "BOUCLIER";
    case PowerUp::Mega:   return "MEGA X2";
    default:              return "";
  }
}
