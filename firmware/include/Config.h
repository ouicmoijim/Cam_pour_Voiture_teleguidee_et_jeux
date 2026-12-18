// =============================================================================
//  Config.h — TOUS les paramètres réglables du projet, au même endroit.
//  Règle : aucun "nombre magique" dans les modules, tout est ici.
// =============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace cfg {

// ---------------------------------------------------------------- Réseau ----
constexpr const char* WIFI_SSID      = "KartCam";
constexpr const char* WIFI_PASS      = "kartcam123";   // 8 caractères minimum
constexpr int   WIFI_CHANNEL         = 6;              // canal fixe = latence stable
constexpr int   WIFI_MAX_CLIENTS     = 2;
constexpr uint16_t HTTP_PORT         = 80;             // page + API
constexpr uint16_t STREAM_PORT       = 81;             // flux MJPEG

// ---------------------------------------------------------------- Caméra ----
// Le traitement (sol, effets, HUD) se fait sur l'ESP32 : on capture en RGB565
// (pas en JPEG) pour avoir les pixels bruts, puis on réencode en JPEG pour le
// téléphone. QVGA = meilleur compromis RAM / vitesse sur l'ESP32-S3.
constexpr int   FRAME_W              = 320;
constexpr int   FRAME_H              = 240;
constexpr int   FRAME_PIXELS         = FRAME_W * FRAME_H;
constexpr int   CAM_XCLK_HZ          = 20000000;
constexpr int   CAM_FB_COUNT         = 3;     // 1 driver + 1 vision + 1 rendu
constexpr bool  CAM_VFLIP            = false;
constexpr bool  CAM_HMIRROR          = false;

// ------------------------------------------------------- Sortie JPEG --------
constexpr uint8_t JPEG_QUALITY       = 60;    // fmt2jpg : 0-100 (plus haut = mieux)
constexpr size_t  JPEG_BUF_SIZE      = 48 * 1024;

// --------------------------------------------- Modèle de caméra (sol plat) --
// À CALIBRER sur ta voiture : hauteur de l'objectif, inclinaison vers le bas,
// champ de vision horizontal de l'objectif OV5640 (66° standard, 120°/160° grand-angle).
constexpr float CAM_HEIGHT_M         = 0.09f;
constexpr float CAM_PITCH_DEG        = 14.0f;
constexpr float CAM_HFOV_DEG         = 66.0f;

// ------------------------------------------------------ Détection du sol ----
constexpr int   GD_CELL              = 4;                   // cellule 4x4 px
constexpr int   GD_W                 = FRAME_W / GD_CELL;   // 80
constexpr int   GD_H                 = FRAME_H / GD_CELL;   // 60
constexpr int   GD_CELLS             = GD_W * GD_H;
constexpr int   LUMA_W               = FRAME_W / 2;         // 160 (odométrie)
constexpr int   LUMA_H               = FRAME_H / 2;         // 120
constexpr int   GD_SEED_ROWS         = 8;       // rangées du bas = sol supposé
constexpr float GD_SEED_HALF_WIDTH   = 0.22f;   // demi-largeur de la graine (fraction)
constexpr float GD_MODEL_ALPHA       = 0.06f;   // vitesse d'apprentissage du modèle
constexpr float GD_MODEL_REINIT_RATIO= 0.25f;   // si <25% de la graine colle au modèle...
constexpr int   GD_MODEL_REINIT_FRAMES = 20;    // ... pendant 20 images → on réapprend
constexpr float GD_W_LUMA            = 0.35f;   // poids luminance (ombres → faible)
constexpr float GD_W_CHROMA          = 1.00f;
constexpr float GD_W_TEXTURE         = 0.60f;
constexpr float GD_DIST_IN           = 6.0f;    // distance² sûre "sol"
constexpr float GD_DIST_OUT          = 18.0f;   // distance² sûre "pas sol"
constexpr float GD_MIN_VAR_LUMA      = 60.0f;   // planchers de variance du modèle
constexpr float GD_MIN_VAR_CHROMA    = 9.0f;
constexpr float GD_MIN_VAR_TEXTURE   = 25.0f;
constexpr uint8_t GD_TEMPORAL_ALPHA  = 80;      // /256 : lissage temporel de la proba
constexpr uint8_t GD_THRESH_ON       = 150;     // hystérésis
constexpr uint8_t GD_THRESH_OFF      = 100;
constexpr float GD_HORIZON_MARGIN_PX = 6.0f;    // rien au-dessus de l'horizon géométrique
constexpr float GD_TOP_SMOOTH        = 0.35f;   // lissage temporel de la frontière

