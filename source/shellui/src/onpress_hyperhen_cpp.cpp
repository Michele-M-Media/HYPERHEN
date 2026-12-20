#include "onpress.hpp"
#include "hyperhen_bridge.h"

#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int g_last_cheat_type = 0;
std::string g_last_cheat_val = "100";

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

    // 1. Qwen AI Assistant + Voice Bridge + Model Downloader (v0.9.7)
    if (id == "id_hh_qwen_mode") {
        const int mode = parse_int_or(val, 2);
        HyperHEN_Toolbox_QwenSetEnabled(mode != 0);
        HyperHEN_Toolbox_QwenSetAutoMode(mode == 2);
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_prompt") {
        if (!val.empty())
            HyperHEN_Toolbox_QwenAsk(val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_voice") {
        if (!val.empty())
            HyperHEN_Toolbox_VoiceCommand(val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_dl_7b") {
        HyperHEN_Toolbox_QwenDownloadModel(0);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_dl_7b_pro") {
        HyperHEN_Toolbox_QwenDownloadModel(1);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_dl_15b") {
        HyperHEN_Toolbox_QwenDownloadModel(2);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_dl_3b_pro") {
        HyperHEN_Toolbox_QwenDownloadModel(3);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_qwen_unload") {
        HyperHEN_Toolbox_QwenSetEnabled(false);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 2. Cheat Engine KI + Live Autopilot (v0.9.7)
    if (id == "id_hh_cheat_mode") {
        const int mode = parse_int_or(val, 2);
        HyperHEN_Toolbox_CheatSetEnabled(mode != 0);
        HyperHEN_Toolbox_CheatSetAiAuto(mode == 2);
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_autopilot") {
        if (!val.empty())
            HyperHEN_Toolbox_CheatAutopilot(val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_type") {
        g_last_cheat_type = parse_int_or(val, 0);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_val") {
        if (!val.empty())
            g_last_cheat_val = val;
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_scan") {
        HyperHEN_Toolbox_CheatClearAll();
        HyperHEN_Toolbox_CheatScan(g_last_cheat_type, 0, g_last_cheat_val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_next") {
        HyperHEN_Toolbox_CheatScan(g_last_cheat_type, 0, g_last_cheat_val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_freeze") {
        const bool freeze = (val == "1" || val == "true");
        HyperHEN_Toolbox_CheatWriteAndFreeze(0, g_last_cheat_val.c_str(), freeze);
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_cheat_export") {
        HyperHEN_Toolbox_CheatAskAi("Analyze current memory matches and generate cheat table");
        HyperHEN_Toolbox_CheatSaveTable("CUSA00000");
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 3. Daemon Control & Terminal
    if (id == "id_hh_daemon_mode") {
        const int mode = parse_int_or(val, 2);
        HyperHEN_Toolbox_DaemonSetMode(mode);
        HyperHEN_Toolbox_DaemonSetAutoEco(mode == 2);
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_term_cmd") {
        if (!val.empty())
            HyperHEN_Toolbox_TerminalExec(val.c_str());
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 4. Audio & MP3 Player
    if (id == "id_hh_audio_mode") {
        const int mode = parse_int_or(val, 1);
        HyperHEN_Toolbox_AudioSetEnabled(mode != 0);
        HyperHEN_Toolbox_AudioSetAutoMode(mode == 2);
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_scan") {
        HyperHEN_Toolbox_AudioScanUsb();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_play_pause") {
        HyperHEN_Toolbox_AudioPlayPause();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_next") {
        HyperHEN_Toolbox_AudioNextTrack();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_audio_route") {
        HyperHEN_Toolbox_AudioSetRoute(parse_int_or(val, 0));
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 5. LED Control
    if (id == "id_hh_led_mode") {
        const int mode = parse_int_or(val, 2);
        HyperHEN_Toolbox_LedSetEnabled(mode != 0);
        HyperHEN_Toolbox_LedSetAutoSync(mode == 2);
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }
    if (id == "id_hh_led_preset") {
        HyperHEN_Toolbox_LedApplyPreset(parse_int_or(val, 0));
        HyperHEN_Toolbox_SaveConfig();
        ctx.dirty = true;
        return OnPressResult::Consumed;
    }

    // 6. X-Ray 3D HUD
    if (id == "id_hh_xray_mode") {
        const int mode = parse_int_or(val, 0);
        HyperHEN_Toolbox_ToggleXRayHud(mode != 0);
        HyperHEN_Toolbox_SaveConfig();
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
