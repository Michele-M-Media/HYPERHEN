#ifndef HYPERHEN_BRIDGE_H
#define HYPERHEN_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// =========================================================================
// 1. LIFECYCLE & S3 REST-MODE HOOKS (HyperHEN v0.9.7 Core)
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
// 2. TOOLBOX MENU 1: QWEN AI ASSISTANT + VOICE BRIDGE + MODEL DOWNLOADER
// =========================================================================
void HyperHEN_Toolbox_QwenSetEnabled(bool enabled);
void HyperHEN_Toolbox_QwenSetAutoMode(bool auto_switch);
void HyperHEN_Toolbox_QwenAsk(const char* prompt);
const char* HyperHEN_Toolbox_QwenGetReply(void);
const char* HyperHEN_Toolbox_QwenGetActiveProfile(void);
// model_slot: 0 = 7B Q4 (Base/Slim Idle), 1 = 7B Q6 (PS5 Pro Idle), 2 = 1.5B (In-Game), 3 = 3B (PS5 Pro In-Game)
bool HyperHEN_Toolbox_QwenDownloadModel(int model_slot);
void HyperHEN_Toolbox_VoiceCommand(const char* spoken_text);
const char* HyperHEN_Toolbox_VoiceGetReply(void);

// =========================================================================
// 3. TOOLBOX MENU 2: CHEAT ENGINE AI + LIVE AUTOPILOT
// =========================================================================
void HyperHEN_Toolbox_CheatSetEnabled(bool enabled);
void HyperHEN_Toolbox_CheatSetAiAuto(bool ai_auto);
int  HyperHEN_Toolbox_CheatScan(int value_type, int cmp_mode, const char* value_str);
int  HyperHEN_Toolbox_CheatGetMatchCount(void);
void HyperHEN_Toolbox_CheatWriteAndFreeze(int match_index, const char* new_value_str, bool freeze);
void HyperHEN_Toolbox_CheatClearAll(void);
void HyperHEN_Toolbox_CheatAskAi(const char* question);
bool HyperHEN_Toolbox_CheatSaveTable(const char* title_id);
void HyperHEN_Toolbox_CheatAutopilot(const char* command_text);

// =========================================================================
// 4. TOOLBOX MENU 3: DAEMON CONTROL & INTEGRATED TERMINAL
// =========================================================================
void HyperHEN_Toolbox_DaemonSetMode(int mode);
int  HyperHEN_Toolbox_DaemonGetMode(void);
void HyperHEN_Toolbox_DaemonSetAutoEco(bool auto_eco);
const char* HyperHEN_Toolbox_DaemonGetStatusText(void);
void HyperHEN_Toolbox_TerminalExec(const char* command_line);
const char* HyperHEN_Toolbox_TerminalGetOutput(void);
void HyperHEN_Toolbox_TerminalClear(void);

// =========================================================================
// 5. TOOLBOX MENU 4: AUDIO & MP3 PLAYER
// =========================================================================
void HyperHEN_Toolbox_AudioSetEnabled(bool enabled);
void HyperHEN_Toolbox_AudioSetAutoMode(bool auto_mode);
int  HyperHEN_Toolbox_AudioScanUsb(void);
void HyperHEN_Toolbox_AudioAddWebUrl(const char* stream_url);
void HyperHEN_Toolbox_AudioPlayPause(void);
void HyperHEN_Toolbox_AudioNextTrack(void);
void HyperHEN_Toolbox_AudioSetVolume(int percent_0_to_100);
void HyperHEN_Toolbox_AudioSetRoute(int route);
void HyperHEN_Toolbox_AudioSetQuality(int quality);
void HyperHEN_Toolbox_AudioSetEq(int eq_preset);
const char* HyperHEN_Toolbox_AudioGetTrackName(void);

// =========================================================================
// 6. TOOLBOX MENU 5: LED CONTROL
// =========================================================================
void HyperHEN_Toolbox_LedSetEnabled(bool enabled);
void HyperHEN_Toolbox_LedSetAutoSync(bool status_sync);
void HyperHEN_Toolbox_LedSetTarget(int target);
const char* HyperHEN_Toolbox_LedGetTargetName(void);
int  HyperHEN_Toolbox_LedGetPresetCount(void);
const char* HyperHEN_Toolbox_LedGetPresetName(int index);
void HyperHEN_Toolbox_LedApplyPreset(int index);
void HyperHEN_Toolbox_LedSetRGB(uint8_t r, uint8_t g, uint8_t b);
void HyperHEN_Toolbox_LedGetRGB(uint8_t* out_r, uint8_t* out_g, uint8_t* out_b);

// =========================================================================
// 7. TOOLBOX MENU 6: X-RAY 3D HUD
// =========================================================================
void HyperHEN_Toolbox_ToggleXRayHud(bool enabled);
void HyperHEN_Toolbox_XRaySetHideInGame(bool hide_in_game);
void HyperHEN_Toolbox_XRaySet3DBoard(bool enabled);
void HyperHEN_Toolbox_XRaySetTracesAnim(bool enabled);
void HyperHEN_Toolbox_XRaySetOpacity(int percent_10_to_100);
void HyperHEN_Toolbox_XRaySetScale(int scale_mode);
void HyperHEN_Toolbox_XRayRedetectRevision(void);
const char* HyperHEN_Toolbox_XRayGetCachedRevision(void);

#ifdef __cplusplus
}
#endif

#endif // HYPERHEN_BRIDGE_H
