// =============================================================================
//  KartCam — firmware de la voiture : caméra JPEG → WebSocket → téléphone/PC.
//  Carte : ESP32-S3-WROOM N16R8 + OV5640. Réglages : include/Config.h.
//  Le jeu (sol, objets, effets, HUD) est dans la web app : dossier app/.
// =============================================================================
#include <Arduino.h>
#include "Config.h"
#include "camera/CameraManager.h"
#include "storage/Storage.h"
#include "net/NetworkManager.h"
#include "net/VideoStreamer.h"
#include "net/WebServer.h"

static CameraManager g_camera;
static Storage g_storage;
static NetworkManager g_net;
static VideoStreamer g_streamer;
static WebServer g_web;

static void fail(const char* what) {
  Serial.printf("[APP] ÉCHEC : %s\n", what);
  for (;;) delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== KartCam ===");
  g_storage.begin();
  if (!g_camera.begin(cfg::CAM_DEFAULT_SIZE, cfg::CAM_JPEG_QUALITY)) fail("caméra (câblage ? PSRAM ?)");
  if (!g_net.begin()) fail("Wi-Fi");
  if (!g_streamer.begin(&g_camera)) fail("streaming (mémoire)");
  if (!g_web.begin(&g_storage, &g_streamer)) fail("serveur web");
  Serial.println("[APP] prêt : connecte-toi au Wi-Fi KartCam puis ouvre http://192.168.4.1");
}

void loop() {
  delay(cfg::STATS_PERIOD_MS);
  g_streamer.printStats();
}
