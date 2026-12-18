#include "net/WebServer.h"
#include "net/VideoStreamer.h"
#include "storage/Storage.h"
#include "Config.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <SD.h>
#include <string.h>

namespace {

const char* mimeOf(const char* p) {
  const char* e = strrchr(p, '.');
  if (!e) return "application/octet-stream";
  if (!strcmp(e, ".html")) return "text/html; charset=utf-8";
  if (!strcmp(e, ".js")) return "text/javascript; charset=utf-8";
  if (!strcmp(e, ".css")) return "text/css; charset=utf-8";
  if (!strcmp(e, ".json")) return "application/json";
  if (!strcmp(e, ".png")) return "image/png";
  if (!strcmp(e, ".gif")) return "image/gif";
  if (!strcmp(e, ".jpg") || !strcmp(e, ".jpeg")) return "image/jpeg";
  if (!strcmp(e, ".svg")) return "image/svg+xml";
  if (!strcmp(e, ".ico")) return "image/x-icon";
  if (!strcmp(e, ".webmanifest")) return "application/manifest+json";
  return "application/octet-stream";
}

uint8_t s_chunk[4096];   // le serveur traite une requête à la fois : un seul tampon suffit

}  // namespace

esp_err_t WebServer::fileHandler(httpd_req_t* req) {
  auto* self = static_cast<WebServer*>(req->user_ctx);
  char path[160];
  size_t n = strcspn(req->uri, "?#");
  if (n >= sizeof(path) - 16) n = sizeof(path) - 16;
  memcpy(path, req->uri, n);
  path[n] = 0;
  if (strstr(path, "..")) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "chemin refuse");
  if (path[n - 1] == '/') strcat(path, "index.html");

  // SD d'abord pour les sprites (plus de place), LittleFS pour le reste
  fs::FS* vfs = &LittleFS;
  const bool sprite = strncmp(path, "/sprites/", 9) == 0;
  if (sprite && self->storage_->sdMounted() && SD.exists(path)) vfs = &SD;

  char gz[168];
  snprintf(gz, sizeof(gz), "%s.gz", path);
  bool zipped = vfs->exists(gz);
  File f = vfs->open(zipped ? gz : path, "r");
  if (!f || f.isDirectory()) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "introuvable");

  httpd_resp_set_type(req, mimeOf(path));
  if (zipped) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(req, "Cache-Control", sprite ? "max-age=3600" : "no-cache");
  for (;;) {
    size_t r = f.read(s_chunk, sizeof(s_chunk));
    if (r == 0) break;
    if (httpd_resp_send_chunk(req, (const char*)s_chunk, r) != ESP_OK) {
      f.close();
      return ESP_FAIL;
    }
  }
  f.close();
  return httpd_resp_send_chunk(req, nullptr, 0);
}

bool WebServer::begin(Storage* storage, VideoStreamer* streamer) {
  storage_ = storage;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.server_port = cfg::HTTP_PORT;
  c.max_uri_handlers = 4;
  c.max_open_sockets = 7;
  c.lru_purge_enable = true;
  c.uri_match_fn = httpd_uri_match_wildcard;
  c.core_id = 0;
  c.stack_size = 6144;
  c.send_wait_timeout = 3;
  if (httpd_start(&hd_, &c) != ESP_OK) return false;
  streamer->attach(hd_);
  httpd_register_uri_handler(hd_, streamer->wsUri());   // /ws en premier
  files_.uri = "/*";
  files_.method = HTTP_GET;
  files_.handler = fileHandler;
  files_.user_ctx = this;
  httpd_register_uri_handler(hd_, &files_);
  if (!storage->flashMounted())
    Serial.println("[WEB] ATTENTION : LittleFS vide → lancer 'pio run -t uploadfs' pour envoyer l'app");
  Serial.printf("[WEB] http://192.168.4.1  (WebSocket /ws)\n");
  return true;
}
