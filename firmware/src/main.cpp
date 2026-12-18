// =============================================================================
//  KartCam AR — point d'entrée. Toute la logique est dans App (src/app/).
//  Carte : ESP32-S3-WROOM N16R8 + OV5640. Voir include/Config.h pour régler.
// =============================================================================
#include <Arduino.h>
#include <new>
#include <esp_heap_caps.h>
#include "app/App.h"
#include "Config.h"

static App* g_app = nullptr;   // alloué une seule fois (gros objet : hors pile)

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== KartCam AR ===");
  // App (~40 Ko : masques du sol, slots…) en SRAM interne = accès plus rapides
  // que la PSRAM (où malloc enverrait par défaut un bloc de cette taille).
  void* mem = heap_caps_malloc(sizeof(App), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!mem) mem = heap_caps_malloc(sizeof(App), MALLOC_CAP_SPIRAM);
  g_app = new (mem) App();
  if (!g_app->begin()) {
    Serial.println("[APP] démarrage impossible — vérifie le câblage / la PSRAM");
    for (;;) delay(1000);
  }
}

void loop() {
  delay(cfg::STATS_PERIOD_MS);
  if (g_app) g_app->printStats();
}
