#include "camera/CameraManager.h"
#include "Config.h"
#include "BoardPins.h"
#include <Arduino.h>

static const framesize_t kSizes[] = {FRAMESIZE_QVGA, FRAMESIZE_HVGA, FRAMESIZE_VGA, FRAMESIZE_SVGA};
static const char* kNames[] = {"QVGA 320x240", "HVGA 480x320", "VGA 640x480", "SVGA 800x600"};
static constexpr int kSizeCount = sizeof(kSizes) / sizeof(kSizes[0]);

const char* CameraManager::sizeName(int i) { return (i >= 0 && i < kSizeCount) ? kNames[i] : "?"; }

bool CameraManager::begin(int sizeIndex, int quality) {
  if (!psramFound()) {
    Serial.println("[CAM] ERREUR : PSRAM absente (vérifie memory_type = qio_opi)");
    return false;
  }
  if (sizeIndex < 0 || sizeIndex >= kSizeCount) sizeIndex = 2;
  camera_config_t c = {};
  c.pin_pwdn = pins::CAM_PWDN;
  c.pin_reset = pins::CAM_RESET;
  c.pin_xclk = pins::CAM_XCLK;
  c.pin_sccb_sda = pins::CAM_SIOD;
  c.pin_sccb_scl = pins::CAM_SIOC;
  c.pin_d7 = pins::CAM_Y9;
  c.pin_d6 = pins::CAM_Y8;
  c.pin_d5 = pins::CAM_Y7;
  c.pin_d4 = pins::CAM_Y6;
  c.pin_d3 = pins::CAM_Y5;
  c.pin_d2 = pins::CAM_Y4;
  c.pin_d1 = pins::CAM_Y3;
  c.pin_d0 = pins::CAM_Y2;
  c.pin_vsync = pins::CAM_VSYNC;
  c.pin_href = pins::CAM_HREF;
  c.pin_pclk = pins::CAM_PCLK;
  c.xclk_freq_hz = cfg::CAM_XCLK_HZ;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG;
  // On initialise à la plus grande taille utilisée pour que les tampons JPEG
  // soient assez grands, puis on redescend à la taille demandée.
  c.frame_size = FRAMESIZE_SVGA;
  c.jpeg_quality = quality;
  c.fb_count = cfg::CAM_FB_COUNT;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("[CAM] esp_camera_init a échoué : 0x%x\n", err);
    return false;
  }
  sensor_ = esp_camera_sensor_get();
  if (!sensor_) return false;
  Serial.printf("[CAM] capteur PID=0x%x\n", sensor_->id.PID);
  sensor_t* s = sensor_;
  s->set_vflip(s, cfg::CAM_VFLIP ? 1 : 0);
  s->set_hmirror(s, cfg::CAM_HMIRROR ? 1 : 0);
  s->set_whitebal(s, 1);
  s->set_awb_gain(s, 1);
  s->set_exposure_ctrl(s, 1);
  s->set_gain_ctrl(s, 1);
  s->set_saturation(s, 1);   // couleurs un peu plus vives : aide la détection du sol
  s->set_contrast(s, 1);
  s->set_lenc(s, 1);
  setFrameSize(sizeIndex);
  setQuality(quality);
  for (int i = 0; i < 3; ++i) release(acquire());   // images d'exposition ratée
  return true;
}

camera_fb_t* CameraManager::acquire() { return esp_camera_fb_get(); }

void CameraManager::release(camera_fb_t* fb) {
  if (fb) esp_camera_fb_return(fb);
}

bool CameraManager::setFrameSize(int i) {
  if (!sensor_ || i < 0 || i >= kSizeCount) return false;
  if (sensor_->set_framesize(sensor_, kSizes[i]) != 0) return false;
  size_ = i;
  Serial.printf("[CAM] taille %s\n", kNames[i]);
  return true;
}

bool CameraManager::setQuality(int q) {
  if (!sensor_) return false;
  if (q < 4) q = 4;
  if (q > 63) q = 63;
  if (sensor_->set_quality(sensor_, q) != 0) return false;
  quality_ = q;
  return true;
}
