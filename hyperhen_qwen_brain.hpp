#pragma once
#include <string>
#include <cstdint>
#include "hyperhen_config.hpp"

namespace HyperHEN::AI {

struct ExecutionPlan {
    bool allowed            = false;
    uint8_t active_billions = 0;    // 0, 1 (1.5B), 7, or 14
    std::string model_path;
    int threads             = 2;
    int gpu_layers          = 0;
    int n_ctx               = 512;
    std::string system_prompt;
    std::string deny_reason;
};

inline ExecutionPlan BuildExecutionPlan(
    const Config::AppConfig& cfg,
    bool game_active,
    uint32_t free_ram_mb,
    float cpu_temp_c)
{
    ExecutionPlan plan{};

    if (!cfg.qwen_enabled) {
        plan.deny_reason = "QwenAI disabled in config.ini";
        return plan;
    }

    if (cpu_temp_c >= static_cast<float>(cfg.thermal_emergency_c)) {
        plan.deny_reason = "Thermal emergency guard active (>= 82C)";
        return plan;
    }

    if (free_ram_mb < static_cast<uint32_t>(cfg.min_free_ram_mb)) {
        plan.deny_reason = "RAM guard active (< 2000 MB free)";
        return plan;
    }

    const bool throttled = (cpu_temp_c >= static_cast<float>(cfg.thermal_throttle_c));

    // Mode A: In-Game Active -> Strict Safe-Gaming Memory/AOB/x86-64 Cheat Engine
    if (game_active) {
        plan.allowed         = true;
        plan.active_billions = 1; // 1.5B Q4_K_M
        plan.model_path      = cfg.model_1_5b;
        plan.threads         = throttled ? 1 : 2;
        plan.gpu_layers      = 0; // Strictly 0 RDNA-2 GPU layers while a game is running
        plan.n_ctx           = 512;
        plan.system_prompt   =
            "You are HyperHEN In-Game Engine (Qwen 2.5 Coder 1.5B). "
            "Focus strictly on PS5 x86-64 assembly, AOB byte patterns, float/int32 memory offsets, "
            "and compact cheat patches. Be concise and deterministic.";
        return plan;
    }

    // Mode B: Home Menu / XMB -> Full System, Homebrew & Security Architect with RAM Scaling
    plan.allowed    = true;
    plan.threads    = throttled ? 2 : 4;
    plan.gpu_layers = throttled ? 0 : 16;
    plan.n_ctx      = 2048;
    plan.system_prompt =
        "You are HyperHEN System & Security Architect running on PS5 FreeBSD/Orbis. "
        "Assist with C++20 homebrew engineering, ELF/SPRX analysis, kernel data-only structures, "
        "and Lua 5.4 sandbox scripting.";

    if (cfg.qwen_max_xmb_billions >= 14 && free_ram_mb >= 9600) {
        plan.active_billions = 14;
        plan.model_path      = cfg.model_14b;
    } else if (cfg.qwen_max_xmb_billions >= 7 && free_ram_mb >= 5400) {
        plan.active_billions = 7;
        plan.model_path      = cfg.model_7b;
    } else {
        plan.active_billions = 1;
        plan.model_path      = cfg.model_1_5b;
    }

    return plan;
}

} // namespace HyperHEN::AI
