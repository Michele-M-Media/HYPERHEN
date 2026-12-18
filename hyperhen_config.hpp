#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdint>
#include <sys/stat.h>

namespace HyperHEN::Config {

constexpr const char* CONFIG_DIR  = "/data/HyperHEN";
constexpr const char* CONFIG_PATH = "/data/HyperHEN/config.ini";
constexpr const char* M3U_PATH    = "/data/HyperHEN/favorites.m3u";

struct AppConfig {
    // [System]
    bool auto_pause_on_overlay = true;
    bool lua_sandbox_enabled   = true;
    uint16_t lua_port          = 9026;
    int thermal_throttle_c     = 75;
    int thermal_emergency_c    = 82;
    int min_free_ram_mb        = 2000;

    // [QwenAI]
    bool qwen_enabled          = true;
    int qwen_idle_unload_sec   = 60;
    int qwen_max_xmb_billions  = 14; // 14, 7, or 1
    std::string model_1_5b     = "/data/HyperHEN/models/qwen2.5-coder-1.5b-instruct-q4_k_m.gguf";
    std::string model_7b       = "/data/HyperHEN/models/qwen2.5-coder-7b-instruct-q4_k_m.gguf";
    std::string model_14b      = "/data/HyperHEN/models/qwen2.5-coder-14b-instruct-q4_k_m.gguf";

    // [AudioMP3]
    int audio_route            = 1;  // 0 = TV MAIN, 1 = Controller PADSPK, 2 = Both
    int mp3_volume             = 75; // 0 - 100
    bool auto_load_favorites   = true;

    // [LED]
    bool status_sync           = true;
    uint8_t led_r              = 0;
    uint8_t led_g              = 220;
    uint8_t led_b              = 255;
};

inline int SafeStoi(const std::string& val, int fallback) {
    try {
        size_t idx = 0;
        int parsed = std::stoi(val, &idx);
        return (idx > 0) ? parsed : fallback;
    } catch (...) {
        return fallback;
    }
}

inline std::string Trim(const std::string& s) {
    const auto start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    const auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

inline bool SaveDefaultConfig(const AppConfig& cfg = AppConfig{}) {
    mkdir(CONFIG_DIR, 0777);
    std::ofstream out(CONFIG_PATH);
    if (!out.is_open()) return false;

    out << "[System]\n"
        << "auto_pause_on_overlay=" << (cfg.auto_pause_on_overlay ? 1 : 0) << "\n"
        << "lua_sandbox_enabled="   << (cfg.lua_sandbox_enabled ? 1 : 0) << "\n"
        << "lua_port="              << cfg.lua_port << "\n"
        << "thermal_throttle_c="    << cfg.thermal_throttle_c << "\n"
        << "thermal_emergency_c="   << cfg.thermal_emergency_c << "\n"
        << "min_free_ram_mb="       << cfg.min_free_ram_mb << "\n\n"
        << "[QwenAI]\n"
        << "qwen_enabled="          << (cfg.qwen_enabled ? 1 : 0) << "\n"
        << "qwen_idle_unload_sec="  << cfg.qwen_idle_unload_sec << "\n"
        << "qwen_max_xmb_billions=" << cfg.qwen_max_xmb_billions << "\n"
        << "model_1_5b="            << cfg.model_1_5b << "\n"
        << "model_7b="              << cfg.model_7b << "\n"
        << "model_14b="             << cfg.model_14b << "\n\n"
        << "[AudioMP3]\n"
        << "audio_route="           << cfg.audio_route << "\n"
        << "mp3_volume="            << cfg.mp3_volume << "\n"
        << "auto_load_favorites="   << (cfg.auto_load_favorites ? 1 : 0) << "\n\n"
        << "[LED]\n"
        << "status_sync="           << (cfg.status_sync ? 1 : 0) << "\n"
        << "led_r="                 << static_cast<int>(cfg.led_r) << "\n"
        << "led_g="                 << static_cast<int>(cfg.led_g) << "\n"
        << "led_b="                 << static_cast<int>(cfg.led_b) << "\n";
    return true;
}

inline AppConfig LoadOrCreateConfig() {
    AppConfig cfg{};
    std::ifstream in(CONFIG_PATH);
    if (!in.is_open()) {
        SaveDefaultConfig(cfg);
        return cfg;
    }

    std::string line, section;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string val = Trim(line.substr(eq + 1));

        if (section == "System") {
            if (key == "auto_pause_on_overlay") cfg.auto_pause_on_overlay = (SafeStoi(val, 1) != 0);
            else if (key == "lua_sandbox_enabled") cfg.lua_sandbox_enabled = (SafeStoi(val, 1) != 0);
            else if (key == "lua_port") cfg.lua_port = static_cast<uint16_t>(SafeStoi(val, 9026));
            else if (key == "thermal_throttle_c") cfg.thermal_throttle_c = SafeStoi(val, 75);
            else if (key == "thermal_emergency_c") cfg.thermal_emergency_c = SafeStoi(val, 82);
            else if (key == "min_free_ram_mb") cfg.min_free_ram_mb = SafeStoi(val, 2000);
        } else if (section == "QwenAI") {
            if (key == "qwen_enabled") cfg.qwen_enabled = (SafeStoi(val, 1) != 0);
            else if (key == "qwen_idle_unload_sec") cfg.qwen_idle_unload_sec = SafeStoi(val, 60);
            else if (key == "qwen_max_xmb_billions") cfg.qwen_max_xmb_billions = SafeStoi(val, 14);
            else if (key == "model_1_5b") cfg.model_1_5b = val;
            else if (key == "model_7b") cfg.model_7b = val;
            else if (key == "model_14b") cfg.model_14b = val;
        } else if (section == "AudioMP3") {
            if (key == "audio_route") cfg.audio_route = std::clamp(SafeStoi(val, 1), 0, 2);
            else if (key == "mp3_volume") cfg.mp3_volume = std::clamp(SafeStoi(val, 75), 0, 100);
            else if (key == "auto_load_favorites") cfg.auto_load_favorites = (SafeStoi(val, 1) != 0);
        } else if (section == "LED") {
            if (key == "status_sync") cfg.status_sync = (SafeStoi(val, 1) != 0);
            else if (key == "led_r") cfg.led_r = static_cast<uint8_t>(std::clamp(SafeStoi(val, 0), 0, 255));
            else if (key == "led_g") cfg.led_g = static_cast<uint8_t>(std::clamp(SafeStoi(val, 220), 0, 255));
            else if (key == "led_b") cfg.led_b = static_cast<uint8_t>(std::clamp(SafeStoi(val, 255), 0, 255));
        }
    }
    return cfg;
}

} // namespace HyperHEN::Config
