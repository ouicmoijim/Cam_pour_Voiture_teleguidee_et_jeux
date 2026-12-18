// =============================================================================
//  EffectManager — active/désactive les effets, gère leur intensité dans le
//  temps (enveloppe attaque / maintien / relâche) et les enchaîne en
//  ping-pong entre deux tampons PSRAM. Les déformations tournent sur les deux
//  cœurs (ParallelRunner).
//
//  Déclencheurs : trigger() (impulsion temporisée) et setBase() (niveau
//  continu, ex. vitesse). Appelables depuis n'importe quelle tâche → c'est ici
//  que se branchera le futur "provocateur".
// =============================================================================
#pragma once
#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include "effects/Effect.h"

class ParallelRunner;

enum class FxId : uint8_t { Wave = 0, Speed = 1, Glitch = 2, Count = 3 };   // ordre d'application

class EffectManager {
 public:
  void begin(ParallelRunner* runner);
  void add(FxId id, Effect* fx);

  void trigger(FxId id, float intensity, uint32_t durationMs, uint32_t attackMs = 150, uint32_t releaseMs = 450);
  void setBase(FxId id, float intensity);
  void stop(FxId id);
  void stopAll();
  void setEnabled(FxId id, bool on);
  int  idByName(const char* name) const;          // "glitch", "wave", "speed" → id ou -1

  // Applique les effets actifs ; renvoie le tampon contenant l'image finale
  // (src lui-même si aucun effet n'est actif : aucune copie).
  uint16_t* apply(uint16_t* src, uint16_t* bufA, uint16_t* bufB, int w, int h, uint32_t nowMs);
  float intensity(FxId id) const { return slots_[(int)id].current; }
  uint32_t lastMicros() const { return lastUs_; }

 private:
  struct Slot {
    Effect*  fx = nullptr;
    bool     enabled = true;
    float    base = 0.f;
    float    peak = 0.f;
    uint32_t start = 0, attack = 0, hold = 0, release = 0;
    float    current = 0.f;
  };
  float evaluate(Slot& s, uint32_t now);
  Slot slots_[(int)FxId::Count];
  ParallelRunner* runner_ = nullptr;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  uint32_t lastUs_ = 0;
};
