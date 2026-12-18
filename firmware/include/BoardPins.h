// =============================================================================
//  BoardPins.h — brochage de la carte "ESP32-S3-WROOM CAM" (type Freenove,
//  même brochage caméra que l'ESP32-S3-EYE). VÉRIFIE avec la sérigraphie /
//  le schéma de TA carte avant de brancher quoi que ce soit.
//
//  GPIO réservés : 4-13,15-18 (caméra), 19-20 (USB), 35-37 (PSRAM octale),
//  0/3/45/46 (strapping, à éviter).  38-40 = lecteur SD intégré sur certaines
//  cartes (SDMMC 1 bit) : non utilisés ici car on prend un module SD en SPI.
//  Libres pour la suite (servo/ESC/IMU, volet "controle") : 1, 2, 41, 48.
// =============================================================================
#pragma once

namespace pins {
// ---- Caméra OV5640 (DVP 8 bits) ----
constexpr int CAM_PWDN  = -1;
constexpr int CAM_RESET = -1;
constexpr int CAM_XCLK  = 15;
constexpr int CAM_SIOD  = 4;
constexpr int CAM_SIOC  = 5;
constexpr int CAM_Y9    = 16;
constexpr int CAM_Y8    = 17;
constexpr int CAM_Y7    = 18;
constexpr int CAM_Y6    = 12;
constexpr int CAM_Y5    = 10;
constexpr int CAM_Y4    = 8;
constexpr int CAM_Y3    = 9;
constexpr int CAM_Y2    = 11;
constexpr int CAM_VSYNC = 6;
constexpr int CAM_HREF  = 7;
constexpr int CAM_PCLK  = 13;

// ---- Module micro-SD en SPI (matériel supplémentaire) ----
constexpr int SD_SCK  = 14;
constexpr int SD_MISO = 21;
constexpr int SD_MOSI = 47;
constexpr int SD_CS   = 42;
}  // namespace pins
