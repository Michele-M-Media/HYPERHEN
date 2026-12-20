#pragma once
#include <string>
#include <fstream>
#include <filesystem>
#include <mutex>
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace hyperhen {

struct HyperConfig {
    // [System]
    std::string version        = "0.9.7";
    bool auto_pause_on_overlay = true;
    int  daemon_mode           = 0; // 0=Active, 1=Standby (Eco), 2=Disabled
    bool daemon_auto_eco       = true;
    bool lua_sandbox_enabled   = true;
    int  lua_port              = 9026;
    int  thermal_throttle_c    = 75;
    int  thermal_emergency_c   = 82;
    int  min_free_ram_mb       = 2000;
    int  rest_mode_resume_delay_sec = 4;

    // [QwenAI]
    bool qwen_enabled          = true;
    bool qwen_auto_switch      = true;
    bool voice_bridge_enabled  = true;
    int  qwen_idle_unload_sec  = 60;
    int  max_idle_model_gb     = 6; // Auto-scaled to 7 GB on PS5 Pro
    std::string qwen_model_idle       = "/data/HyperHEN/models/qwen2.5-7b-instruct-q4_k_m.gguf";
    std::string qwen_model_idle_pro   = "/data/HyperHEN/models/qwen2.5-7b-instruct-q6_k.gguf";
    std::string qwen_model_ingame     = "/data/HyperHEN/models/qwen2.5-1.5b-instruct-q4_k_m.gguf";
    std::string qwen_model_ingame_pro = "/data/HyperHEN/models/qwen2.5-3b-instruct-q4_k_m.gguf";
    int  qwen_threads_idle     = 6;
    int  qwen_threads_ingame   = 3;
    int  qwen_ctx_idle         = 2048;
    int  qwen_ctx_ingame       = 1024;

    // [CheatEngineAI]
    bool ce_enabled            = true;
    bool ce_ai_auto            = true;
    bool ce_autopilot_enabled  = true;
    int  ce_max_scan_mb        = 64;
    int  ce_freeze_interval_ms = 50;
    std::string ce_cheat_dir   = "/data/HyperHEN/cheats";

    // [AudioMP3]
    bool audio_enabled         = true;
    bool audio_auto_mode       = true;
    int  audio_route           = 0; // 0=TV/HDMI, 1=Headphones, 2=DualSense Speaker
    int  audio_quality         = 2; // 0=Eco (24kHz), 1=Standard (44.1kHz), 2=Hi-Fi (48kHz)
    int  audio_eq              = 0; // 0=Flat, 1=Bass Boost, 2=Vocal/Clear, 3=Night Mode
    float audio_volume         = 0.75f;
    bool auto_load_favorites   = true;
    std::string music_dir      = "/data/HyperHEN/music";
    std::string playlist_path  = "/data/HyperHEN/favorites.m3u";

    // [LED]
    bool led_enabled           = true;
    bool status_sync           = true;
    int  led_target            = 0; // 0=Both, 1=DualSense Controller, 2=PS5 Console
    uint8_t led_r              = 0;
    uint8_t led_g              = 220;
    uint8_t led_b              = 255;

    // [XRayHUD]
    bool show_xray_hud         = true;
    bool xray_3d_board         = true;
    bool xray_traces_anim      = true;
    float xray_opacity         = 0.85f;
    int  xray_scale_mode       = 1; // 0=Small (0.85x), 1=Auto/Medium (1.0x), 2=Large (1.25x)
};

class ConfigManager {
public:
    static HyperConfig& Get() {
        static HyperConfig instance;
        return instance;
    }

    // Dual-Path Model Lookup: checks /data/HyperHEN/models/ first, then falls back to v0.9.5 /data/Hyper/models/
    static std::string ResolveModelPath(const std::string& configured_path, const char* fallback_filename) {
        std::error_code ec;
        if (!configured_path.empty() && std::filesystem::exists(configured_path, ec)) {
            return configured_path;
        }
        if (fallback_filename && fallback_filename[0] != '\0') {
            std::string hh_path = std::string("/data/HyperHEN/models/") + fallback_filename;
            if (std::filesystem::exists(hh_path, ec)) return hh_path;

            std::string hyper_v095_path = std::string("/data/Hyper/models/") + fallback_filename;
            if (std::filesystem::exists(hyper_v095_path, ec)) return hyper_v095_path;
        }
        return configured_path;
    }

    static bool Load(const std::string& path) {
        std::lock_guard<std::mutex> lock(Mutex());
        std::ifstream file(path);
        if (!file.is_open()) return false;

        auto& cfg = Get();
        std::string line;
        while (std::getline(file, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            if (line.front() == '[' && line.back() == ']') continue;

            auto eq = line.find('=');
            if (eq == std::string::npos) continue;

            std::string key = Trim(line.substr(0, eq));
            std::string val = Trim(line.substr(eq + 1));

            // [System]
            if (key == "auto_pause_on_overlay")           cfg.auto_pause_on_overlay = ParseBool(val);
            else if (key == "daemon_mode")                cfg.daemon_mode = std::clamp(SafeInt(val, 0), 0, 2);
            else if (key == "daemon_auto_eco")            cfg.daemon_auto_eco = ParseBool(val);
            else if (key == "lua_sandbox_enabled")        cfg.lua_sandbox_enabled = ParseBool(val);
            else if (key == "lua_port")                   cfg.lua_port = SafeInt(val, 9026);
            else if (key == "thermal_throttle_c")         cfg.thermal_throttle_c = SafeInt(val, 75);
            else if (key == "thermal_emergency_c")        cfg.thermal_emergency_c = SafeInt(val, 82);
            else if (key == "min_free_ram_mb")            cfg.min_free_ram_mb = std::max(512, SafeInt(val, 2000));
            else if (key == "rest_mode_resume_delay_sec") cfg.rest_mode_resume_delay_sec = std::clamp(SafeInt(val, 4), 0, 15);

            // [QwenAI]
            else if (key == "qwen_enabled")          cfg.qwen_enabled = ParseBool(val);
            else if (key == "qwen_auto_switch")      cfg.qwen_auto_switch = ParseBool(val);
            else if (key == "voice_bridge_enabled")  cfg.voice_bridge_enabled = ParseBool(val);
            else if (key == "qwen_idle_unload_sec")  cfg.qwen_idle_unload_sec = std::max(0, SafeInt(val, 60));
            else if (key == "max_idle_model_gb")     cfg.max_idle_model_gb = std::clamp(SafeInt(val, 6), 1, 7);
            else if (key == "qwen_model_idle")       cfg.qwen_model_idle = val;
            else if (key == "qwen_model_idle_pro")   cfg.qwen_model_idle_pro = val;
            else if (key == "qwen_model_ingame")     cfg.qwen_model_ingame = val;
            else if (key == "qwen_model_ingame_pro") cfg.qwen_model_ingame_pro = val;
            else if (key == "qwen_threads_idle")     cfg.qwen_threads_idle = std::clamp(SafeInt(val, 6), 1, 6);
            else if (key == "qwen_threads_ingame")   cfg.qwen_threads_ingame = std::clamp(SafeInt(val, 3), 1, 4);
            else if (key == "qwen_ctx_idle")         cfg.qwen_ctx_idle = std::clamp(SafeInt(val, 2048), 256, 4096);
            else if (key == "qwen_ctx_ingame")       cfg.qwen_ctx_ingame = std::clamp(SafeInt(val, 1024), 256, 2048);

            // [CheatEngineAI]
            else if (key == "ce_enabled")            cfg.ce_enabled = ParseBool(val);
            else if (key == "ce_ai_auto")            cfg.ce_ai_auto = ParseBool(val);
            else if (key == "ce_autopilot_enabled")  cfg.ce_autopilot_enabled = ParseBool(val);
            else if (key == "ce_max_scan_mb")        cfg.ce_max_scan_mb = std::clamp(SafeInt(val, 64), 8, 128);
            else if (key == "ce_freeze_interval_ms") cfg.ce_freeze_interval_ms = std::clamp(SafeInt(val, 50), 16, 1000);
            else if (key == "ce_cheat_dir")          cfg.ce_cheat_dir = val;

            // [AudioMP3]
            else if (key == "audio_enabled")       cfg.audio_enabled = ParseBool(val);
            else if (key == "audio_auto_mode")     cfg.audio_auto_mode = ParseBool(val);
            else if (key == "audio_route")         cfg.audio_route = std::clamp(SafeInt(val, 0), 0, 2);
            else if (key == "audio_quality")       cfg.audio_quality = std::clamp(SafeInt(val, 2), 0, 2);
            else if (key == "audio_eq")            cfg.audio_eq = std::clamp(SafeInt(val, 0), 0, 3);
            else if (key == "mp3_volume")          cfg.audio_volume = std::clamp(SafeInt(val, 75), 0, 100) / 100.0f;
            else if (key == "auto_load_favorites") cfg.auto_load_favorites = ParseBool(val);
            else if (key == "music_dir")           cfg.music_dir = val;
            else if (key == "playlist_path")       cfg.playlist_path = val;

            // [LED]
            else if (key == "led_enabled")         cfg.led_enabled = ParseBool(val);
            else if (key == "status_sync")         cfg.status_sync = ParseBool(val);
            else if (key == "led_target")          cfg.led_target = std::clamp(SafeInt(val, 0), 0, 2);
            else if (key == "led_r")               cfg.led_r = static_cast<uint8_t>(std::clamp(SafeInt(val, 0), 0, 255));
            else if (key == "led_g")               cfg.led_g = static_cast<uint8_t>(std::clamp(SafeInt(val, 220), 0, 255));
            else if (key == "led_b")               cfg.led_b = static_cast<uint8_t>(std::clamp(SafeInt(val, 255), 0, 255));

            // [XRayHUD]
            else if (key == "show_xray_hud")       cfg.show_xray_hud = ParseBool(val);
            else if (key == "xray_3d_board")       cfg.xray_3d_board = ParseBool(val);
            else if (key == "xray_traces_anim")    cfg.xray_traces_anim = ParseBool(val);
            else if (key == "xray_opacity")        cfg.xray_opacity = std::clamp(SafeInt(val, 85), 10, 100) / 100.0f;
            else if (key == "xray_scale_mode")     cfg.xray_scale_mode = std::clamp(SafeInt(val, 1), 0, 2);
        }
        return true;
    }

    static float GetXRayScaleMultiplier() {
        int mode = Get().xray_scale_mode;
        if (mode == 0) return 0.85f;
        if (mode == 2) return 1.25f;
        return 1.0f;
    }

private:
    static std::mutex& Mutex() {
        static std::mutex m;
        return m;
    }

    static bool ParseBool(const std::string& v) {
        return (v == "1" || v == "true" || v == "TRUE" || v == "yes");
    }

    static int SafeInt(const std::string& v, int fallback) {
        char* end = nullptr;
        long parsed = std::strtol(v.c_str(), &end, 10);
        return (end != v.c_str()) ? static_cast<int>(parsed) : fallback;
    }

    static std::string Trim(const std::string& s) {
        size_t first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        size_t last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }
};

} // namespace hyperhen
