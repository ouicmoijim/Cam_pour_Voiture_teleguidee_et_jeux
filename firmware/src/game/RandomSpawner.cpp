#include "game/RandomSpawner.h"
#include "vision/CameraModel.h"
#include "vision/GroundDetection.h"
#include <math.h>

using namespace cfg;

void RandomSpawner::begin(uint32_t seed, const SpawnDef* defs, int count) {
  rng_.seed(seed);
  defs_ = defs;
  count_ = count;
  totalWeight_ = 0;
  for (int i = 0; i < count; ++i) totalWeight_ += defs[i].weight;
}

int RandomSpawner::pickDef() {
  if (!totalWeight_) return 0;
  uint32_t r = rng_.next() % totalWeight_;
  for (int i = 0; i < count_; ++i) {
    if (r < defs_[i].weight) return i;
    r -= defs_[i].weight;
  }
  return count_ - 1;
}

bool RandomSpawner::due(uint32_t now, int active) {
  if (active >= GAME_TARGET_ENTITIES || (int32_t)(now - nextMs_) < 0) return false;
  // intervalle irrégulier : ±50 % autour de la valeur de base
  nextMs_ = now + GAME_SPAWN_INTERVAL_MS / 2 + rng_.next() % GAME_SPAWN_INTERVAL_MS;
  return true;
}

bool RandomSpawner::findSpawnPoint(const GroundResult& g, const CameraModel& cam, const Entity* ents,
                                   int n, float sizeM, float& outX, float& outZ) {
  if (!g.valid) return false;
  for (int attempt = 0; attempt < 40; ++attempt) {
    int c = rng_.range(2, GroundResult::W - 3);
    int top = g.top[c];
    if (top >= GroundResult::H - 1) continue;
    // biais vers le haut de la zone (= loin) : l'objet arrive vers la voiture
    float u01 = rng_.uniform();
    int r = top + (int)((GroundResult::H - 1 - top) * u01 * u01);
    float u = c * GD_CELL + GD_CELL * 0.5f + rng_.uniform(-1.5f, 1.5f);
    float v = r * GD_CELL + GD_CELL * 0.5f + rng_.uniform(-1.5f, 1.5f);
    float x, z;
    if (!cam.imageToGround(u, v, x, z)) continue;
    if (z < GAME_SPAWN_MIN_Z || z > GAME_SPAWN_MAX_Z || fabsf(x) > GAME_SPAWN_MAX_X) continue;
    // empreinte : rayon de l'objet projeté en pixels, tout doit être du sol
    float uu, vv, depth;
    if (!cam.groundToImage(x, z, uu, vv, depth)) continue;
    int rpx = (int)fmaxf(2.f, sizeM * 0.6f * cam.fx() / depth);
    if (!g.footprintIsGround((int)uu, (int)vv, rpx)) continue;
    bool crowded = false;
    for (int i = 0; i < n && !crowded; ++i) {
      if (!ents[i].active) continue;
      float dx = ents[i].x - x, dz = ents[i].z - z;
      crowded = dx * dx + dz * dz < GAME_SPAWN_SPACING_M * GAME_SPAWN_SPACING_M;
    }
    if (crowded) continue;
    outX = x;
    outZ = z;
    return true;
  }
  return false;
}
