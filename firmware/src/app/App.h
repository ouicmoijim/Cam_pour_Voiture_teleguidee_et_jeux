// =============================================================================
//  App — assemble tous les modules et le pipeline à deux cœurs :
//
//   CŒUR 0  [vision]  caméra → GroundDetection → VisualOdometry ─┐ (file de
//           + Wi-Fi, serveurs HTTP, aide aux effets (fxWorker)    │  2 slots)
//   CŒUR 1  [rendu]   GameManager → sprites → effets → HUD → JPEG ┘→ FrameStore
//
//  Les images sont traitées SUR PLACE dans le tampon de la caméra (aucune copie
//  de 150 Ko). Si le rendu est en retard, la vision continue d'analyser
//  (stabilité temporelle + odométrie cumulée) et rend l'image aussitôt.
// =============================================================================
#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "camera/CameraManager.h"
#include "storage/Storage.h"
#include "vision/CameraModel.h"
#include "vision/GroundDetection.h"
#include "vision/VisualOdometry.h"
#include "sprites/GifManager.h"
#include "effects/RadialLut.h"
#include "effects/EffectManager.h"
#include "effects/GlitchEffect.h"
#include "effects/WaveEffect.h"
#include "effects/SpeedEffect.h"
#include "core/ParallelRunner.h"
#include "game/GameManager.h"
#include "ui/GameUI.h"
#include "net/FrameStore.h"
#include "net/NetworkManager.h"
#include "net/StreamServer.h"

class App {
 public:
  App() : wave_(&lut_), speed_(&lut_) {}
  bool begin();
  void printStats();

 private:
  struct FrameSlot {
    camera_fb_t*   fb = nullptr;
    GroundResult   ground;
    MotionEstimate motion;
  };
  static void visionEntry(void* self) { static_cast<App*>(self)->visionLoop(); }
  static void renderEntry(void* self) { static_cast<App*>(self)->renderLoop(); }
  void visionLoop();
  void renderLoop();
  bool encode(const uint16_t* img);

  CameraManager  camera_;
  Storage        storage_;
  CameraModel    camModel_;
  GroundDetection ground_;
  VisualOdometry vo_;
  GifManager     gifs_;
  RadialLut      lut_;
  GlitchEffect   glitch_;
  WaveEffect     wave_;
  SpeedEffect    speed_;
  ParallelRunner runner_;
  EffectManager  fx_;
  GameManager    game_;
  GameUI         ui_;
  FrameStore     frames_;
  NetworkManager net_;
  StreamServer   server_;
  ServerContext  serverCtx_;

  FrameSlot      slots_[2];
  GroundResult   scratchGround_;
  MotionEstimate pendingMotion_;
  QueueHandle_t  freeQ_ = nullptr, readyQ_ = nullptr;
  uint16_t*      fxA_ = nullptr;
  uint16_t*      fxB_ = nullptr;

  volatile int   debugMode_ = 0;
  volatile bool  showPerf_ = false;
  PerfStats      perf_;
  uint32_t       framesOut_ = 0, statsStartMs_ = 0, statsFrames_ = 0;
};
