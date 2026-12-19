#pragma once
#include "imgui.h"
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_cheat_ai.hpp"
#include "hyperhen_subsystems.hpp"
#include <cmath>
#include <cstdio>

namespace hyperhen {

class XRayHud {
public:
    static void Render() {
        const auto& cfg = ConfigManager::Get();
        if (!cfg.show_xray_hud || cfg.daemon_mode == 2) return;

        const float alpha = cfg.xray_opacity;
        const float scale = ConfigManager::GetXRayScaleMultiplier();

        ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(alpha * 0.82f);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav;

        if (ImGui::Begin("##HyperHEN_3DXRay_v096", nullptr, flags)) {
            auto tel = KernelInterface::GetTelemetry();

            ImGui::TextColored(ImVec4(0.15f, 0.95f, 1.0f, alpha),
                               "HyperHEN v0.9.6 | %s [%s] | FW %s [%s]",
                               tel.model_code, tel.board_id, tel.fw_string,
                               tel.hv_xom_disabled ? "Kernel+HV" : "Kernel");

            if (cfg.xray_3d_board) {
                DrawIsometric3DBoard(tel, cfg, alpha, scale);
            }

            ImVec4 temp_col = ImVec4(0.85f, 0.90f, 0.95f, alpha);
            if (tel.soc_temp_c >= cfg.thermal_emergency_c) temp_col = ImVec4(1.0f, 0.25f, 0.25f, alpha);
            else if (tel.soc_temp_c >= cfg.thermal_throttle_c) temp_col = ImVec4(1.0f, 0.75f, 0.15f, alpha);

            ImGui::TextColored(temp_col, "CPU: %.1f C | SoC: %.1f C | Free RAM: %llu MB",
                               tel.cpu_temp_c, tel.soc_temp_c,
                               static_cast<unsigned long long>(tel.free_ram_mb));

            auto profile = QwenBrain::Instance().ActiveProfile();
            const char* ai_label = (profile == AIProfile::IDLE_LARGE) ? "Idle (<=6GB)" :
                                   (profile == AIProfile::INGAME_COMPACT) ? "1.5B-InGame" : "Standby";

            ImGui::TextColored(ImVec4(0.75f, 0.85f, 0.95f, alpha),
                               "Qwen AI: %s %s | Cheats: %d",
                               ai_label, QwenBrain::Instance().IsBusy() ? "[STREAMING]" : "",
                               CheatEngineAI::Instance().GetMatchCount());

            if (AudioSubsystem::Instance().IsPlaying()) {
                ImGui::TextColored(ImVec4(0.4f, 0.95f, 0.65f, alpha),
                                   "MP3: %s", AudioSubsystem::Instance().CurrentTrackName().c_str());
            }
        }
        ImGui::End();
    }

private:
    static ImVec2 IsoProject(ImVec2 origin, float x, float y, float z, float scale) {
        float iso_x = (x - y) * 0.866f * scale;
        float iso_y = ((x + y) * 0.5f - z) * scale;
        return ImVec2(origin.x + iso_x, origin.y + iso_y);
    }

    static void DrawIsoBox(ImDrawList* dl, ImVec2 origin,
                           float x, float y, float z, float w, float d, float h,
                           ImU32 col_top, ImU32 col_left, ImU32 col_right, ImU32 col_edge, float scale) {
        ImVec2 t0 = IsoProject(origin, x,     y,     z + h, scale);
        ImVec2 t1 = IsoProject(origin, x + w, y,     z + h, scale);
        ImVec2 t2 = IsoProject(origin, x + w, y + d, z + h, scale);
        ImVec2 t3 = IsoProject(origin, x,     y + d, z + h, scale);

        ImVec2 b1 = IsoProject(origin, x + w, y,     z, scale);
        ImVec2 b2 = IsoProject(origin, x + w, y + d, z, scale);
        ImVec2 b3 = IsoProject(origin, x,     y + d, z, scale);

        dl->AddQuadFilled(t0, t1, t2, t3, col_top);
        dl->AddQuadFilled(t3, t2, b2, b3, col_left);
        dl->AddQuadFilled(t1, t2, b2, b1, col_right);

        dl->AddQuad(t0, t1, t2, t3, col_edge, 1.2f);
        dl->AddLine(t3, b3, col_edge, 1.0f);
        dl->AddLine(t2, b2, col_edge, 1.0f);
        dl->AddLine(t1, b1, col_edge, 1.0f);
    }

    static void DrawAnimatedTrace(ImDrawList* dl, ImVec2 p0, ImVec2 p1, ImVec2 p2,
                                  ImU32 base_col, ImU32 pulse_col, float phase, bool active) {
        dl->AddLine(p0, p1, base_col, 1.6f);
        dl->AddLine(p1, p2, base_col, 1.6f);

        if (!active) return;

        float t = std::fmod(phase, 1.0f);
        ImVec2 dot = (t < 0.5f)
            ? ImVec2(p0.x + (p1.x - p0.x) * (t * 2.0f), p0.y + (p1.y - p0.y) * (t * 2.0f))
            : ImVec2(p1.x + (p2.x - p1.x) * ((t - 0.5f) * 2.0f), p1.y + (p2.y - p1.y) * ((t - 0.5f) * 2.0f));

        dl->AddCircleFilled(dot, 3.2f, pulse_col);
        dl->AddCircle(dot, 5.2f, (pulse_col & 0x00FFFFFF) | 0x55000000, 12, 1.2f);
    }

