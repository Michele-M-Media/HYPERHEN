#pragma once
#include <cstdio>
#include <cstring>
#include <imgui.h>
#include "hyperhen_subsystems_v095.hpp"

namespace HyperHEN::UI {

inline void RenderHyperHENSettingsSubmenus() {
    auto& daemon = Subsystems::DaemonController::Instance();
    auto cfg = daemon.GetConfigCopy();
    auto snap = daemon.GetTelemetrySnapshot();
    bool cfg_dirty = false;

    if (ImGui::BeginTabBar("HyperHEN_Submenus_v095")) {

        // 1. Daemon Manager & Process Auto-Pause
        if (ImGui::BeginTabItem("Daemon Manager")) {
            ImGui::TextColored(
                daemon.IsRunning() ? ImVec4(0.2f, 1.0f, 0.4f, 1.0f) : ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                "Ring-3 Daemon (Zen 2 Cores 4-7 / 0xF0): %s",
                daemon.IsRunning() ? "ACTIVE" : "STOPPED"
            );
            ImGui::Text("Active Title: %s | Free RAM: %u MB | CPU Temp: %.1f C",
                        snap.active_title_id, snap.free_ram_mb, snap.cpu_temp_c);
            ImGui::Separator();

            if (ImGui::Checkbox("Auto-Pause Game on Overlay Open (SIGSTOP/SIGCONT)", &cfg.auto_pause_on_overlay)) {
                daemon.SetAutoPauseEnabled(cfg.auto_pause_on_overlay);
                cfg_dirty = true;
            }
            if (ImGui::Button("Force Resume Active Game (SIGCONT)")) {
                daemon.ForceResumeActiveGame();
            }
            ImGui::SameLine();
            if (ImGui::Button(daemon.IsRunning() ? "Restart Daemon" : "Start Daemon")) {
                if (daemon.IsRunning()) daemon.Stop();
                daemon.Start();
            }

            if (ImGui::Checkbox("Lua 5.4 Sandbox Listener (127.0.0.1:9026)", &cfg.lua_sandbox_enabled)) {
                cfg_dirty = true;
            }
            ImGui::EndTabItem();
        }

        // 2. MP3 & Dual-Audio Routing
        if (ImGui::BeginTabItem("MP3 & Audio Routing")) {
            const char* routes[] = { "TV / HDMI (MAIN Stereo)", "DualSense Speaker (PADSPK Mono)", "Dual Output (TV + Controller)" };
            if (ImGui::Combo("Audio Output Route", &cfg.audio_route, routes, 3)) {
                daemon.SetAudioRoute(cfg.audio_route);
                cfg_dirty = true;
            }
            if (ImGui::SliderInt("MP3 Volume (%)", &cfg.mp3_volume, 0, 100)) {
                daemon.SetMp3Volume(cfg.mp3_volume);
                cfg_dirty = true;
            }
            ImGui::Separator();

            if (ImGui::Button("Play / Next Favorite (.m3u)")) {
                daemon.NextFavoriteMp3();
            }
            ImGui::SameLine();
            if (ImGui::Button("Pause / Resume")) {
                daemon.TogglePauseMp3();
            }
            ImGui::SameLine();
            if (ImGui::Button("Stop")) {
                daemon.StopMp3();
            }
            ImGui::EndTabItem();
        }

        // 3. Qwen Dual-Brain AI & Safe-Gaming Preset
        if (ImGui::BeginTabItem("Qwen AI & Thermal Guard")) {
            if (ImGui::Checkbox("Enable Dual-Brain Qwen AI", &cfg.qwen_enabled)) {
                cfg_dirty = true;
            }
            ImGui::Text("Current Mode: %s",
                        snap.game_active
                            ? "IN-GAME SAFE MODE (1.5B Coder | 2 Threads | 0 GPU Layers | ctx=512)"
                            : "XMB ARCHITECT MODE (Auto 14B/7B/1.5B | 4 Threads | 16 GPU Layers | ctx=2048)");

            if (ImGui::SliderInt("Idle Auto-Unload (sec)", &cfg.qwen_idle_unload_sec, 15, 300)) cfg_dirty = true;
            if (ImGui::SliderInt("Min Free RAM Guard (MB)", &cfg.min_free_ram_mb, 1500, 4096)) cfg_dirty = true;
            if (ImGui::SliderInt("Thermal Throttle (C)", &cfg.thermal_throttle_c, 65, 80)) cfg_dirty = true;
            if (ImGui::SliderInt("Thermal Emergency Cutoff (C)", &cfg.thermal_emergency_c, 75, 88)) cfg_dirty = true;

            if (ImGui::Button("Apply Safe-Gaming Preset")) {
                cfg.qwen_enabled = true;
                cfg.qwen_idle_unload_sec = 60;
                cfg.min_free_ram_mb = 2000;
                cfg.thermal_throttle_c = 75;
                cfg.thermal_emergency_c = 82;
                cfg_dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Unload AI Model Now")) {
                daemon.UnloadQwenNow();
            }
            ImGui::EndTabItem();
        }

        // 4. DualSense LED & Lightbar Control
        if (ImGui::BeginTabItem("LED Control")) {
            if (ImGui::Checkbox("Sync Lightbar with System Status (AI / Pause / Thermal)", &cfg.status_sync)) {
                daemon.SetLedStatusSync(cfg.status_sync);
                cfg_dirty = true;
            }
            float col[3] = { cfg.led_r / 255.0f, cfg.led_g / 255.0f, cfg.led_b / 255.0f };
            if (ImGui::ColorEdit3("Custom Lightbar RGB", col)) {
                cfg.led_r = static_cast<uint8_t>(col[0] * 255.0f);
                cfg.led_g = static_cast<uint8_t>(col[1] * 255.0f);
                cfg.led_b = static_cast<uint8_t>(col[2] * 255.0f);
                daemon.SetLedRgb(cfg.led_r, cfg.led_g, cfg.led_b);
                cfg_dirty = true;
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    if (cfg_dirty) {
        daemon.UpdateConfig(cfg);
    }
}

} // namespace HyperHEN::UI
