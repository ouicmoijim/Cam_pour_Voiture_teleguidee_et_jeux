#include "core/ParallelRunner.h"

bool ParallelRunner::begin(int workerCore, int priority, float split) {
  split_ = split;
  start_ = xSemaphoreCreateBinary();
  done_ = xSemaphoreCreateBinary();
  if (!start_ || !done_) return false;
  return xTaskCreatePinnedToCore(workerEntry, "fxWorker", 4096, this, priority, &worker_, workerCore) == pdPASS;
}

void ParallelRunner::workerEntry(void* arg) {
  auto* self = static_cast<ParallelRunner*>(arg);
  for (;;) {
    xSemaphoreTake(self->start_, portMAX_DELAY);
    RowFn fn = self->fn_;
    if (fn) fn(self->ctx_, self->y0_, self->y1_);
    xSemaphoreGive(self->done_);
  }
}

void ParallelRunner::run(RowFn fn, void* ctx, int h) {
  int s = (int)(h * (1.0f - split_));
  if (!worker_ || s >= h) { fn(ctx, 0, h); return; }
  fn_ = fn;
  ctx_ = ctx;
  y0_ = s;
  y1_ = h;
  xSemaphoreGive(start_);
  fn(ctx, 0, s);
  xSemaphoreTake(done_, portMAX_DELAY);
}
