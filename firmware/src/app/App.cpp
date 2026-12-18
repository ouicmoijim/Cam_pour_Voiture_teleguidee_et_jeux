#include "app/App.h"
#include "core/FastMath.h"
#include "Config.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <img_converters.h>

using namespace cfg;

#define CHECK(cond, msg)                         \
  do {                                           \
    if (!(cond)) {                               \
      Serial.printf("[APP] ÉCHEC : %s\n", msg);  \
      return false;                              \
    }                                            \
  } while (0)

bool App::begin() {
  Serial.printf("[APP] PSRAM %u Ko libres, SRAM %u Ko libres\n",
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
  fm::init();
  storage_.begin();
  camModel_.configure(CAM_HFOV_DEG, CAM_HEIGHT_M, CAM_PITCH_DEG, FRAME_W, FRAME_H);

  // NB : garder XCLK ≠ 16 MHz. À 16 MHz le pilote passe en mode "EDMA vers
  // PSRAM" ; comme on dessine directement dans les tampons caméra, le mode
  // par défaut (copie CPU depuis la SRAM DMA) garantit la cohérence du cache.
  CHECK(camera_.begin(), "caméra");
  CHECK(ground_.begin(&camModel_), "détection du sol (mémoire)");
  CHECK(vo_.begin(&camModel_), "odométrie (mémoire)");
  CHECK(lut_.begin(FRAME_W, FRAME_H), "table polaire (PSRAM)");
  gifs_.begin(&storage_);

  CHECK(runner_.begin(TASK_VISION_CORE, TASK_WORKER_PRIO, FX_PARALLEL_SPLIT), "tâche fxWorker");
  fx_.begin(&runner_);
  fx_.add(FxId::Wave, &wave_);
  fx_.add(FxId::Speed, &speed_);
  fx_.add(FxId::Glitch, &glitch_);
  fxA_ = (uint16_t*)heap_caps_malloc(FRAME_PIXELS * 2, MALLOC_CAP_SPIRAM);
  fxB_ = (uint16_t*)heap_caps_malloc(FRAME_PIXELS * 2, MALLOC_CAP_SPIRAM);
  CHECK(fxA_ && fxB_, "tampons d'effets (PSRAM)");

  game_.begin(&gifs_, &fx_, &camModel_);
  CHECK(frames_.begin(JPEG_BUF_SIZE), "tampons JPEG");

  CHECK(net_.begin(), "Wi-Fi");
  serverCtx_.frames = &frames_;
  serverCtx_.game = &game_;
  serverCtx_.fx = &fx_;
  serverCtx_.perf = &perf_;
  serverCtx_.debugMode = &debugMode_;
  serverCtx_.showPerf = &showPerf_;
  CHECK(server_.begin(&serverCtx_), "serveurs HTTP");

  freeQ_ = xQueueCreate(2, sizeof(FrameSlot*));
  readyQ_ = xQueueCreate(2, sizeof(FrameSlot*));
  CHECK(freeQ_ && readyQ_, "files");
  for (auto& s : slots_) {
    FrameSlot* p = &s;
    xQueueSend(freeQ_, &p, 0);
  }
  CHECK(xTaskCreatePinnedToCore(visionEntry, "vision", 8192, this, TASK_VISION_PRIO, nullptr, TASK_VISION_CORE) == pdPASS,
        "tâche vision");
  CHECK(xTaskCreatePinnedToCore(renderEntry, "render", 12288, this, TASK_RENDER_PRIO, nullptr, TASK_RENDER_CORE) == pdPASS,
        "tâche rendu");
  statsStartMs_ = millis();
  Serial.printf("[APP] prêt. PSRAM restante %u Ko, SRAM %u Ko\n",
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
  return true;
}

// ------------------------------------------------------------ Cœur 0 -------
void App::visionLoop() {
  for (;;) {
    camera_fb_t* fb = camera_.acquire();
    if (!fb) { vTaskDelay(1); continue; }
    uint32_t t0 = micros();
    FrameSlot* slot = nullptr;
    xQueueReceive(freeQ_, &slot, 0);
    GroundResult& gr = slot ? slot->ground : scratchGround_;
    ground_.process(reinterpret_cast<const uint16_t*>(fb->buf), gr);
    MotionEstimate m = vo_.process(ground_.luma(), gr, micros());
    pendingMotion_.compose(m);
    perf_.visionUs = micros() - t0;
    perf_.groundCoverage = gr.coverage;
    perf_.groundConfidence = gr.confidence;
    perf_.voPatches = vo_.lastPatches();
    if (slot) {
      slot->fb = fb;
      slot->motion = pendingMotion_;
      pendingMotion_.reset();
      xQueueSend(readyQ_, &slot, portMAX_DELAY);
    } else {
      camera_.release(fb);          // rendu occupé : image analysée mais pas affichée
      ++perf_.droppedFrames;
    }
  }
}

// ------------------------------------------------------------ Cœur 1 -------
namespace {
struct JpegSink {
  uint8_t* buf;
  size_t cap;
  size_t len;
  bool overflow;
};
size_t jpegWrite(void* arg, size_t index, const void* data, size_t len) {
  JpegSink* s = static_cast<JpegSink*>(arg);
  if (index + len > s->cap) { s->overflow = true; return len; }
  memcpy(s->buf + index, data, len);
  if (index + len > s->len) s->len = index + len;
  return len;
}
}  // namespace

bool App::encode(const uint16_t* img) {
  JpegSink sink{frames_.back(), frames_.capacity(), 0, false};
  bool ok = fmt2jpg_cb((uint8_t*)img, FRAME_PIXELS * 2, FRAME_W, FRAME_H, PIXFORMAT_RGB565, JPEG_QUALITY,
                       jpegWrite, &sink);
  if (!ok || sink.overflow || sink.len == 0) return false;
  frames_.publish(sink.len);
  perf_.jpegBytes = sink.len;
  return true;
}

void App::renderLoop() {
  for (;;) {
    FrameSlot* slot = nullptr;
    if (xQueueReceive(readyQ_, &slot, portMAX_DELAY) != pdTRUE || !slot) continue;
    uint32_t t0 = micros();
    uint32_t now = millis();

    game_.update(slot->ground, slot->motion, vo_.speedMs(), now);

    uint16_t* frame = reinterpret_cast<uint16_t*>(slot->fb->buf);
    Canvas world{frame, FRAME_W, FRAME_H};
    game_.drawWorld(world, slot->ground, now);                 // objets intégrés à la scène

    uint16_t* out = fx_.apply(frame, fxA_, fxB_, FRAME_W, FRAME_H, now);   // déformations
    perf_.fxUs = fx_.lastMicros();

    Canvas hud{out, FRAME_W, FRAME_H};
    int dbg = debugMode_;
    if (dbg) ui_.drawGroundDebug(hud, slot->ground, camModel_, dbg);
    ui_.draw(hud, game_.snapshot(), now);                      // HUD net, non déformé
    if (showPerf_) ui_.drawPerf(hud, perf_);

    uint32_t tj = micros();
    encode(out);
    perf_.jpegUs = micros() - tj;

    camera_.release(slot->fb);
    slot->fb = nullptr;
    xQueueSend(freeQ_, &slot, portMAX_DELAY);

    perf_.renderUs = micros() - t0;
    ++framesOut_;
    ++statsFrames_;
    uint32_t el = millis() - statsStartMs_;
    if (el >= 1000) {
      perf_.fps = statsFrames_ * 1000.f / el;
      statsFrames_ = 0;
      statsStartMs_ = millis();
    }
  }
}

void App::printStats() {
  Serial.printf("[STAT] %.1f fps | vision %.1f ms | rendu %.1f ms (fx %.1f, jpeg %.1f) | %u Ko | sol %d%% "
                "conf %d%% | vo %d | perdues %u | SRAM %u Ko\n",
                perf_.fps, perf_.visionUs / 1000.f, perf_.renderUs / 1000.f, perf_.fxUs / 1000.f,
                perf_.jpegUs / 1000.f, (unsigned)(perf_.jpegBytes / 1024), (int)(perf_.groundCoverage * 100),
                (int)(perf_.groundConfidence * 100), perf_.voPatches, (unsigned)perf_.droppedFrames,
                (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
}
