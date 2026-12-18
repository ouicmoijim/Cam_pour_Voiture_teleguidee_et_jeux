#include "effects/RadialLut.h"
#include "core/FastMath.h"
#include <esp_heap_caps.h>
#include <math.h>

bool RadialLut::begin(int w, int h) {
  w_ = w; h_ = h; cx_ = w / 2; cy_ = h / 2;
  maxR_ = (int)ceilf(sqrtf((float)(cx_ * cx_ + cy_ * cy_))) + 1;
  lut_ = (PolarPx*)heap_caps_malloc(sizeof(PolarPx) * w * h, MALLOC_CAP_SPIRAM);
  if (!lut_) return false;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      float dx = (float)(x - cx_), dy = (float)(y - cy_);
      float r = sqrtf(dx * dx + dy * dy);
      float a = atan2f(dy, dx);                     // -π..π
      int ai = (int)lrintf(a * (fm::SIN_SIZE / fm::TWO_PI_F)) & fm::SIN_MASK;
      lut_[y * w + x] = {(uint16_t)lrintf(r * 16.f), (uint16_t)ai};
    }
  }
  return true;
}
