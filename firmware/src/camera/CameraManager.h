// =============================================================================
//  CameraManager — OV5640 en JPEG MATÉRIEL (le capteur compresse lui-même :
//  0 % de CPU pour l'ESP32), tampons en PSRAM, toujours l'image la plus récente.
// =============================================================================
#pragma once
#include <esp_camera.h>

class CameraManager {
 public:
  bool begin(int sizeIndex, int quality);
  camera_fb_t* acquire();
  void release(camera_fb_t* fb);
  // À appeler depuis la tâche de streaming (entre deux images).
  bool setFrameSize(int sizeIndex);
  bool setQuality(int quality);
  int sizeIndex() const { return size_; }
  int quality() const { return quality_; }
  static const char* sizeName(int i);

 private:
  sensor_t* sensor_ = nullptr;
  int size_ = 2, quality_ = 12;
};
