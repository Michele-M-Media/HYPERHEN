#ifndef HYPERHEN_BRIDGE_H
#define HYPERHEN_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// =========================================================================
// 1. LIFECYCLE & S3 REST-MODE HOOKS (HyperHEN v0.9.6 Core)
// =========================================================================
bool HyperHEN_Cpp_Start(const char* config_path);
void HyperHEN_Cpp_Stop(void);
void HyperHEN_Cpp_OnEnterRestMode(void);
void HyperHEN_Cpp_OnResumeRestMode(void);
void HyperHEN_Cpp_SetGameActive(bool is_active);
void HyperHEN_Cpp_SetGameProcess(int pid, bool is_active);
void HyperHEN_Cpp_RenderXRayHud(void);
bool HyperHEN_Toolbox_SaveConfig(void);

// =========================================================================
// 2. TOOLBOX MENU 1: QWEN AI ASSISTANT (Master + Auto-Mode + Dual-Model)
// =========================================================================
void HyperHEN_Toolbox_QwenSetEnabled(bool enabled);
void HyperHEN_Toolbox_QwenSetAutoMode(bool auto_switch);
void HyperHEN_Toolbox_QwenAsk(const char* prompt);
const char* HyperHEN_Toolbox_QwenGetReply(void);
const char* HyperHEN_Toolbox_QwenGetActiveProfile(void);

// =========================================================================
// 3. TOOLBOX MENU 2: CHEAT ENGINE AI (Scanner, Freeze, AI Trainer)
// =========================================================================
void HyperHEN_Toolbox_CheatSetEnabled(bool enabled);
void HyperHEN_Toolbox_CheatSetAiAuto(bool ai_auto);
// value_type: 0 = Int32, 1 = Int64, 2 = Float | cmp_mode: 0 = Exact, 1 = Increased, 2 = Decreased, 3 = Unknown
int  HyperHEN_Toolbox_CheatScan(int value_type, int cmp_mode, const char* value_str);
int  HyperHEN_Toolbox_CheatGetMatchCount(void);
void HyperHEN_Toolbox_CheatWriteAndFreeze(int match_index, const char* new_value_str, bool freeze);
void HyperHEN_Toolbox_CheatClearAll(void);
void HyperHEN_Toolbox_CheatAskAi(const char* question);
bool HyperHEN_Toolbox_CheatSaveTable(const char* title_id);

// =========================================================================
// 4. TOOLBOX MENU 3: DAEMON CONTROL & INTEGRATED TERMINAL
// =========================================================================
// mode: 0 = Active, 1 = Standby (Smart Eco), 2 = Disabled
void HyperHEN_Toolbox_DaemonSetMode(int mode);
int  HyperHEN_Toolbox_DaemonGetMode(void);
void HyperHEN_Toolbox_DaemonSetAutoEco(bool auto_eco);
const char* HyperHEN_Toolbox_DaemonGetStatusText(void);

// Built-in Terminal / Direct Code & Memory Injector
// Commands: "help", "status", "peek <hex>", "poke <hex> <val>", "inject_hex <addr> <bytes>", "lua <code>", "ai <prompt>"
void HyperHEN_Toolbox_TerminalExec(const char* command_line);
const char* HyperHEN_Toolbox_TerminalGetOutput(void);
void HyperHEN_Toolbox_TerminalClear(void);

// =========================================================================
// 5. TOOLBOX MENU 4: AUDIO & MP3 PLAYER (USB Scan, Web Streams, Routing, EQ)
// =========================================================================
void HyperHEN_Toolbox_AudioSetEnabled(bool enabled);
void HyperHEN_Toolbox_AudioSetAutoMode(bool auto_mode);
int  HyperHEN_Toolbox_AudioScanUsb(void);
void HyperHEN_Toolbox_AudioAddWebUrl(const char* stream_url);
void HyperHEN_Toolbox_AudioPlayPause(void);
void HyperHEN_Toolbox_AudioNextTrack(void);
void HyperHEN_Toolbox_AudioSetVolume(int percent_0_to_100);
// route: 0 = TV/HDMI, 1 = Headphones/Headset, 2 = DualSense Controller Speaker
void HyperHEN_Toolbox_AudioSetRoute(int route);
// quality: 0 = Eco (24kHz), 1 = Standard (44.1kHz), 2 = Hi-Fi (48kHz)
void HyperHEN_Toolbox_AudioSetQuality(int quality);
// eq: 0 = Flat, 1 = Bass Boost, 2 = Vocal/Clear, 3 = Night Mode
void HyperHEN_Toolbox_AudioSetEq(int eq_preset);
const char* HyperHEN_Toolbox_AudioGetTrackName(void);

// =========================================================================
// 6. TOOLBOX MENU 5: LED CONTROL (DualSense Controller & PS5 Console)
// =========================================================================
void HyperHEN_Toolbox_LedSetEnabled(bool enabled);
void HyperHEN_Toolbox_LedSetAutoSync(bool status_sync);
// target: 0 = Both, 1 = DualSense Controller, 2 = PS5 Console Chassis
void HyperHEN_Toolbox_LedSetTarget(int target);
const char* HyperHEN_Toolbox_LedGetTargetName(void);
int  HyperHEN_Toolbox_LedGetPresetCount(void);
const char* HyperHEN_Toolbox_LedGetPresetName(int index);
void HyperHEN_Toolbox_LedApplyPreset(int index);
void HyperHEN_Toolbox_LedSetRGB(uint8_t r, uint8_t g, uint8_t b);
void HyperHEN_Toolbox_LedGetRGB(uint8_t* out_r, uint8_t* out_g, uint8_t* out_b);

// =========================================================================
// 7. TOOLBOX MENU 6: X-RAY 3D HUD (Opacity, 3D PCB, Traces, Revision Cache)
// =========================================================================
void HyperHEN_Toolbox_ToggleXRayHud(bool enabled);
void HyperHEN_Toolbox_XRaySetHideInGame(bool hide_in_game);
void HyperHEN_Toolbox_XRaySet3DBoard(bool enabled);
void HyperHEN_Toolbox_XRaySetTracesAnim(bool enabled);
void HyperHEN_Toolbox_XRaySetOpacity(int percent_10_to_100);
// scale_mode: 0 = Small (0.85x), 1 = Medium (1.0x), 2 = Large (1.25x)
void HyperHEN_Toolbox_XRaySetScale(int scale_mode);
void HyperHEN_Toolbox_XRayRedetectRevision(void);
const char* HyperHEN_Toolbox_XRayGetCachedRevision(void);

#ifdef __cplusplus
}
#endif

#endif // HYPERHEN_BRIDGE_H
