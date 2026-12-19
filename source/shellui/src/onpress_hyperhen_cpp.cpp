#include "onpress.hpp"
#include "hyperhen_bridge.h"

#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int parse_int_or(const std::string& val, int fallback) {
    if (val.empty())
        return fallback;
    char* end = nullptr;
    long parsed = std::strtol(val.c_str(), &end, 10);
    return (end != val.c_str()) ? static_cast<int>(parsed) : fallback;
}

OnPressResult handle_hh_press(OnPressContext& ctx) {
    const std::string& id = ctx.id;
    const std::string& val = ctx.value;

    // 1. Qwen AI Assistant
    if (id == "id_hh_qwen_mode") {
        HyperHEN_Toolbox_SetQwenMode(parse_int_or(val, 2));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_prompt") {
        if (!val.empty())
            HyperHEN_Toolbox_AskQwen(val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 2. Cheat Engine KI
    if (id == "id_hh_cheat_mode") {
        HyperHEN_Toolbox_SetCheatAiMode(parse_int_or(val, 2));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_scan") {
        HyperHEN_Toolbox_RunCheatScan(0, parse_int_or(val, 0));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_export") {
        HyperHEN_Toolbox_ExportCheats();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 3. Daemon Control & Terminal
    if (id == "id_hh_daemon_mode") {
        HyperHEN_Toolbox_SetDaemonMode(parse_int_or(val, 1));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_term_cmd") {
        if (!val.empty()) {
            char out_buf[512] = {};
            HyperHEN_Toolbox_ExecTerminal(val.c_str(), out_buf, sizeof(out_buf));
        }
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 4. Audio & MP3 Player
    if (id == "id_hh_audio_mode") {
        HyperHEN_Toolbox_SetAudioMode(parse_int_or(val, 2));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_play") {
        HyperHEN_Toolbox_AudioCommand(1, nullptr);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_stop") {
        HyperHEN_Toolbox_AudioCommand(0, nullptr);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_next") {
        HyperHEN_Toolbox_AudioCommand(2, nullptr);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_route") {
        HyperHEN_Toolbox_SetAudioRoute(parse_int_or(val, 0));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 5. LED Control
    if (id == "id_hh_led_mode") {
        HyperHEN_Toolbox_SetLedMode(parse_int_or(val, 2));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_led_preset") {
        HyperHEN_Toolbox_SetLedPreset(parse_int_or(val, 0));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 6. X-Ray 3D HUD
    if (id == "id_hh_xray_mode") {
        HyperHEN_Toolbox_SetXRayMode(parse_int_or(val, 2));
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_xray_alpha") {
        HyperHEN_Toolbox_XRaySetOpacity(parse_int_or(val, 70));
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_xray_hide_game") {
        HyperHEN_Toolbox_XRaySetHideInGame(val == "1" || val == "true");
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    return OnPressResult::NotMine;
}

const OnPressPrefixEntry kHhPrefixTable[] = {
    {"id_hh_", handle_hh_press},
};

} // namespace

const OnPressPrefixEntry* onpress_hyperhen_cpp_prefix(size_t* out_count) {
    if (out_count)
        *out_count = sizeof(kHhPrefixTable) / sizeof(kHhPrefixTable[0]);
    return kHhPrefixTable;
}
