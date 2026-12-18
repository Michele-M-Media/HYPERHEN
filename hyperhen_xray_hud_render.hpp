#pragma once
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include "hyperhen_menu_ext.hpp"

namespace HyperHEN::HUD {

inline void Render3DXRayTelemetryHUD(const IPC::TelemetrySnapshot& snap, float anim_time_sec) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl) return;

    const ImVec2 origin(40.0f, 40.0f);
    const ImVec2 box_size(430.0f, 270.0f);
    const ImVec2 box_max(origin.x + box_size.x, origin.y + box_size.y);

    // Translucent Cybernetic Frame
    dl->AddRectFilled(origin, box_max, IM_COL32(8, 14, 24, 210), 12.0f);
    dl->AddRect(origin, box_max, IM_COL32(0, 220, 255, 190), 12.0f, 0, 1.8f);

    // Curved PS5 Side Plates Silhouette (Left & Right 3D Perspective Wings)
    const ImVec2 left_wing[4] = {
        ImVec2(origin.x + 14.0f, origin.y + 38.0f),
        ImVec2(origin.x + 30.0f, origin.y + 32.0f),
        ImVec2(origin.x + 26.0f, origin.y + 225.0f),
        ImVec2(origin.x + 10.0f, origin.y + 215.0f)
    };
    const ImVec2 right_wing[4] = {
        ImVec2(origin.x + 210.0f, origin.y + 32.0f),
        ImVec2(origin.x + 226.0f, origin.y + 38.0f),
        ImVec2(origin.x + 230.0f, origin.y + 215.0f),
        ImVec2(origin.x + 214.0f, origin.y + 225.0f)
    };
    dl->AddConvexPolyFilled(left_wing, 4, IM_COL32(200, 235, 255, 45));
    dl->AddPolyline(left_wing, 4, IM_COL32(0, 220, 255, 160), ImDrawFlags_Closed, 1.5f);
    dl->AddConvexPolyFilled(right_wing, 4, IM_COL32(200, 235, 255, 45));
    dl->AddPolyline(right_wing, 4, IM_COL32(0, 220, 255, 160), ImDrawFlags_Closed, 1.5f);

    // 3D Blower Turbine (RPM & Color scaled by CPU Temp)
    const ImVec2 fan_center(origin.x + 76.0f, origin.y + 84.0f);
    const float fan_radius = 30.0f;
    const float temp_ratio = (snap.cpu_temp_c - 45.0f) / 40.0f;
    const ImU32 fan_col = (snap.cpu_temp_c >= 75.0f)
        ? IM_COL32(255, 65, 30, 230)
        : IM_COL32(0, 230, 255, 220);

    dl->AddCircle(fan_center, fan_radius, fan_col, 32, 1.8f);
    const float spin_speed = 3.0f + (temp_ratio > 0.0f ? temp_ratio * 9.0f : 0.0f);
    for (int b = 0; b < 9; ++b) {
        float angle = anim_time_sec * spin_speed + (b * 6.28318f / 9.0f);
        ImVec2 tip(fan_center.x + std::cos(angle) * (fan_radius - 3.0f),
                   fan_center.y + std::sin(angle) * (fan_radius - 3.0f));
        dl->AddLine(fan_center, tip, fan_col, 1.6f);
    }

    // 8x Zen 2 CPU Cores (0-3 Cyan Game vs. 4-7 Purple Daemon 0xF0)
    for (int c = 0; c < 8; ++c) {
        const int col_idx = c % 4;
        const int row_idx = c / 4;
        const float cx = origin.x + 124.0f + col_idx * 20.0f;
        const float cy = origin.y + 62.0f + row_idx * 24.0f;
        const bool is_daemon_core = (c >= 4);
        const ImU32 core_col = is_daemon_core
            ? IM_COL32(185, 60, 255, 230)  // Purple: Daemon Affinity 0xF0
            : IM_COL32(0, 230, 255, 230);   // Cyan: Game Cores 0-3

        dl->AddRectFilled(ImVec2(cx, cy), ImVec2(cx + 15.0f, cy + 17.0f), core_col, 2.0f);
    }

    // 8x GDDR6 Memory Chips with Animated Data Pulses
    for (int m = 0; m < 8; ++m) {
        const float mx = origin.x + 42.0f + m * 21.0f;
        const float my = origin.y + 156.0f;
        dl->AddRect(ImVec2(mx, my), ImVec2(mx + 16.0f, my + 24.0f), IM_COL32(0, 200, 255, 180), 2.0f);

        float pulse = 0.5f + 0.5f * std::sin(anim_time_sec * 5.0f + m * 0.8f);
        ImU32 pulse_col = IM_COL32(0, 255, 180, static_cast<int>(80 + pulse * 160));
        dl->AddRectFilled(ImVec2(mx + 3.0f, my + 4.0f), ImVec2(mx + 13.0f, my + 20.0f), pulse_col, 1.0f);
    }

    // Vertical X-Ray Laser Scanner Sweep
    const float scan_y = origin.y + 30.0f + std::fmod(anim_time_sec * 65.0f, 195.0f);
    dl->AddLine(ImVec2(origin.x + 14.0f, scan_y), ImVec2(origin.x + 226.0f, scan_y), IM_COL32(0, 255, 210, 170), 1.5f);

    // Right Telemetry Readout Panel + 2000 MB RAM Guard Bar
    char buf[128];
    const float tx = origin.x + 242.0f;
    dl->AddText(ImVec2(tx, origin.y + 18.0f), IM_COL32(0, 240, 255, 255), "HYPERHEN v0.9.5 X-RAY");

    std::snprintf(buf, sizeof(buf), "Title: %s (%s)",
                  snap.active_title_id,
                  snap.game_paused ? "PAUSED" : (snap.game_active ? "ACTIVE" : "XMB"));
    dl->AddText(ImVec2(tx, origin.y + 44.0f), IM_COL32(230, 245, 255, 255), buf);

    std::snprintf(buf, sizeof(buf), "SoC: %.1f C | %.0f W", snap.cpu_temp_c, snap.soc_power_w);
    dl->AddText(ImVec2(tx, origin.y + 68.0f), fan_col, buf);

    std::snprintf(buf, sizeof(buf), "Qwen AI: %s (%uB)",
                  snap.qwen_loaded ? "LOADED" : "IDLE", snap.qwen_active_billions);
    dl->AddText(ImVec2(tx, origin.y + 92.0f), IM_COL32(200, 120, 255, 255), buf);

    std::snprintf(buf, sizeof(buf), "Free RAM: %u / %u MB", snap.free_ram_mb, snap.total_ram_mb);
    dl->AddText(ImVec2(tx, origin.y + 124.0f), IM_COL32(220, 240, 255, 255), buf);

    // RAM Bar + 2000 MB Guard Threshold Line
    const ImVec2 bar_min(tx, origin.y + 146.0f);
    const ImVec2 bar_max(tx + 168.0f, origin.y + 162.0f);
    const float fill_ratio = static_cast<float>(snap.free_ram_mb) / static_cast<float>(snap.total_ram_mb > 0 ? snap.total_ram_mb : 16384);
    const float guard_x = bar_min.x + (2000.0f / 16384.0f) * 168.0f;

    dl->AddRectFilled(bar_min, bar_max, IM_COL32(30, 45, 65, 220), 3.0f);
    dl->AddRectFilled(bar_min, ImVec2(bar_min.x + fill_ratio * 168.0f, bar_max.y),
                      (snap.free_ram_mb < 2000) ? IM_COL32(255, 60, 60, 240) : IM_COL32(0, 230, 160, 240), 3.0f);
    dl->AddLine(ImVec2(guard_x, bar_min.y - 3.0f), ImVec2(guard_x, bar_max.y + 3.0f), IM_COL32(255, 210, 0, 255), 2.0f);
    dl->AddText(ImVec2(tx, origin.y + 168.0f), IM_COL32(255, 210, 0, 220), "Yellow Line: 2000 MB RAM Guard");
}

} // namespace HyperHEN::HUD
