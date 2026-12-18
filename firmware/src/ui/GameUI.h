// =============================================================================
//  GameUI — HUD cartoon dessiné par programme (aucun moteur, aucune image) :
//  score, pièces, combo, chrono, case d'objet + roulette, compteur de vitesse
//  à aiguille, jauges de power-ups, textes "+10" flottants, bannières
//  animées (GO!, TURBO!…), feux + compte à rebours, écran titre, arrivée.
//  Style : couleurs saturées, contours épais sombres, reflets, "pop" élastique.
//  + vues de débogage de la détection du sol.
// =============================================================================
#pragma once
#include <stdint.h>
#include "core/Gfx.h"
#include "game/GameTypes.h"

struct GroundResult;
class CameraModel;

struct PerfStats {
  float fps = 0.f;
  uint32_t visionUs = 0, renderUs = 0, fxUs = 0, jpegUs = 0;
  uint32_t jpegBytes = 0;
  uint32_t droppedFrames = 0;
  float groundCoverage = 0.f, groundConfidence = 0.f;
  int voPatches = 0;
};

class GameUI {
 public:
  void draw(Canvas& c, const GameSnapshot& s, uint32_t nowMs);
  // mode 1 : masque + frontière + graine ; mode 2 : carte de probabilité
  void drawGroundDebug(Canvas& c, const GroundResult& g, const CameraModel& cam, int mode);
  void drawPerf(Canvas& c, const PerfStats& p);

 private:
  void drawScore(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawTimer(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawItemSlot(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawSpeedometer(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawPowerBars(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawPopups(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawBanner(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawCountdown(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawTitle(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawFinish(Canvas& c, const GameSnapshot& s, uint32_t now);
  void drawCoinIcon(Canvas& c, int cx, int cy, int r, uint32_t now);
  void drawPowerIcon(Canvas& c, int cx, int cy, int size, PowerUp p, uint32_t now);
  void wavyText(Canvas& c, int cx, int y, const char* s, const gfx::TextStyle& st, float t, float amp);

  int32_t shownScore_ = 0;     // le score affiché "roule" vers le vrai score
  uint32_t lastScoreMs_ = 0;
  int32_t lastScore_ = 0;
  uint32_t scoreBumpMs_ = 0;
};