    static void DrawIsometric3DBoard(const SystemTelemetry& tel, const HyperConfig& cfg,
                                     float alpha, float scale) {
        const float canvas_w = 340.0f * scale;
        const float canvas_h = 185.0f * scale;
        ImVec2 cursor = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(canvas_w, canvas_h));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 origin(cursor.x + canvas_w * 0.50f, cursor.y + 22.0f * scale);

        const uint8_t a_byte = static_cast<uint8_t>(alpha * 255.0f);
        const float time_sec = static_cast<float>(ImGui::GetTime());
        const bool anim = cfg.xray_traces_anim;

        // 1. Mainboard PCB base
        ImU32 pcb_top   = IM_COL32(10, 28, 42, a_byte);
        ImU32 pcb_left  = IM_COL32(6, 18, 28, a_byte);
        ImU32 pcb_right = IM_COL32(8, 22, 34, a_byte);
        ImU32 pcb_edge  = IM_COL32(0, 210, 255, a_byte);
        DrawIsoBox(dl, origin, 0.0f, 0.0f, 0.0f, 150.0f, 115.0f, 4.0f,
                   pcb_top, pcb_left, pcb_right, pcb_edge, scale);

        // 2. Central Oberon / Trinity APU (CPU + GPU Die) with thermal glow
        float blink = 0.65f + 0.35f * std::sin(time_sec * 4.5f);
        ImU32 apu_top = IM_COL32(0, static_cast<int>(180 * blink), 255, a_byte);
        if (tel.soc_temp_c >= cfg.thermal_emergency_c) {
            apu_top = IM_COL32(255, static_cast<int>(45 * blink), 45, a_byte);
        } else if (tel.soc_temp_c >= cfg.thermal_throttle_c) {
            apu_top = IM_COL32(255, static_cast<int>(175 * blink), 20, a_byte);
        }
        DrawIsoBox(dl, origin, 52.0f, 36.0f, 4.0f, 44.0f, 44.0f, 7.0f,
                   apu_top, IM_COL32(15, 70, 110, a_byte), IM_COL32(20, 95, 145, a_byte),
                   IM_COL32(180, 250, 255, a_byte), scale);

        // 3. GDDR6 Unified Memory Modules
        ImU32 ram_top  = IM_COL32(20, 120, 95, a_byte);
        ImU32 ram_edge = IM_COL32(50, 255, 170, a_byte);
        DrawIsoBox(dl, origin, 22.0f, 24.0f, 4.0f, 16.0f, 22.0f, 4.5f, ram_top, pcb_left, pcb_right, ram_edge, scale);
        DrawIsoBox(dl, origin, 22.0f, 64.0f, 4.0f, 16.0f, 22.0f, 4.5f, ram_top, pcb_left, pcb_right, ram_edge, scale);
        DrawIsoBox(dl, origin, 110.0f, 24.0f, 4.0f, 16.0f, 22.0f, 4.5f, ram_top, pcb_left, pcb_right, ram_edge, scale);

        // 4. Custom SSD Controller & Southbridge I/O
        DrawIsoBox(dl, origin, 108.0f, 68.0f, 4.0f, 24.0f, 24.0f, 5.0f,
                   IM_COL32(95, 45, 160, a_byte), pcb_left, pcb_right, IM_COL32(200, 120, 255, a_byte), scale);

        // 5. Glowing animated bus traces
        float ai_speed = QwenBrain::Instance().IsBusy() ? 2.4f : 0.75f;
        bool ce_active = (CheatEngineAI::Instance().GetMatchCount() > 0);

        DrawAnimatedTrace(dl,
            IsoProject(origin, 52.0f, 45.0f, 5.0f, scale),
            IsoProject(origin, 42.0f, 45.0f, 5.0f, scale),
            IsoProject(origin, 38.0f, 35.0f, 5.0f, scale),
            IM_COL32(0, 130, 170, a_byte), IM_COL32(120, 255, 255, a_byte),
            time_sec * ai_speed, anim);

        DrawAnimatedTrace(dl,
            IsoProject(origin, 52.0f, 68.0f, 5.0f, scale),
            IsoProject(origin, 44.0f, 75.0f, 5.0f, scale),
            IsoProject(origin, 38.0f, 75.0f, 5.0f, scale),
            IM_COL32(30, 150, 95, a_byte), IM_COL32(100, 255, 160, a_byte),
            time_sec * 0.95f + 0.3f, anim);

        DrawAnimatedTrace(dl,
            IsoProject(origin, 96.0f, 66.0f, 5.0f, scale),
            IsoProject(origin, 102.0f, 80.0f, 5.0f, scale),
            IsoProject(origin, 108.0f, 80.0f, 5.0f, scale),
            IM_COL32(130, 60, 200, a_byte), IM_COL32(230, 160, 255, a_byte),
            time_sec * 1.15f + 0.6f, anim);

        DrawAnimatedTrace(dl,
            IsoProject(origin, 96.0f, 44.0f, 5.0f, scale),
            IsoProject(origin, 103.0f, 35.0f, 5.0f, scale),
            IsoProject(origin, 110.0f, 35.0f, 5.0f, scale),
            IM_COL32(180, 130, 20, a_byte), IM_COL32(255, 220, 70, a_byte),
            time_sec * (ce_active ? 2.2f : 0.6f), anim);

        dl->AddText(IsoProject(origin, 60.0f, 50.0f, 12.0f, scale), IM_COL32(255, 255, 255, a_byte), "APU");
        dl->AddText(IsoProject(origin, 23.0f, 30.0f, 9.5f, scale), IM_COL32(180, 255, 220, a_byte), "RAM");
        dl->AddText(IsoProject(origin, 111.0f, 74.0f, 10.0f, scale), IM_COL32(230, 190, 255, a_byte), "I/O");
    }
};

} // namespace hyperhen
