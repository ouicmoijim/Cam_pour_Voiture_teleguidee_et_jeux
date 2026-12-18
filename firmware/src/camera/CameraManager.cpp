#include "camera/CameraManager.h"
#include "Config.h"
#include "BoardPins.h"
#include <Arduino.h>

bool CameraManager::begin() {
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
  c.pixel_format = PIXFORMAT_RGB565;   // pixels bruts : nécessaires au traitement
  c.frame_size = FRAMESIZE_QVGA;       // 320x240 = 150 Ko par image
  c.jpeg_quality = 12;                 // ignoré en RGB565
  c.fb_count = cfg::CAM_FB_COUNT;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;

  if (!psramFound()) {
    Serial.println("[CAM] ERREUR : PSRAM absente (vérifie memory_type = qio_opi)");
    return false;
  }
  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("[CAM] esp_camera_init a échoué : 0x%x\n", err);
    return false;
  }
  sensor_ = esp_camera_sensor_get();
  if (!sensor_) return false;
  Serial.printf("[CAM] capteur PID=0x%x\n", sensor_->id.PID);
  tuneSensor();

  // Les premières images après l'init sont souvent mal exposées : on les jette.
  for (int i = 0; i < 4; ++i) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
  }
  ok_ = true;
  return true;
}

void CameraManager::tuneSensor() {
  sensor_t* s = sensor_;
  s->set_vflip(s, cfg::CAM_VFLIP ? 1 : 0);
  s->set_hmirror(s, cfg::CAM_HMIRROR ? 1 : 0);
  s->set_whitebal(s, 1);       // balance des blancs auto
  s->set_awb_gain(s, 1);
  s->set_exposure_ctrl(s, 1);  // exposition auto
  s->set_aec2(s, 1);
  s->set_gain_ctrl(s, 1);
  s->set_brightness(s, 0);
  s->set_contrast(s, 1);       // un peu de contraste aide la détection du sol
  s->set_saturation(s, 1);     // couleurs vives = look cartoon + meilleure chrominance
  s->set_lenc(s, 1);           // correction de vignettage de l'objectif
  s->set_dcw(s, 1);
}

camera_fb_t* CameraManager::acquire() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return nullptr;
  if (fb->width != cfg::FRAME_W || fb->height != cfg::FRAME_H || fb->format != PIXFORMAT_RGB565) {
    esp_camera_fb_return(fb);
    return nullptr;
  }
  ++frames_;
  return fb;
}

void CameraManager::release(camera_fb_t* fb) {
  if (fb) esp_camera_fb_return(fb);
}
