#include "net/VideoStreamer.h"
#include "net/Protocol.h"
#include "camera/CameraManager.h"
#include "Config.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

bool VideoStreamer::begin(CameraManager* cam) {
  cam_ = cam;
  buf_ = (uint8_t*)heap_caps_malloc(cfg::WS_SEND_BUF, MALLOC_CAP_SPIRAM);
  mtx_ = xSemaphoreCreateMutex();
  if (!buf_ || !mtx_) return false;
  statStartMs_ = millis();
  return xTaskCreatePinnedToCore(taskEntry, "stream", 6144, this, cfg::STREAM_TASK_PRIO, nullptr,
                                 cfg::STREAM_TASK_CORE) == pdPASS;
}

const httpd_uri_t* VideoStreamer::wsUri() {
  uri_.uri = "/ws";
  uri_.method = HTTP_GET;
  uri_.handler = wsHandler;
  uri_.user_ctx = this;
  uri_.is_websocket = true;
  uri_.handle_ws_control_frames = false;
  return &uri_;
}

// Tourne dans la tâche du serveur HTTP : poignée de main, puis messages texte.
esp_err_t VideoStreamer::wsHandler(httpd_req_t* req) {
  auto* self = static_cast<VideoStreamer*>(req->user_ctx);
  if (req->method == HTTP_GET) {
    int fd = httpd_req_to_sockfd(req);
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));   // pas d'attente de Nagle
    self->clientFd_ = fd;          // le dernier écran connecté reçoit la vidéo
    Serial.printf("[WS] client connecté (socket %d)\n", fd);
    return ESP_OK;
  }
  httpd_ws_frame_t f;
  memset(&f, 0, sizeof(f));
  esp_err_t r = httpd_ws_recv_frame(req, &f, 0);     // lit d'abord la longueur
  if (r != ESP_OK) return r;
  if (f.len == 0) return ESP_OK;
  char msg[200];
  if (f.len >= sizeof(msg)) return ESP_FAIL;          // commande trop longue : on coupe
  f.payload = (uint8_t*)msg;
  r = httpd_ws_recv_frame(req, &f, f.len);
  if (r != ESP_OK) return r;
  msg[f.len] = 0;
  if (f.type == HTTPD_WS_TYPE_TEXT) self->handleText(msg);
  return ESP_OK;
}

void VideoStreamer::handleText(char* msg) {
  char* save = nullptr;
  char* cmd = strtok_r(msg, " ", &save);
  if (!cmd) return;
  char out[200];
  if (strcmp(cmd, "ping") == 0) {
    char* n = strtok_r(nullptr, " ", &save);
    snprintf(out, sizeof(out), "pong %s", n ? n : "0");
    queueText(out);
  } else if (strcmp(cmd, "cam") == 0) {
    char* s = strtok_r(nullptr, " ", &save);
    char* q = strtok_r(nullptr, " ", &save);
    if (s) reqSize_ = atoi(s);
    if (q) reqQuality_ = atoi(q);
  } else if (strcmp(cmd, "info") == 0) {
    snprintf(out, sizeof(out),
             "info {\"size\":%d,\"sizeName\":\"%s\",\"quality\":%d,\"fps\":%.1f,\"kbps\":%.0f,\"sendMs\":%.1f}",
             cam_->sizeIndex(), CameraManager::sizeName(cam_->sizeIndex()), cam_->quality(), fps_, kbps_,
             sendMs_);
    queueText(out);
  }
}

void VideoStreamer::queueText(const char* s) {
  xSemaphoreTake(mtx_, portMAX_DELAY);
  if (nPending_ < MAX_PENDING) {
    strncpy(pending_[nPending_], s, sizeof(pending_[0]) - 1);
    pending_[nPending_][sizeof(pending_[0]) - 1] = 0;
    ++nPending_;
  }
  xSemaphoreGive(mtx_);
}

// Les réponses texte partent depuis la tâche de streaming, ENTRE deux images :
// jamais deux envois mélangés sur la même socket.
void VideoStreamer::flushText(int fd) {
  xSemaphoreTake(mtx_, portMAX_DELAY);
  for (int i = 0; i < nPending_; ++i) {
    httpd_ws_frame_t t;
    memset(&t, 0, sizeof(t));
    t.type = HTTPD_WS_TYPE_TEXT;
    t.final = true;
    t.payload = (uint8_t*)pending_[i];
    t.len = strlen(pending_[i]);
    httpd_ws_send_frame_async(hd_, fd, &t);
  }
  nPending_ = 0;
  xSemaphoreGive(mtx_);
}

void VideoStreamer::loop() {
  for (;;) {
    int fd = clientFd_;
    if (!hd_ || fd < 0 || httpd_ws_get_fd_info(hd_, fd) != HTTPD_WS_CLIENT_WEBSOCKET) {
      if (fd >= 0) {
        Serial.println("[WS] client parti");
        clientFd_ = -1;
      }
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }
    if (reqSize_ >= 0) { cam_->setFrameSize(reqSize_); reqSize_ = -1; }
    if (reqQuality_ >= 0) { cam_->setQuality(reqQuality_); reqQuality_ = -1; }
    flushText(fd);

    camera_fb_t* fb = cam_->acquire();
    if (!fb) continue;
    size_t n = fb->len + proto::HEADER_SIZE;
    if (fb->format != PIXFORMAT_JPEG || n > cfg::WS_SEND_BUF) { cam_->release(fb); continue; }
    uint32_t capUs = (uint32_t)(fb->timestamp.tv_sec * 1000000LL + fb->timestamp.tv_usec);
    proto::writeHeader(buf_, ++frameId_, capUs, (uint16_t)fb->width, (uint16_t)fb->height);
    memcpy(buf_ + proto::HEADER_SIZE, fb->buf, fb->len);
    cam_->release(fb);          // rendu tout de suite : le capteur continue pendant l'envoi

    uint32_t t0 = micros();
    httpd_ws_frame_t v;
    memset(&v, 0, sizeof(v));
    v.type = HTTPD_WS_TYPE_BINARY;
    v.final = true;
    v.payload = buf_;
    v.len = n;
    if (httpd_ws_send_frame_async(hd_, fd, &v) != ESP_OK) {
      clientFd_ = -1;
      continue;
    }
    statSendUs_ += micros() - t0;
    statBytes_ += n;
    ++statFrames_;
    uint32_t el = millis() - statStartMs_;
    if (el >= 1000) {
      fps_ = statFrames_ * 1000.f / el;
      kbps_ = statBytes_ * 8.f / el;
      sendMs_ = statFrames_ ? statSendUs_ / 1000.f / statFrames_ : 0.f;
      statFrames_ = statBytes_ = statSendUs_ = 0;
      statStartMs_ = millis();
    }
  }
}

void VideoStreamer::printStats() {
  Serial.printf("[STAT] %s q%d | %.1f fps | %.0f kbit/s | envoi %.1f ms/image | client %s | SRAM %u Ko\n",
                CameraManager::sizeName(cam_->sizeIndex()), cam_->quality(), fps_, kbps_, sendMs_,
                clientFd_ >= 0 ? "oui" : "non", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
}
