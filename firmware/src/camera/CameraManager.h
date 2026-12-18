// =============================================================================
//  CameraManager — initialise l'OV5640 en RGB565 QVGA, tampons en PSRAM
//  (remplis par DMA par le périphérique LCD_CAM de l'ESP32-S3), et donne
//  toujours l'image la plus récente (CAMERA_GRAB_LATEST : pas de retard cumulé).
// =============================================================================
#pragma once
#include <esp_camera.h>

class CameraManager {
 public:
  bool begin();
  camera_fb_t* acquire();                 // bloque jusqu'à la prochaine image
  void release(camera_fb_t* fb);
  sensor_t* sensor() const { return sensor_; }
  bool ok() const { return ok_; }
  uint32_t framesCaptured() const { return frames_; }

 private:
  void tuneSensor();
  sensor_t* sensor_ = nullptr;
  bool ok_ = false;
  uint32_t frames_ = 0;
};
