// =============================================================================
//  Config.h — réglages du firmware (ESP32-S3 + OV5640).
//
//  Rôle de l'ESP32 (révisé le 2026-12-18) : il fait LE MINIMUM pour une
//  latence minimale. Le capteur compresse en JPEG matériellement, l'ESP32
//  pousse chaque image telle quelle au téléphone par WebSocket, et sert la
//  web app (dossier app/ du dépôt, en LittleFS). Le jeu, la détection du sol,
//  les effets et le HUD tournent sur l'appareil qui a l'écran.
// =============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace cfg {

// ---------------------------------------------------------------- Réseau ----
// Point d'accès créé par la voiture : marche partout, sans routeur ni Internet.
constexpr const char* WIFI_SSID      = "KartCam";
constexpr const char* WIFI_PASS      = "kartcam123";   // 8 caractères minimum
constexpr int   WIFI_CHANNEL         = 6;              // canal fixe = latence stable
constexpr int   WIFI_MAX_CLIENTS     = 2;
constexpr uint16_t HTTP_PORT         = 80;             // web app + WebSocket /ws

// ---------------------------------------------------------------- Caméra ----
// Taille au démarrage ; modifiable depuis l'app (commande "cam").
// 0 = QVGA 320x240, 1 = HVGA 480x320, 2 = VGA 640x480, 3 = SVGA 800x600
constexpr int   CAM_DEFAULT_SIZE     = 2;
constexpr int   CAM_JPEG_QUALITY     = 12;     // 4 (meilleur) … 63 (pire) ; 10-15 conseillé
constexpr int   CAM_XCLK_HZ          = 20000000;
constexpr int   CAM_FB_COUNT         = 2;      // 2 + GRAB_LATEST = toujours l'image la plus fraîche
constexpr bool  CAM_VFLIP            = false;
constexpr bool  CAM_HMIRROR          = false;

// ------------------------------------------------------------ Streaming ----
constexpr size_t   WS_SEND_BUF       = 160 * 1024;   // en-tête + JPEG (PSRAM)
constexpr uint32_t STATS_PERIOD_MS   = 5000;
constexpr int      STREAM_TASK_CORE  = 1;            // le Wi-Fi tourne sur le cœur 0
constexpr int      STREAM_TASK_PRIO  = 5;

// ----------------------------------------------------------- Carte SD ------
// Optionnelle : si présente, /sprites/... est servi depuis la SD (sinon LittleFS).
constexpr bool     SD_ENABLED        = true;
constexpr uint32_t SD_SPI_HZ         = 20000000;

}  // namespace cfg
