#pragma once

#include "imgui.h"
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace hyperhen {

struct UniverseTelemetryInput {
  float cpu_temp_c;
  float soc_temp_c;
  float throttle_c;
  float emergency_c;
  uint64_t free_ram_mb;
  int ai_profile_id; // 0 = Standby, 1 = Idle (<=6GB/7GB), 2 = 1.5B In-Game
  bool ai_busy;
  int cheat_matches;
  bool anim_enabled;
};

inline void DrawUniverseFx(ImDrawList* dl, ImVec2 origin, float canvas_w,
                           float canvas_h, float time_sec, uint8_t a_byte,
                           float scale, const UniverseTelemetryInput& in) {
  const float x0 = origin.x - canvas_w * 0.50f;
  const float y0 = origin.y - 16.0f * scale;
  const float x1 = x0 + canvas_w;
  const float y1 = y0 + canvas_h;
  const ImVec2 center(x0 + canvas_w * 0.50f, y0 + canvas_h * 0.48f);

  const uint8_t a_soft = static_cast<uint8_t>(a_byte * 0.45f);
  const uint8_t a_rain = static_cast<uint8_t>(a_byte * 0.55f);

  // 1. Deep-space cyberpunk backdrop & chamfered 45-deg HUD corners
  dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1),
                    IM_COL32(5, 10, 20, static_cast<uint8_t>(a_byte * 0.72f)),
                    4.0f);

  const float c_len = 14.0f * scale;
  const ImU32 col_cyan = IM_COL32(0, 243, 255, a_byte);
  const ImU32 col_mag = IM_COL32(255, 0, 127, a_byte);
  dl->AddLine(ImVec2(x0, y0 + c_len), ImVec2(x0 + c_len, y0), col_cyan, 1.8f);
  dl->AddLine(ImVec2(x0 + c_len, y0), ImVec2(x0 + c_len * 2.2f, y0), col_cyan, 1.8f);
  dl->AddLine(ImVec2(x1 - c_len * 2.2f, y0), ImVec2(x1 - c_len, y0), col_mag, 1.8f);
  dl->AddLine(ImVec2(x1 - c_len, y0), ImVec2(x1, y0 + c_len), col_mag, 1.8f);
  dl->AddLine(ImVec2(x0, y1 - c_len), ImVec2(x0 + c_len, y1), col_mag, 1.8f);
  dl->AddLine(ImVec2(x1 - c_len, y1), ImVec2(x1, y1 - c_len), col_cyan, 1.8f);

  // 2. Slow green 4K Telemetry Matrix Rain in background
  const char* ai_tag = (in.ai_profile_id == 1)   ? "QWEN:7B"
                       : (in.ai_profile_id == 2) ? "QWEN:1.5B"
                                                 : "QWEN:ECO";
  char stream_buf[6][24];
  std::snprintf(stream_buf[0], sizeof(stream_buf[0]), "APU:%.0fC",
                static_cast<double>(in.cpu_temp_c));
  std::snprintf(stream_buf[1], sizeof(stream_buf[1]), "SOC:%.0fC",
                static_cast<double>(in.soc_temp_c));
  std::snprintf(stream_buf[2], sizeof(stream_buf[2]), "RAM:%lluM",
                static_cast<unsigned long long>(in.free_ram_mb));
  std::snprintf(stream_buf[3], sizeof(stream_buf[3]), "%s", ai_tag);
  std::snprintf(stream_buf[4], sizeof(stream_buf[4]), "CE:%d", in.cheat_matches);
  std::snprintf(stream_buf[5], sizeof(stream_buf[5]), "4K:60HZ");

  const float rain_t = in.anim_enabled ? (time_sec * 0.14f) : 0.25f;
  for (int col = 0; col < 6; ++col) {
    const float rx = x0 + 10.0f * scale + static_cast<float>(col) * (canvas_w / 6.0f);
    const float phase = std::fmod(rain_t + static_cast<float>(col) * 0.19f, 1.0f);
    const float ry = y0 + 16.0f * scale + phase * (canvas_h - 42.0f * scale);
    dl->AddText(ImVec2(rx, ry), IM_COL32(0, 255, 136, a_rain), stream_buf[col]);
  }

  // 3. 3D Galaxy spiral arms & tilted Zen 2 orbital rings
  const float rot = in.anim_enabled ? (time_sec * 0.55f) : 0.0f;
  for (int arm = 0; arm < 3; ++arm) {
    const float base_a = rot + static_cast<float>(arm) * 2.094395f;
    for (int s = 1; s <= 18; ++s) {
      const float frac = static_cast<float>(s) / 18.0f;
      const float r = (12.0f + frac * 68.0f) * scale;
      const float ang = base_a + frac * 2.3f;
      const float px = center.x + std::cos(ang) * r * 1.35f;
      const float py = center.y + std::sin(ang) * r * 0.52f;
      const ImU32 star_col = (arm % 2 == 0)
                                 ? IM_COL32(0, 243, 255, a_soft)
                                 : IM_COL32(255, 0, 127, a_soft);
      dl->AddCircleFilled(ImVec2(px, py), (1.8f - frac * 0.9f) * scale, star_col, 8);
    }
  }

  // 8 Zen 2 Physical Core Planets (CCX0 inner ring, CCX1 outer ring)
  for (int core = 0; core < 8; ++core) {
    const bool is_ccx1 = (core >= 4);
    const float orbit_r = (is_ccx1 ? 66.0f : 42.0f) * scale;
    const float speed = is_ccx1 ? (in.ai_busy ? 1.45f : 0.70f) : 0.95f;
    const float ang = (in.anim_enabled ? time_sec * speed : 0.0f) +
                      static_cast<float>(core) * 1.570796f;
    const ImVec2 p_pos(center.x + std::cos(ang) * orbit_r * 1.35f,
                       center.y + std::sin(ang) * orbit_r * 0.52f);
    const ImU32 p_col = is_ccx1 ? IM_COL32(0, 255, 136, a_byte) : col_cyan;
    dl->AddCircleFilled(p_pos, (is_ccx1 ? 3.6f : 3.0f) * scale, p_col, 12);
  }

  // 4. Central APU Singularity with thermal accretion glow
  const float pulse = in.anim_enabled ? (0.82f + 0.18f * std::sin(time_sec * 3.2f)) : 1.0f;
  ImU32 core_col = IM_COL32(0, 243, 255, a_byte);
  ImU32 halo_col = IM_COL32(180, 70, 255, a_soft);
  if (in.soc_temp_c >= in.emergency_c) {
    core_col = IM_COL32(255, 45, 55, a_byte);
    halo_col = IM_COL32(255, 110, 30, a_soft);
  } else if (in.soc_temp_c >= in.throttle_c) {
    core_col = IM_COL32(255, 185, 25, a_byte);
    halo_col = IM_COL32(255, 95, 20, a_soft);
  }
  dl->AddCircle(center, 18.0f * scale * pulse, halo_col, 32, 2.2f);
  dl->AddCircleFilled(center, 11.0f * scale * pulse, core_col, 32);

  // 5. Bottom live thermal oscilloscope wave
  ImVec2 wave[24];
  const float norm_temp =
      (in.soc_temp_c < 35.0f) ? 0.0f : ((in.soc_temp_c > 90.0f) ? 1.0f : (in.soc_temp_c - 35.0f) / 55.0f);
  for (int i = 0; i < 24; ++i) {
    const float fx = static_cast<float>(i) / 23.0f;
    const float wx = x0 + 12.0f * scale + fx * (canvas_w - 24.0f * scale);
    const float ripple =
        std::sin(fx * 10.0f - (in.anim_enabled ? time_sec * 3.0f : 0.0f)) *
        (3.5f + norm_temp * 5.0f) * scale;
    const float wy = y1 - 12.0f * scale - norm_temp * 8.0f * scale + ripple;
    wave[i] = ImVec2(wx, wy);
  }
  dl->AddPolyline(wave, 24, core_col, 0, 1.5f);
  dl->AddText(ImVec2(x0 + 10.0f * scale, y0 + 4.0f * scale),
              IM_COL32(0, 255, 136, a_byte), "4K UHD // UNIVERSE MATRIX HUD");
}

} // namespace hyperhen
