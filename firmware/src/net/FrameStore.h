// =============================================================================
//  FrameStore — double tampon de la dernière image JPEG produite.
//  L'encodeur écrit dans le tampon "arrière" sans verrou, publish() échange
//  les tampons sous mutex et réveille la tâche de streaming (notification
//  FreeRTOS → envoi immédiat, pas d'attente active).
// =============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

class FrameStore {
 public:
  bool begin(size_t capacity);
  uint8_t* back() { return buf_[1 - front_]; }
  size_t capacity() const { return cap_; }
  void publish(size_t len);
  // Copie la dernière image publiée ; renvoie sa taille (0 si aucune).
  size_t copyLatest(uint8_t* dst, size_t cap, uint32_t& frameId);
  void setWaiter(TaskHandle_t t) { waiter_ = t; }
  uint32_t frameId() const { return id_; }

 private:
  uint8_t* buf_[2] = {nullptr, nullptr};
  size_t len_[2] = {0, 0};
  size_t cap_ = 0;
  volatile int front_ = 0;
  volatile uint32_t id_ = 0;
  SemaphoreHandle_t mtx_ = nullptr;
  volatile TaskHandle_t waiter_ = nullptr;
};
