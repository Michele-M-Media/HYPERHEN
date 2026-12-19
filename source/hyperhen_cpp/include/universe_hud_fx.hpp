#pragma once
#include "imgui.h"
#include <cmath>
namespace hyperhen {
inline void DrawUniverseFx(ImDrawList* d, ImVec2 c, float t, uint8_t a) {
  d->AddCircleFilled(c, 12.0f + 2.5f * std::sin(t * 2.0f), IM_COL32(0, 240, 255, a), 32);
}
}
