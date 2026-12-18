#include "core/FastMath.h"

namespace fm {

int16_t g_sin[SIN_SIZE];

void init() {
  for (int i = 0; i < SIN_SIZE; ++i) {
    g_sin[i] = (int16_t)lrintf(32767.0f * sinf(TWO_PI_F * (float)i / (float)SIN_SIZE));
  }
}

}  // namespace fm
