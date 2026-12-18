#include "effects/EffectManager.h"
#include "core/ParallelRunner.h"
#include <Arduino.h>
#include <string.h>

void EffectManager::begin(ParallelRunner* runner) { runner_ = runner; }

void EffectManager::add(FxId id, Effect* fx) { slots_[(int)id].fx = fx; }

void EffectManager::trigger(FxId id, float intensity, uint32_t dur, uint32_t attack, uint32_t release) {
  Slot& s = slots_[(int)id];
  portENTER_CRITICAL(&mux_);
  s.peak = intensity;
  s.start = millis();
  s.attack = attack;
  s.hold = dur > attack ? dur - attack : 0;
  s.release = release;
  portEXIT_CRITICAL(&mux_);
}

void EffectManager::setBase(FxId id, float intensity) {
  portENTER_CRITICAL(&mux_);
  slots_[(int)id].base = intensity;
  portEXIT_CRITICAL(&mux_);
}

void EffectManager::stop(FxId id) {
  portENTER_CRITICAL(&mux_);
  slots_[(int)id].peak = 0.f;
  slots_[(int)id].base = 0.f;
  portEXIT_CRITICAL(&mux_);
}

void EffectManager::stopAll() {
  for (int i = 0; i < (int)FxId::Count; ++i) stop((FxId)i);
}

void EffectManager::setEnabled(FxId id, bool on) { slots_[(int)id].enabled = on; }

int EffectManager::idByName(const char* n) const {
  for (int i = 0; i < (int)FxId::Count; ++i)
    if (slots_[i].fx && strcmp(slots_[i].fx->name(), n) == 0) return i;
  return -1;
}

// Enveloppe : montée linéaire, plateau, descente linéaire ; max avec la base.
float EffectManager::evaluate(Slot& s, uint32_t now) {
  portENTER_CRITICAL(&mux_);
  float peak = s.peak, base = s.base;
  uint32_t st = s.start, a = s.attack, h = s.hold, r = s.release;
  portEXIT_CRITICAL(&mux_);
  float env = 0.f;
  if (peak > 0.f) {
    uint32_t e = now - st;
    if (e < a) env = peak * (float)e / (float)a;
    else if (e < a + h) env = peak;
    else if (e < a + h + r) env = peak * (1.f - (float)(e - a - h) / (float)r);
  }
  float v = env > base ? env : base;
  return v > 1.f ? 1.f : v;
}

namespace {
struct RowJob {
  Effect* fx;
  const uint16_t* src;
  uint16_t* dst;
};
void rowJob(void* ctx, int y0, int y1) {
  RowJob* j = static_cast<RowJob*>(ctx);
  j->fx->renderRows(j->src, j->dst, y0, y1);
}
}  // namespace

uint16_t* EffectManager::apply(uint16_t* src, uint16_t* bufA, uint16_t* bufB, int w, int h, uint32_t now) {
  uint32_t t0 = micros();
  uint16_t* cur = src;
  for (int i = 0; i < (int)FxId::Count; ++i) {
    Slot& s = slots_[i];
    s.current = evaluate(s, now);
    if (!s.fx || !s.enabled || s.current < 0.02f) continue;
    uint16_t* out = (cur == bufA) ? bufB : bufA;
    s.fx->prepare(now, s.current);
    RowJob job{s.fx, cur, out};
    if (runner_) runner_->run(rowJob, &job, h);
    else rowJob(&job, 0, h);
    Canvas c{out, w, h};
    s.fx->post(c, now, s.current);
    cur = out;
  }
  lastUs_ = micros() - t0;
  return cur;
}
