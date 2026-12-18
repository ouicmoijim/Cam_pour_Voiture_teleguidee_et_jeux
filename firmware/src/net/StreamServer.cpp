#include "net/StreamServer.h"
#include "net/FrameStore.h"
#include "net/WebPage.h"
#include "game/GameManager.h"
#include "effects/EffectManager.h"
#include "ui/GameUI.h"
#include "Config.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

namespace {

constexpr const char* BOUNDARY = "kartframe";
uint8_t* s_streamBuf = nullptr;            // copie locale de l'image (PSRAM, allouée 1 fois)
// Le serveur httpd traite une requête à la fois : un seul spectateur du flux.
// Si le téléphone recharge la page, l'ancien envoi échoue (timeout 2 s) et
// le nouveau client prend la place.
volatile uint32_t s_streamGen = 0;

ServerContext* ctxOf(httpd_req_t* r) { return static_cast<ServerContext*>(r->user_ctx); }

bool queryValue(httpd_req_t* r, const char* key, char* out, size_t n) {
  char q[128];
  if (httpd_req_get_url_query_str(r, q, sizeof(q)) != ESP_OK) return false;
  return httpd_query_key_value(q, key, out, n) == ESP_OK;
}

esp_err_t sendText(httpd_req_t* r, const char* type, const char* body) {
  httpd_resp_set_type(r, type);
  httpd_resp_set_hdr(r, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, body, HTTPD_RESP_USE_STRLEN);
}

esp_err_t okJson(httpd_req_t* r) { return sendText(r, "application/json", "{\"ok\":true}"); }

// ---------------------------------------------------------------- Pages ----
esp_err_t hIndex(httpd_req_t* r) { return sendText(r, "text/html", kIndexHtml); }

esp_err_t hStart(httpd_req_t* r) { ctxOf(r)->game->requestStart(); return okJson(r); }
esp_err_t hUse(httpd_req_t* r) { ctxOf(r)->game->requestUseItem(); return okJson(r); }
esp_err_t hStop(httpd_req_t* r) { ctxOf(r)->fx->stopAll(); return okJson(r); }

// /api/effect?name=glitch|wave|speed&i=0..1&ms=durée
esp_err_t hEffect(httpd_req_t* r) {
  char name[16] = {0}, val[16] = {0};
  if (!queryValue(r, "name", name, sizeof(name))) return sendText(r, "application/json", "{\"ok\":false}");
  int id = ctxOf(r)->fx->idByName(name);
  if (id < 0) return sendText(r, "application/json", "{\"ok\":false,\"err\":\"effet inconnu\"}");
  float inten = queryValue(r, "i", val, sizeof(val)) ? strtof(val, nullptr) : 1.f;
  uint32_t ms = queryValue(r, "ms", val, sizeof(val)) ? (uint32_t)strtoul(val, nullptr, 10) : 2000;
  if (inten < 0.f) inten = 0.f;
  if (inten > 1.f) inten = 1.f;
  ctxOf(r)->fx->trigger((FxId)id, inten, ms);
  return okJson(r);
}

esp_err_t hDebug(httpd_req_t* r) {
  volatile int* m = ctxOf(r)->debugMode;
  *m = (*m + 1) % 3;
  return okJson(r);
}

esp_err_t hPerf(httpd_req_t* r) {
  volatile bool* p = ctxOf(r)->showPerf;
  *p = !*p;
  return okJson(r);
}

esp_err_t hStatus(httpd_req_t* r) {
  ServerContext* c = ctxOf(r);
  const GameSnapshot& s = c->game->snapshot();
  const PerfStats& p = *c->perf;
  static const char* states[] = {"titre", "depart", "course", "arrivee"};
  char buf[384];
  snprintf(buf, sizeof(buf),
           "{\"state\":\"%s\",\"score\":%ld,\"coins\":%d,\"speed\":%.1f,\"fps\":%.2f,\"ground\":%.3f,"
           "\"conf\":%.2f,\"vo\":%d,\"kb\":%u,\"visionMs\":%.1f,\"renderMs\":%.1f,\"fxMs\":%.1f,"
           "\"jpegMs\":%.1f,\"dropped\":%u,\"heap\":%u,\"psram\":%u}",
           states[(int)s.state], (long)s.score, s.coins, s.speedKmh, p.fps, p.groundCoverage,
           p.groundConfidence, p.voPatches, (unsigned)(p.jpegBytes / 1024), p.visionUs / 1000.f,
           p.renderUs / 1000.f, p.fxUs / 1000.f, p.jpegUs / 1000.f, (unsigned)p.droppedFrames,
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  return sendText(r, "application/json", buf);
}

// ---------------------------------------------------------------- Flux -----
esp_err_t hStream(httpd_req_t* r) {
  ServerContext* c = ctxOf(r);
  const uint32_t gen = ++s_streamGen;
  httpd_resp_set_type(r, "multipart/x-mixed-replace;boundary=kartframe");
  httpd_resp_set_hdr(r, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
  int fd = httpd_req_to_sockfd(r);
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));   // pas d'agrégation Nagle

  c->frames->setWaiter(xTaskGetCurrentTaskHandle());
  uint32_t lastId = 0;
  char part[96];
  esp_err_t err = ESP_OK;
  while (gen == s_streamGen) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(250));
    uint32_t id;
    size_t len = c->frames->copyLatest(s_streamBuf, cfg::JPEG_BUF_SIZE, id);
    if (!len || id == lastId) continue;
    lastId = id;
    int hl = snprintf(part, sizeof(part), "\r\n--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                      BOUNDARY, (unsigned)len);
    err = httpd_resp_send_chunk(r, part, hl);
    if (err == ESP_OK) err = httpd_resp_send_chunk(r, (const char*)s_streamBuf, len);
    if (err != ESP_OK) break;        // client parti
  }
  if (gen == s_streamGen) c->frames->setWaiter(nullptr);
  return err == ESP_OK ? httpd_resp_send_chunk(r, nullptr, 0) : ESP_FAIL;
}

}  // namespace

