#pragma once
#include "imgui.h"
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_cheat_ai.hpp"
#include "hyperhen_subsystems.hpp"
#include "universe_hud_fx.hpp"
#include <cmath>
#include <cstdio>

namespace hyperhen {

class XRayHud {
public:
    static void Render() {
        const auto& cfg = ConfigManager::Get();
        if (!cfg.show_xray_hud || cfg.daemon_mode == 2) return;

        auto tel = KernelInterface::GetTelemetry();
        const float alpha = cfg.xray_opacity;

        // Auto-Adjust HUD Bot: detects 4K UHD vs 1080p & PS5 Pro/Slim revision
        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        const float disp_w = (disp.x > 100.0f) ? disp.x : 1920.0f;
        const bool is_4k = (disp_w >= 2560.0f);
        float auto_scale = is_4k ? 1.25f : 0.92f;
        if (tel.is_ps5_pro) auto_scale *= 1.08f;

        const float user_mult = ConfigManager::GetXRayScaleMultiplier();
        const float scale = (cfg.xray_scale_mode == 1) ? auto_scale : (auto_scale * user_mult);

        // Safe-Area margin (prevents TV overscan clipping on 1080p & 4K)
        const float margin_x = disp_w * 0.022f;
        const float margin_y = ((disp.y > 100.0f) ? disp.y : 1080.0f) * 0.028f;

        ImGui::SetNextWindowPos(ImVec2(margin_x, margin_y), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(alpha * 0.82f);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav;

        if (ImGui::Begin("##HyperHEN_3DXRay_v096", nullptr, flags)) {
            ImGui::TextColored(ImVec4(0.15f, 0.95f, 1.0f, alpha),
                               "HyperHEN v0.9.6 | %s [%s] | FW %s [%s] | %s AUTO",
                               tel.model_code, tel.board_id, tel.fw_string,
                               tel.hv_xom_disabled ? "Kernel+HV" : "Kernel",
                               is_4k ? "4K" : "1080p");

            if (cfg.xray_3d_board) {
                const float cw = 340.0f * scale;
                const float ch = 185.0f * scale;
                ImVec2 cur = ImGui::GetCursorScreenPos();
                ImGui::Dummy(ImVec2(cw, ch));
                auto prof = QwenBrain::Instance().ActiveProfile();
                int pid = (prof == AIProfile::IDLE_LARGE) ? 1 : (prof == AIProfile::INGAME_COMPACT) ? 2 : 0;
                UniverseTelemetryInput u_in{tel.cpu_temp_c, tel.soc_temp_c,
                                            static_cast<float>(cfg.thermal_throttle_c),
                                            static_cast<float>(cfg.thermal_emergency_c),
                                            tel.free_ram_mb, pid, QwenBrain::Instance().IsBusy(),
                                            CheatEngineAI::Instance().GetMatchCount(),
                                            cfg.xray_traces_anim};
                DrawUniverseFx(ImGui::GetWindowDrawList(),
                               ImVec2(cur.x + cw * 0.50f, cur.y + 16.0f * scale),
                               cw, ch, static_cast<float>(ImGui::GetTime()),
                               static_cast<uint8_t>(alpha * 255.0f), scale, u_in);
            }

            ImVec4 temp_col = ImVec4(0.85f, 0.90f, 0.95f, alpha);
            if (tel.soc_temp_c >= cfg.thermal_emergency_c) temp_col = ImVec4(1.0f, 0.25f, 0.25f, alpha);
            else if (tel.soc_temp_c >= cfg.thermal_throttle_c) temp_col = ImVec4(1.0f, 0.75f, 0.15f, alpha);

            ImGui::TextColored(temp_col, "CPU: %.1f C | SoC: %.1f C | Free RAM: %llu MB",
                               tel.cpu_temp_c, tel.soc_temp_c,
                               static_cast<unsigned long long>(tel.free_ram_mb));

            auto profile = QwenBrain::Instance().ActiveProfile();
            const char* ai_label = (profile == AIProfile::IDLE_LARGE) ? (tel.is_ps5_pro ? "Idle (<=7GB Pro)" : "Idle (<=6GB)") :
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
};

} // namespace hyperhen