// ------------------------------------------------- Odométrie visuelle -------
constexpr int   VO_MAX_PATCHES       = 14;
constexpr int   VO_PATCH             = 12;      // patch 12x12 (résolution luma)
constexpr int   VO_SEARCH            = 6;       // ±6 px luma = ±12 px image
constexpr int   VO_MIN_CONTRAST      = 180;     // somme |gradient| minimale du patch
constexpr float VO_MAX_Z_M           = 2.2f;    // patches trop loin = imprécis
constexpr float VO_OUTLIER_M         = 0.05f;   // rejet autour de la médiane
constexpr int   VO_MIN_INLIERS       = 4;
constexpr float VO_SPEED_SMOOTH      = 0.25f;

// ------------------------------------------------------------- Sprites -----
constexpr int    SPR_MAX_SPRITES     = 16;
constexpr int    SPR_MAX_FRAMES      = 8;
constexpr int    SPR_MAX_DIM         = 128;
constexpr size_t SPR_MEM_BUDGET      = 2 * 1024 * 1024;   // en PSRAM
constexpr const char* SPR_DIR        = "/sprites";        // sur SD ou LittleFS

// ----------------------------------------------------------- Carte SD ------
constexpr bool     SD_ENABLED        = true;
constexpr uint32_t SD_SPI_HZ         = 20000000;

// -------------------------------------------------------------- Jeu --------
constexpr int   GAME_MAX_ENTITIES    = 24;
constexpr int   GAME_TARGET_ENTITIES = 6;      // nb visé d'objets au sol
constexpr uint32_t GAME_SPAWN_INTERVAL_MS = 700;
constexpr float GAME_SPAWN_MIN_Z     = 0.6f;   // m devant la voiture
constexpr float GAME_SPAWN_MAX_Z     = 2.5f;
constexpr float GAME_SPAWN_MAX_X     = 1.2f;
constexpr float GAME_SPAWN_SPACING_M = 0.35f;
constexpr float GAME_PICKUP_Z        = 0.18f;  // zone de ramassage devant le pare-choc
constexpr float GAME_PICKUP_HALF_W   = 0.12f;
constexpr uint32_t GAME_RACE_MS      = 90000;  // durée d'une course
constexpr uint32_t GAME_COUNTDOWN_MS = 3600;
constexpr uint32_t GAME_COMBO_MS     = 1500;   // délai max entre 2 pièces pour combo
constexpr uint32_t GAME_ROULETTE_MS  = 1600;
constexpr float SPEED_DISPLAY_SCALE  = 10.0f;  // vitesse affichée = réelle × échelle (1:10)
constexpr float SPEED_FX_START_KMH   = 25.0f;  // l'effet vitesse démarre ici (km/h affichés)
constexpr float SPEED_FX_FULL_KMH    = 80.0f;
// Sans odométrie fiable on peut simuler une avance constante (tests sur table).
constexpr bool  GAME_SIMULATED_MOTION = false;
constexpr float GAME_SIM_SPEED_MS    = 0.6f;

// ------------------------------------------------------------ Effets -------
constexpr float FX_GLITCH_MAX_SHIFT  = 40.0f;  // px
constexpr float FX_GLITCH_MAX_SPLIT  = 8.0f;   // px de séparation RGB
constexpr uint32_t FX_GLITCH_RESEED_MIN_MS = 40;
constexpr uint32_t FX_GLITCH_RESEED_MAX_MS = 140;
constexpr float FX_WAVE_AMPLITUDE    = 18.0f;  // en "pas d'angle" (1024 = tour)
constexpr float FX_WAVE_FREQ         = 0.07f;  // ondes / px de rayon
constexpr float FX_WAVE_SPEED        = 5.0f;   // rad/s
constexpr float FX_WAVE_SWIRL        = 60.0f;  // tourbillon au centre
constexpr float FX_WAVE_PULSE        = 0.06f;  // pulsation radiale (fraction)
constexpr float FX_WAVE_WOBBLE_PX    = 4.0f;   // ondulation horizontale
constexpr bool  FX_WAVE_GHOST        = true;   // double vision
constexpr float FX_SPEED_MAX_BULGE   = 0.30f;  // grossissement du centre
constexpr float FX_SPEED_BLUR        = 10.0f;  // flou radial max (px)
constexpr int   FX_SPEED_LINES       = 22;
constexpr float FX_SPEED_VIGNETTE    = 0.55f;
constexpr float FX_PARALLEL_SPLIT    = 0.5f;   // part de l'image traitée par le cœur 0

// ------------------------------------------------------------ Tâches -------
constexpr int   TASK_VISION_CORE     = 0;
constexpr int   TASK_RENDER_CORE     = 1;
constexpr int   TASK_VISION_PRIO     = 5;
constexpr int   TASK_RENDER_PRIO     = 5;
constexpr int   TASK_WORKER_PRIO     = 6;      // aide du cœur 0 pour les effets
constexpr uint32_t STATS_PERIOD_MS   = 5000;

}  // namespace cfg
