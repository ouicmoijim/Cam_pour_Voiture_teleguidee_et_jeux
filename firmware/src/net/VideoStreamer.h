// =============================================================================
//  VideoStreamer — pousse chaque image JPEG au téléphone par WebSocket.
//
//  Pourquoi WebSocket plutôt que MJPEG HTTP : un seul canal pour la vidéo ET
//  les commandes, aucune mise en tampon du navigateur, et l'app reçoit les
//  octets de l'image (elle peut lire les pixels pour la détection du sol).
//
//  Latence : l'envoi est synchrone. Tant que l'image n'est pas partie, on n'en
//  capture pas d'autre ; avec CAMERA_GRAB_LATEST la suivante est donc toujours
//  la plus récente → jamais de file d'attente qui accumule du retard.
// =============================================================================
#pragma once
#include <stdint.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class CameraManager;

class VideoStreamer {
 public:
  bool begin(CameraManager* cam);
  void attach(httpd_handle_t server) { hd_ = server; }
  const httpd_uri_t* wsUri();          // à enregistrer AVANT le handler générique
  void printStats();

 private:
  static esp_err_t wsHandler(httpd_req_t* req);
  static void taskEntry(void* self) { static_cast<VideoStreamer*>(self)->loop(); }
  void loop();
  void handleText(char* msg);
  void queueText(const char* s);
  void flushText(int fd);

  CameraManager* cam_ = nullptr;
  httpd_handle_t hd_ = nullptr;
  httpd_uri_t uri_ = {};
  volatile int clientFd_ = -1;
  uint8_t* buf_ = nullptr;

  static constexpr int MAX_PENDING = 4;
  SemaphoreHandle_t mtx_ = nullptr;
  char pending_[MAX_PENDING][200];
  int nPending_ = 0;
  volatile int reqSize_ = -1, reqQuality_ = -1;

  uint32_t frameId_ = 0;
  uint32_t statFrames_ = 0, statBytes_ = 0, statSendUs_ = 0, statStartMs_ = 0;
  float fps_ = 0.f, kbps_ = 0.f, sendMs_ = 0.f;
};
