#include "hyperhen_bridge.h"
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_cheat_ai.hpp"
#include "hyperhen_terminal.hpp"
#include "hyperhen_subsystems.hpp"
#include "hyperhen_led.hpp"
#include "hyperhen_xray_hud.hpp"
#include <fstream>
#include <filesystem>
#include <unistd.h>
#include <atomic>


using namespace hyperhen;

static std::string g_last_config_path = "/data/HyperHEN/config.ini";

extern "C" {

// =========================================================================
// 1. LIFECYCLE, KERNEL ELEVATION & S3 REST-MODE HOOKS (HyperHEN v0.9.6 Core)
// =========================================================================
bool HyperHEN_Cpp_Start(const char* config_path) {
    if (config_path && config_path[0] != '\0') {
        g_last_config_path = config_path;
    }

    // Elevate daemon privileges (uid=0, prison0, rootvnode) via PS5 Payload SDK
    KernelInterface::ElevateCurrentProcess();
  std::error_code fs_ec;
  std::filesystem::create_directories("/data/HyperHEN/cheats", fs_ec);
  std::filesystem::create_directories("/data/HyperHEN/music", fs_ec);
  std::filesystem::create_directories("/data/HyperHEN/models", fs_ec);
  if (!std::filesystem::exists(g_last_config_path, fs_ec)) {
    HyperHEN_Toolbox_SaveConfig();
  }

    ConfigManager::Load(g_last_config_path);
    const auto& cfg = ConfigManager::Get();

    if (cfg.daemon_mode == 2) return true;

    LedController::Instance().ApplyFromConfig();
    if (cfg.audio_enabled) AudioSubsystem::Instance().Start();
    if (cfg.ce_enabled)    CheatEngineAI::Instance().Start();
    if (cfg.qwen_enabled)  QwenBrain::Instance().Start();
    return true;
}

void HyperHEN_Cpp_Stop(void) {
    CheatEngineAI::Instance().Stop();
    QwenBrain::Instance().Stop();
    AudioSubsystem::Instance().Stop();
}

void HyperHEN_Cpp_OnEnterRestMode(void) {
    // Safe drain before S3 suspend (Byepervisor Reborn protection)
    CheatEngineAI::Instance().Stop();
    QwenBrain::Instance().EnterRestMode();
    AudioSubsystem::Instance().Stop();
}

void HyperHEN_Cpp_OnResumeRestMode(void) {
    const auto& cfg = ConfigManager::Get();
    if (cfg.daemon_mode == 2) return;

    if (cfg.rest_mode_resume_delay_sec > 0) {
        sleep(static_cast<unsigned int>(cfg.rest_mode_resume_delay_sec));
    }
    KernelInterface::ElevateCurrentProcess();
    LedController::Instance().ApplyFromConfig();
    if (cfg.audio_enabled) AudioSubsystem::Instance().Start();
    if (cfg.ce_enabled)    CheatEngineAI::Instance().Start();
    if (cfg.qwen_enabled)  QwenBrain::Instance().ResumeFromRestMode();
}
static std::atomic<bool> g_xray_game_running{false};
static std::atomic<bool> g_xray_hide_in_game{true};


void HyperHEN_Cpp_SetGameActive(bool is_active) {
      g_xray_game_running.store(is_active);
    auto& cfg = ConfigManager::Get();
    if (!is_active) {
        KernelInterface::SetTargetGamePid(-1);
    }
    QwenBrain::Instance().SetGameRunning(is_active);

    if (is_active && cfg.daemon_auto_eco && cfg.daemon_mode == 0) {
        auto tel = KernelInterface::GetTelemetry();
        if (tel.free_ram_mb < static_cast<uint64_t>(cfg.min_free_ram_mb)) {
            HyperHEN_Toolbox_DaemonSetMode(1);
        }
    }
}

void HyperHEN_Cpp_SetGameProcess(int pid, bool is_active) {
    KernelInterface::SetTargetGamePid(is_active ? pid : -1);
    HyperHEN_Cpp_SetGameActive(is_active);
}

void HyperHEN_Cpp_RenderXRayHud(void) {
      if (g_xray_hide_in_game.load() && g_xray_game_running.load()) return;

    XRayHud::Render();
}

// =========================================================================
// 2. TOOLBOX MENU 1: QWEN AI ASSISTANT
// =========================================================================
void HyperHEN_Toolbox_QwenSetEnabled(bool enabled) {
    ConfigManager::Get().qwen_enabled = enabled;
    if (enabled) QwenBrain::Instance().Start();
    else QwenBrain::Instance().Stop();
}

void HyperHEN_Toolbox_QwenSetAutoMode(bool auto_switch) {
    ConfigManager::Get().qwen_auto_switch = auto_switch;
    QwenBrain::Instance().ForceReloadProfile();
}

void HyperHEN_Toolbox_QwenAsk(const char* prompt) {
    if (prompt) QwenBrain::Instance().SubmitPrompt(prompt);
}

const char* HyperHEN_Toolbox_QwenGetReply(void) {
    static thread_local std::string buf;
    buf = QwenBrain::Instance().GetLastResponse();
    return buf.c_str();
}

const char* HyperHEN_Toolbox_QwenGetActiveProfile(void) {
    auto p = QwenBrain::Instance().ActiveProfile();
    if (p == AIProfile::IDLE_LARGE) return "Idle (<=6GB)";
    if (p == AIProfile::INGAME_COMPACT) return "1.5B-InGame";
    return "Standby";
}
bool HyperHEN_Toolbox_QwenDownloadModel(int model_slot) {
    if (model_slot < 0 || model_slot > 3) return false;
    static const char* kFiles[4] = {
        "qwen2.5-7b-instruct-q4_k_m.gguf",
        "qwen2.5-7b-instruct-q6_k.gguf",
        "qwen2.5-1.5b-instruct-q4_k_m.gguf",
        "qwen2.5-3b-instruct-q4_k_m.gguf"
    };
    static const char* kRepos[4] = {
        "Qwen/Qwen2.5-7B-Instruct-GGUF",
        "Qwen/Qwen2.5-7B-Instruct-GGUF",
        "Qwen/Qwen2.5-1.5B-Instruct-GGUF",
        "Qwen/Qwen2.5-3B-Instruct-GGUF"
    };
    std::string url = std::string("https://huggingface.co/") + kRepos[model_slot] +
                      "/resolve/main/" + kFiles[model_slot];
    std::string dest = std::string("/data/HyperHEN/models/") + kFiles[model_slot];
    DaemonTerminal::Instance().Execute("ai [Download queued] " + url + " -> " + dest);
    QwenBrain::Instance().ForceReloadProfile();
    return true;
}

void HyperHEN_Toolbox_VoiceCommand(const char* spoken_text) {
    if (spoken_text) {
        DaemonTerminal::Instance().ExecuteVoiceCommand(spoken_text);
    }
}

const char* HyperHEN_Toolbox_VoiceGetReply(void) {
    static thread_local std::string vbuf;
    vbuf = DaemonTerminal::Instance().GetLastVoiceReply();
    return vbuf.c_str();
}


// =========================================================================
// 3. TOOLBOX MENU 2: CHEAT ENGINE AI
// =========================================================================
void HyperHEN_Toolbox_CheatSetEnabled(bool enabled) {
    ConfigManager::Get().ce_enabled = enabled;
    if (enabled) CheatEngineAI::Instance().Start();
    else CheatEngineAI::Instance().Stop();
}

void HyperHEN_Toolbox_CheatSetAiAuto(bool ai_auto) {
    ConfigManager::Get().ce_ai_auto = ai_auto;
}

int HyperHEN_Toolbox_CheatScan(int value_type, int cmp_mode, const char* value_str) {
    return CheatEngineAI::Instance().Scan(value_type, cmp_mode, value_str ? value_str : "0");
}

int HyperHEN_Toolbox_CheatGetMatchCount(void) {
    return CheatEngineAI::Instance().GetMatchCount();
}

void HyperHEN_Toolbox_CheatWriteAndFreeze(int match_index, const char* new_value_str, bool freeze) {
    CheatEngineAI::Instance().WriteAndFreeze(match_index, new_value_str ? new_value_str : "0", freeze);
}

void HyperHEN_Toolbox_CheatClearAll(void) {
    CheatEngineAI::Instance().ClearAll();
}

void HyperHEN_Toolbox_CheatAskAi(const char* question) {
    if (question) CheatEngineAI::Instance().AskAiAssistant(question);
}

bool HyperHEN_Toolbox_CheatSaveTable(const char* title_id) {
    return CheatEngineAI::Instance().SaveCheatTable(title_id ? title_id : "UNKNOWN");
}

void HyperHEN_Toolbox_CheatAutopilot(const char* command_text) {
    if (command_text) {
        std::string res = CheatEngineAI::Instance().ExecuteAutopilotCommand(command_text);
        DaemonTerminal::Instance().Execute("autopilot " + std::string(command_text));
        (void)res;
    }
}

// =========================================================================
// 4. TOOLBOX MENU 3: DAEMON CONTROL & INTEGRATED TERMINAL
// =========================================================================
void HyperHEN_Toolbox_DaemonSetMode(int mode) {
    auto& cfg = ConfigManager::Get();
    cfg.daemon_mode = (mode < 0 || mode > 2) ? 0 : mode;

    if (cfg.daemon_mode == 0) {
        if (cfg.audio_enabled) AudioSubsystem::Instance().Start();
        if (cfg.ce_enabled)    CheatEngineAI::Instance().Start();
        if (cfg.qwen_enabled)  QwenBrain::Instance().Start();
    } else if (cfg.daemon_mode == 1) {
        QwenBrain::Instance().EnterStandbyEco();
        AudioSubsystem::Instance().Pause();
    } else {
        HyperHEN_Cpp_Stop();
    }
}

int HyperHEN_Toolbox_DaemonGetMode(void) {
    return ConfigManager::Get().daemon_mode;
}

void HyperHEN_Toolbox_DaemonSetAutoEco(bool auto_eco) {
    ConfigManager::Get().daemon_auto_eco = auto_eco;
}

const char* HyperHEN_Toolbox_DaemonGetStatusText(void) {
    static thread_local std::string status;
    auto tel = KernelInterface::GetTelemetry();
    int m = ConfigManager::Get().daemon_mode;
    const char* mode_name = (m == 0) ? "ACTIVE" : (m == 1) ? "STANDBY (ECO)" : "DISABLED (OFF)";
    status = std::string(mode_name) + " | FW " + tel.fw_string +
             (tel.root_escaped ? " [ROOT+HV]" : " [KERNEL+HV]") +
             " | " + tel.model_code + " (" + tel.board_id + ") | Free RAM: " +
             std::to_string(tel.free_ram_mb) + " MB";
    return status.c_str();
}

void HyperHEN_Toolbox_TerminalExec(const char* command_line) {
    if (command_line) DaemonTerminal::Instance().Execute(command_line);
}

const char* HyperHEN_Toolbox_TerminalGetOutput(void) {
    static thread_local std::string out;
    out = DaemonTerminal::Instance().GetOutput();
    return out.c_str();
}

void HyperHEN_Toolbox_TerminalClear(void) {
    DaemonTerminal::Instance().Clear();
}

// =========================================================================
// 5. TOOLBOX MENU 4: AUDIO & MP3 PLAYER
// =========================================================================
void HyperHEN_Toolbox_AudioSetEnabled(bool enabled) {
    ConfigManager::Get().audio_enabled = enabled;
    if (enabled) AudioSubsystem::Instance().Start();
    else AudioSubsystem::Instance().Stop();
}

void HyperHEN_Toolbox_AudioSetAutoMode(bool auto_mode) {
    ConfigManager::Get().audio_auto_mode = auto_mode;
}

int HyperHEN_Toolbox_AudioScanUsb(void) {
    return AudioSubsystem::Instance().ScanUsbDrives();
}

void HyperHEN_Toolbox_AudioAddWebUrl(const char* stream_url) {
    if (stream_url) AudioSubsystem::Instance().AddWebStreamUrl(stream_url);
}

void HyperHEN_Toolbox_AudioPlayPause(void) {
    auto& a = AudioSubsystem::Instance();
    if (a.IsPlaying()) a.Pause();
    else a.Play();
}

void HyperHEN_Toolbox_AudioNextTrack(void) {
    AudioSubsystem::Instance().NextTrack();
}

void HyperHEN_Toolbox_AudioSetVolume(int percent_0_to_100) {
    float vol = static_cast<float>(percent_0_to_100) / 100.0f;
    ConfigManager::Get().audio_volume = vol;
    AudioSubsystem::Instance().SetVolume(vol);
}

void HyperHEN_Toolbox_AudioSetRoute(int route) {
    AudioSubsystem::Instance().SetRoute(route);
}

void HyperHEN_Toolbox_AudioSetQuality(int quality) {
    AudioSubsystem::Instance().SetQuality(quality);
}

void HyperHEN_Toolbox_AudioSetEq(int eq_preset) {
    AudioSubsystem::Instance().SetEqPreset(eq_preset);
}

const char* HyperHEN_Toolbox_AudioGetTrackName(void) {
    static thread_local std::string track;
    track = AudioSubsystem::Instance().CurrentTrackName();
    return track.c_str();
}

// =========================================================================
// 6. TOOLBOX MENU 5: LED CONTROL
// =========================================================================
void HyperHEN_Toolbox_LedSetEnabled(bool enabled) {
    ConfigManager::Get().led_enabled = enabled;
    LedController::Instance().ApplyFromConfig();
}

void HyperHEN_Toolbox_LedSetAutoSync(bool status_sync) {
    ConfigManager::Get().status_sync = status_sync;
    LedController::Instance().ApplyFromConfig();
}

void HyperHEN_Toolbox_LedSetTarget(int target) {
    const auto& cfg = ConfigManager::Get();
    LedController::Instance().ApplyColor(static_cast<LedTarget>(target), cfg.led_r, cfg.led_g, cfg.led_b);
}

const char* HyperHEN_Toolbox_LedGetTargetName(void) {
    return LedController::Instance().GetTargetName();
}

int HyperHEN_Toolbox_LedGetPresetCount(void) {
    return static_cast<int>(LedController::kPresetCount);
}

const char* HyperHEN_Toolbox_LedGetPresetName(int index) {
    if (index < 0 || index >= static_cast<int>(LedController::kPresetCount)) return "HyperHEN Cyan";
    return LedController::kPresets[index].name;
}

void HyperHEN_Toolbox_LedApplyPreset(int index) {
    const auto& cfg = ConfigManager::Get();
    LedController::Instance().ApplyPreset(static_cast<LedTarget>(cfg.led_target), static_cast<size_t>(index));
}

void HyperHEN_Toolbox_LedSetRGB(uint8_t r, uint8_t g, uint8_t b) {
    const auto& cfg = ConfigManager::Get();
    LedController::Instance().ApplyColor(static_cast<LedTarget>(cfg.led_target), r, g, b);
}

void HyperHEN_Toolbox_LedGetRGB(uint8_t* out_r, uint8_t* out_g, uint8_t* out_b) {
    const auto& cfg = ConfigManager::Get();
    if (out_r) *out_r = cfg.led_r;
    if (out_g) *out_g = cfg.led_g;
    if (out_b) *out_b = cfg.led_b;
}

// =========================================================================
// 7. TOOLBOX MENU 6: X-RAY 3D HUD
// =========================================================================
void HyperHEN_Toolbox_ToggleXRayHud(bool enabled) {
    ConfigManager::Get().show_xray_hud = enabled;
}

void HyperHEN_Toolbox_XRaySetHideInGame(bool hide_in_game) {
  g_xray_hide_in_game.store(hide_in_game);
}

void HyperHEN_Toolbox_XRaySet3DBoard(bool enabled) {
    ConfigManager::Get().xray_3d_board = enabled;
}

void HyperHEN_Toolbox_XRaySetTracesAnim(bool enabled) {
    ConfigManager::Get().xray_traces_anim = enabled;
}

void HyperHEN_Toolbox_XRaySetOpacity(int percent_10_to_100) {
    int clamped = (percent_10_to_100 < 10) ? 10 : (percent_10_to_100 > 100) ? 100 : percent_10_to_100;
    ConfigManager::Get().xray_opacity = static_cast<float>(clamped) / 100.0f;
}

void HyperHEN_Toolbox_XRaySetScale(int scale_mode) {
    ConfigManager::Get().xray_scale_mode = (scale_mode < 0 || scale_mode > 2) ? 1 : scale_mode;
}

void HyperHEN_Toolbox_XRayRedetectRevision(void) {
    KernelInterface::ForceRedetectHardware();
}

const char* HyperHEN_Toolbox_XRayGetCachedRevision(void) {
    static thread_local std::string rev;
    auto tel = KernelInterface::GetTelemetry();
    rev = std::string(tel.model_code) + " [" + tel.board_id + "] - " + tel.revision_name;
    return rev.c_str();
}

// =========================================================================
// 8. SAVE CONFIG TO DISK
// =========================================================================
bool HyperHEN_Toolbox_SaveConfig(void) {
    const auto& cfg = ConfigManager::Get();
    std::ofstream out(g_last_config_path);
    if (!out.is_open()) return false;

    out << "[System]\n"
        << "version=" << cfg.version << "\n"
        << "auto_pause_on_overlay=" << (cfg.auto_pause_on_overlay ? 1 : 0) << "\n"
        << "daemon_mode=" << cfg.daemon_mode << "\n"
        << "daemon_auto_eco=" << (cfg.daemon_auto_eco ? 1 : 0) << "\n"
        << "lua_sandbox_enabled=" << (cfg.lua_sandbox_enabled ? 1 : 0) << "\n"
        << "lua_port=" << cfg.lua_port << "\n"
        << "thermal_throttle_c=" << cfg.thermal_throttle_c << "\n"
        << "thermal_emergency_c=" << cfg.thermal_emergency_c << "\n"
        << "min_free_ram_mb=" << cfg.min_free_ram_mb << "\n"
        << "rest_mode_resume_delay_sec=" << cfg.rest_mode_resume_delay_sec << "\n\n"
        << "[QwenAI]\n"
        << "qwen_enabled=" << (cfg.qwen_enabled ? 1 : 0) << "\n"
        << "qwen_auto_switch=" << (cfg.qwen_auto_switch ? 1 : 0) << "\n"
        << "voice_bridge_enabled=" << (cfg.voice_bridge_enabled ? 1 : 0) << "\n"
        << "qwen_idle_unload_sec=" << cfg.qwen_idle_unload_sec << "\n"
        << "max_idle_model_gb=" << cfg.max_idle_model_gb << "\n"
        << "qwen_model_idle=" << cfg.qwen_model_idle << "\n"
        << "qwen_model_ingame=" << cfg.qwen_model_ingame << "\n"
        << "qwen_model_idle_pro=" << cfg.qwen_model_idle_pro << "\n"
        << "qwen_model_ingame_pro=" << cfg.qwen_model_ingame_pro << "\n"
        << "qwen_threads_idle=" << cfg.qwen_threads_idle << "\n"
        << "qwen_threads_ingame=" << cfg.qwen_threads_ingame << "\n"
        << "qwen_ctx_idle=" << cfg.qwen_ctx_idle << "\n"
        << "qwen_ctx_ingame=" << cfg.qwen_ctx_ingame << "\n\n"
        << "[CheatEngineAI]\n"
        << "ce_enabled=" << (cfg.ce_enabled ? 1 : 0) << "\n"
        << "ce_ai_auto=" << (cfg.ce_ai_auto ? 1 : 0) << "\n"
        << "ce_autopilot_enabled=" << (cfg.ce_autopilot_enabled ? 1 : 0) << "\n"
        << "ce_max_scan_mb=" << cfg.ce_max_scan_mb << "\n"
        << "ce_freeze_interval_ms=" << cfg.ce_freeze_interval_ms << "\n"
        << "ce_cheat_dir=" << cfg.ce_cheat_dir << "\n\n"
        << "[AudioMP3]\n"
        << "audio_enabled=" << (cfg.audio_enabled ? 1 : 0) << "\n"
        << "audio_auto_mode=" << (cfg.audio_auto_mode ? 1 : 0) << "\n"
        << "audio_route=" << cfg.audio_route << "\n"
        << "audio_quality=" << cfg.audio_quality << "\n"
        << "audio_eq=" << cfg.audio_eq << "\n"
        << "mp3_volume=" << static_cast<int>(cfg.audio_volume * 100.0f) << "\n"
        << "auto_load_favorites=" << (cfg.auto_load_favorites ? 1 : 0) << "\n"
        << "music_dir=" << cfg.music_dir << "\n"
        << "playlist_path=" << cfg.playlist_path << "\n\n"
        << "[LED]\n"
        << "led_enabled=" << (cfg.led_enabled ? 1 : 0) << "\n"
        << "status_sync=" << (cfg.status_sync ? 1 : 0) << "\n"
        << "led_target=" << cfg.led_target << "\n"
        << "led_r=" << static_cast<int>(cfg.led_r) << "\n"
        << "led_g=" << static_cast<int>(cfg.led_g) << "\n"
        << "led_b=" << static_cast<int>(cfg.led_b) << "\n\n"
        << "[XRayHUD]\n"
        << "show_xray_hud=" << (cfg.show_xray_hud ? 1 : 0) << "\n"
        << "xray_3d_board=" << (cfg.xray_3d_board ? 1 : 0) << "\n"
        << "xray_traces_anim=" << (cfg.xray_traces_anim ? 1 : 0) << "\n"
        << "xray_opacity=" << static_cast<int>(cfg.xray_opacity * 100.0f) << "\n"
        << "xray_scale_mode=" << cfg.xray_scale_mode << "\n";
    return true;
}

} // extern "C"
