// =============================================================================
//  ParallelRunner.h — découpe un traitement "ligne par ligne" sur les 2 cœurs.
//  Le cœur appelant (rendu, cœur 1) traite le haut de l'image pendant qu'une
//  tâche ouvrière épinglée sur le cœur 0 traite le bas. Sert aux effets.
// =============================================================================
#pragma once
#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

class ParallelRunner {
 public:
  using RowFn = void (*)(void* ctx, int y0, int y1);

  bool begin(int workerCore, int priority, float split);
  // Exécute fn sur [0,h) : [0,s) ici, [s,h) sur le cœur ouvrier. Bloquant.
  void run(RowFn fn, void* ctx, int h);

 private:
  static void workerEntry(void* arg);
  SemaphoreHandle_t start_ = nullptr;
  SemaphoreHandle_t done_ = nullptr;
  TaskHandle_t worker_ = nullptr;
  volatile RowFn fn_ = nullptr;
  void* volatile ctx_ = nullptr;
  volatile int y0_ = 0, y1_ = 0;
  float split_ = 0.5f;
};
