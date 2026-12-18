// =============================================================================
//  RandomSpawner — choisit QUOI faire apparaître (tirage pondéré) et OÙ
//  (point aléatoire sur le sol détecté, jamais hors de la zone reconnue).
// =============================================================================
#pragma once
#include <stdint.h>
#include "core/FastMath.h"
#include "game/GameTypes.h"

class CameraModel;
struct GroundResult;

class RandomSpawner {
 public:
  void begin(uint32_t seed, const SpawnDef* defs, int count);
  int pickDef();
  // Cherche un point du sol (repère voiture) respectant distance, largeur,
  // empreinte entièrement sur le sol et espacement avec les autres objets.
  bool findSpawnPoint(const GroundResult& g, const CameraModel& cam, const Entity* ents, int n,
                      float sizeM, float& x, float& z);
  // Vrai si c'est le moment de faire apparaître quelque chose.
  bool due(uint32_t nowMs, int activeCount);
  void reset(uint32_t nowMs) { nextMs_ = nowMs; }
  fm::Rng& rng() { return rng_; }

 private:
  fm::Rng rng_;
  const SpawnDef* defs_ = nullptr;
  int count_ = 0;
  uint32_t totalWeight_ = 0;
  uint32_t nextMs_ = 0;
};
