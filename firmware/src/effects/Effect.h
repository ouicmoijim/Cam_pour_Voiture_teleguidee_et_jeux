// =============================================================================
//  Effect — interface commune des effets plein écran.
//  Un effet lit src et écrit dst (jamais en place : les déformations lisent
//  n'importe où dans l'image). renderRows() doit être sûr quand deux cœurs
//  traitent des rangées disjointes en même temps → tout l'état par image est
//  calculé avant, dans prepare().
// =============================================================================
#pragma once
#include <stdint.h>
#include "core/Gfx.h"

class Effect {
 public:
  virtual ~Effect() {}
  virtual const char* name() const = 0;
  // Une fois par image, mono-tâche : tables, aléatoire, animation.
  virtual void prepare(uint32_t nowMs, float intensity) = 0;
  // Rangées [y0, y1) ; peut tourner en parallèle sur l'autre cœur.
  virtual void renderRows(const uint16_t* src, uint16_t* dst, int y0, int y1) = 0;
  // Surimpressions après la déformation (lignes de vitesse…), mono-tâche.
  virtual void post(Canvas& dst, uint32_t nowMs, float intensity) { (void)dst; (void)nowMs; (void)intensity; }
};
