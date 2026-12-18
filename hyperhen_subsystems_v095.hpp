#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <thread>
#include <cstdint>
#include "hyperhen_config.hpp"
#include "hyperhen_menu_ext.hpp"
#include "hyperhen_qwen_brain.hpp"

namespace HyperHEN::Subsystems {

class DaemonController {
public:
    static DaemonController& Instance();

    bool Start();
    void Stop();
    bool IsRunning() const { return running_.load(); }

    // Telemetry & Process Control
    IPC::TelemetrySnapshot GetTelemetrySnapshot();
    bool SetAutoPauseEnabled(bool enabled);
    bool ForceResumeActiveGame();

    // Audio & MP3
    bool PlayMp3(const std::string& path);
    void TogglePauseMp3();
    void StopMp3();
    bool NextFavoriteMp3();
    void SetAudioRoute(int route); // 0=MAIN, 1=PADSPK, 2=BOTH
    void SetMp3Volume(int vol_0_100);

    // LED & DualSense
    void SetLedRgb(uint8_t r, uint8_t g, uint8_t b);
    void SetLedStatusSync(bool sync);

    // Qwen AI
    std::string RunQwenQuery(const std::string& prompt);
    void UnloadQwenNow();

    // Config Access
    Config::AppConfig GetConfigCopy();
    void UpdateConfig(const Config::AppConfig& new_cfg);

private:
    DaemonController() = default;
    ~DaemonController();

    bool AcquirePidLock();
    void ReleasePidLock();
    void PinDaemonCores0xF0();

    void IpcServerLoop();
    void LuaSandboxLoop();
    void WatchdogLoop();
    void AudioPlaybackLoop();

    void LoadFavoritesM3U();
    uint32_t QueryFreeRamMB() const;
    float QueryCpuTempC() const;
    int ScanActiveGameProcess(std::string& out_title_id) const;
    void UpdateHardwareLedForState(bool throttled, bool game_paused, bool qwen_busy);

    std::atomic<bool> running_{false};
    std::atomic<bool> mp3_playing_{false};
    std::atomic<bool> mp3_paused_{false};
    std::atomic<bool> mp3_stop_req_{false};
    std::atomic<bool> qwen_loaded_{false};
    std::atomic<uint8_t> qwen_billions_{0};
    std::atomic<uint64_t> last_qwen_use_sec_{0};

    std::mutex cfg_mtx_;
    Config::AppConfig cfg_{};

    std::mutex audio_mtx_;
    std::string current_mp3_path_;
    std::vector<std::string> favorites_list_;
    size_t favorite_idx_ = 0;

    std::mutex proc_mtx_;
    int tracked_game_pid_ = -1;
    bool tracked_game_paused_ = false;
    std::string tracked_title_id_ = "NONE";

    int ipc_sock_fd_ = -1;
    int lua_sock_fd_ = -1;

    std::thread ipc_thread_;
    std::thread lua_thread_;
    std::thread watchdog_thread_;
    std::thread audio_thread_;
};

} // namespace HyperHEN::Subsystems
