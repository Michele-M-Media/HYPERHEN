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
};

} // namespace hyperhen
