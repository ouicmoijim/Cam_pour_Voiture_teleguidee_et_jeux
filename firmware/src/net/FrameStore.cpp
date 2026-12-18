#include "net/FrameStore.h"
#include <esp_heap_caps.h>
#include <string.h>

bool FrameStore::begin(size_t cap) {
  cap_ = cap;
  buf_[0] = (uint8_t*)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
  buf_[1] = (uint8_t*)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
  mtx_ = xSemaphoreCreateMutex();
  return buf_[0] && buf_[1] && mtx_;
}

void FrameStore::publish(size_t len) {
  xSemaphoreTake(mtx_, portMAX_DELAY);
  front_ = 1 - front_;
  len_[front_] = len;
  ++id_;
  xSemaphoreGive(mtx_);
  TaskHandle_t w = waiter_;
  if (w) xTaskNotifyGive(w);
}

size_t FrameStore::copyLatest(uint8_t* dst, size_t cap, uint32_t& frameId) {
  xSemaphoreTake(mtx_, portMAX_DELAY);
  size_t n = len_[front_];
  if (n > cap) n = 0;
  if (n) memcpy(dst, buf_[front_], n);
  frameId = id_;
  xSemaphoreGive(mtx_);
  return n;
}
