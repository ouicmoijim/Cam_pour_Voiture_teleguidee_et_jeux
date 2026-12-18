// =============================================================================
//  GameManager — logique de la course :
//   Titre → Compte à rebours → Course (chrono) → Arrivée → (rejouer)
//  • déplace les objets virtuels avec le mouvement estimé de la voiture
//  • fait apparaître les objets (RandomSpawner) sur le sol détecté
//  • ramassage devant le pare-chocs, combos, boîtes à objets (roulette),
//    pièges, power-ups, meilleur score (mémoire NVS)
//  • pilote les effets (EffectManager) selon les événements du jeu
//  • dessine le monde (objets posés au sol) — l'interface est dans GameUI
// =============================================================================
#pragma once
#include <stdint.h>
#include "game/GameTypes.h"
#include "game/RandomSpawner.h"
#include "vision/VisualOdometry.h"
#include "core/Gfx.h"

class GifManager;
class EffectManager;
class CameraModel;
struct GroundResult;

class GameManager {
 public:
  void begin(GifManager* gifs, EffectManager* fx, const CameraModel* cam);
  void update(const GroundResult& g, const MotionEstimate& motion, float voSpeedMs, uint32_t nowMs);
  void drawWorld(Canvas& c, const GroundResult& g, uint32_t nowMs);
  const GameSnapshot& snapshot() const { return snap_; }

  // Commandes (API web aujourd'hui ; télécommande / "provocateur" plus tard).
  // Sûres depuis une autre tâche : simples drapeaux lus dans update().
  void requestStart() { startReq_ = true; }
  void requestUseItem() { useReq_ = true; }
  void setExternalSpeed(float ms) { extSpeed_ = ms; extSpeedValid_ = true; }

 private:
  void resetRace(uint32_t now);
  void enterState(RaceState s, uint32_t now);
  void moveEntities(const MotionEstimate& m, float dt);
  void spawn(const GroundResult& g, uint32_t now);
  void updateEntities(uint32_t now);
  void collect(Entity& e, uint32_t now);
  void useItem(uint32_t now);
  void popup(int x, int y, const char* txt, uint16_t col, uint32_t now);
  void banner(const char* txt, uint16_t top, uint16_t bottom, uint32_t dur, uint32_t now);
  void buildSnapshot(uint32_t now);

  GifManager* gifs_ = nullptr;
  EffectManager* fx_ = nullptr;
  const CameraModel* cam_ = nullptr;
  RandomSpawner spawner_;
  int16_t spriteIds_[16];

  Entity ents_[cfg::GAME_MAX_ENTITIES];
  Popup popups_[MAX_POPUPS];
  Banner banner_;
  GameSnapshot snap_;

  RaceState state_ = RaceState::Title;
  uint32_t stateStart_ = 0, lastMs_ = 0;
  int32_t score_ = 0, best_ = 0;
  int16_t coins_ = 0, combo_ = 0;
  bool newBest_ = false;
  uint32_t lastCoinMs_ = 0;
  float speedMs_ = 0.f;
  PowerUp held_ = PowerUp::None;
  bool roulette_ = false;
  uint32_t rouletteStart_ = 0;
  uint32_t turboUntil_ = 0, shieldUntil_ = 0, megaUntil_ = 0, stunUntil_ = 0;
  int lastCountdown_ = -1;

  volatile bool startReq_ = false, useReq_ = false;
  volatile float extSpeed_ = 0.f;
  volatile bool extSpeedValid_ = false;
};
