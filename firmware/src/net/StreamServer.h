// =============================================================================
//  StreamServer — deux serveurs esp_http_server (ESP-IDF) :
//   • port 80 : page web + API  (/api/start, /api/use, /api/effect, /api/stop,
//               /api/debug, /api/perf, /api/status)
//   • port 81 : flux MJPEG /stream (TCP_NODELAY, envoi dès qu'une image est
//               publiée). Séparé pour que l'API réponde pendant le streaming.
// =============================================================================
#pragma once
#include <stdint.h>
#include <esp_http_server.h>

class FrameStore;
class GameManager;
class EffectManager;
struct PerfStats;

struct ServerContext {
  FrameStore*     frames = nullptr;
  GameManager*    game = nullptr;
  EffectManager*  fx = nullptr;
  const PerfStats* perf = nullptr;
  volatile int*   debugMode = nullptr;    // 0 off, 1 masque, 2 probabilités
  volatile bool*  showPerf = nullptr;
};

class StreamServer {
 public:
  bool begin(ServerContext* ctx);

 private:
  httpd_handle_t ctrl_ = nullptr;
  httpd_handle_t stream_ = nullptr;
};
