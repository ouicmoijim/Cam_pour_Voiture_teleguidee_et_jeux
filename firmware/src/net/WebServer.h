// =============================================================================
//  WebServer — serveur HTTP (esp_http_server d'ESP-IDF) sur le port 80 :
//   • /ws          : WebSocket vidéo + commandes (VideoStreamer)
//   • /sprites/... : images du jeu, depuis la SD si présente, sinon LittleFS
//   • tout le reste: la web app (dossier app/ du dépôt, téléversé en LittleFS)
//  Les fichiers "x.gz" sont servis compressés si présents.
// =============================================================================
#pragma once
#include <esp_http_server.h>

class Storage;
class VideoStreamer;

class WebServer {
 public:
  bool begin(Storage* storage, VideoStreamer* streamer);

 private:
  static esp_err_t fileHandler(httpd_req_t* req);
  httpd_handle_t hd_ = nullptr;
  Storage* storage_ = nullptr;
  httpd_uri_t files_ = {};
};