bool StreamServer::begin(ServerContext* ctx) {
  s_streamBuf = (uint8_t*)heap_caps_malloc(cfg::JPEG_BUF_SIZE, MALLOC_CAP_SPIRAM);
  if (!s_streamBuf) return false;

  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.server_port = cfg::HTTP_PORT;
  c.ctrl_port = 32768;
  c.max_uri_handlers = 12;
  c.core_id = 0;
  c.lru_purge_enable = true;
  if (httpd_start(&ctrl_, &c) != ESP_OK) return false;
  const httpd_uri_t uris[] = {
      {"/", HTTP_GET, hIndex, ctx},           {"/api/start", HTTP_GET, hStart, ctx},
      {"/api/use", HTTP_GET, hUse, ctx},      {"/api/stop", HTTP_GET, hStop, ctx},
      {"/api/effect", HTTP_GET, hEffect, ctx}, {"/api/debug", HTTP_GET, hDebug, ctx},
      {"/api/perf", HTTP_GET, hPerf, ctx},    {"/api/status", HTTP_GET, hStatus, ctx},
  };
  for (const auto& u : uris) httpd_register_uri_handler(ctrl_, &u);

  httpd_config_t s = HTTPD_DEFAULT_CONFIG();
  s.server_port = cfg::STREAM_PORT;
  s.ctrl_port = 32769;
  s.max_open_sockets = 3;
  s.core_id = 0;
  s.stack_size = 6144;
  s.lru_purge_enable = true;
  s.send_wait_timeout = 2;
  if (httpd_start(&stream_, &s) != ESP_OK) return false;
  const httpd_uri_t st = {"/stream", HTTP_GET, hStream, ctx};
  httpd_register_uri_handler(stream_, &st);
  Serial.printf("[WEB] page :%u  flux :%u/stream\n", cfg::HTTP_PORT, cfg::STREAM_PORT);
  return true;
}
