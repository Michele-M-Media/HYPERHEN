#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#include "hyperhen_subsystems_v095.hpp"

#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <pthread.h>
#include <pthread_np.h>

#if __has_include(<ps5/libkernel.h>)
    #include <ps5/libkernel.h>
    #define HAS_PS5_SDK 1
#else
    #define HAS_PS5_SDK 0
#endif

#if HAS_PS5_SDK && __has_include(<audioout.h>)
    #include <audioout.h>
    #include <pad.h>
    #include <user_service.h>
    #define HAS_PS5_MEDIA_LIBS 1
#else
    #define HAS_PS5_MEDIA_LIBS 0
#endif

namespace HyperHEN::Subsystems {

namespace {
uint64_t NowEpochSec() {
    using namespace std::chrono;
    return duration_cast<seconds>(steady_clock::now().time_since_epoch()).count();
}
} // namespace

DaemonController& DaemonController::Instance() {
    static DaemonController inst;
    return inst;
}

DaemonController::~DaemonController() {
    Stop();
}

void DaemonController::PinDaemonCores0xF0() {
    // Pin Ring-3 Daemon to Zen 2 Cores 4-7 (bitmask 0xF0 = 0b11110000)
    cpuset_t mask;
    CPU_ZERO(&mask);
    for (int core = 4; core <= 7; ++core) {
        CPU_SET(core, &mask);
    }
    pthread_setaffinity_np(pthread_self(), sizeof(mask), &mask);
}

bool DaemonController::AcquirePidLock() {
    mkdir("/system_tmp/onionhen", 0777);
    mkdir("/system_tmp/onionhen/ipc", 0777);

    std::ifstream in(IPC::DAEMON_PID_PATH);
    if (in.is_open()) {
        pid_t old_pid = 0;
        in >> old_pid;
        in.close();
        if (old_pid > 0 && old_pid != getpid() && kill(old_pid, 0) == 0) {
            return false; // Active daemon instance already running
        }
    }

    std::ofstream out(IPC::DAEMON_PID_PATH, std::ios::trunc);
    if (!out.is_open()) return false;
    out << getpid() << "\n";
    return true;
}

void DaemonController::ReleasePidLock() {
    unlink(IPC::DAEMON_PID_PATH);
}

bool DaemonController::Start() {
    if (running_.load()) return true;
    if (!AcquirePidLock()) return false;

    {
        std::lock_guard<std::mutex> lock(cfg_mtx_);
        cfg_ = Config::LoadOrCreateConfig();
    }

    PinDaemonCores0xF0();
    LoadFavoritesM3U();

    running_.store(true);
    ipc_thread_      = std::thread(&DaemonController::IpcServerLoop, this);
    lua_thread_      = std::thread(&DaemonController::LuaSandboxLoop, this);
    watchdog_thread_ = std::thread(&DaemonController::WatchdogLoop, this);

    return true;
}

void DaemonController::Stop() {
    if (!running_.exchange(false)) return;

    // Emergency resume any paused game before shutting down daemon
    ForceResumeActiveGame();
    StopMp3();
    UnloadQwenNow();

    if (ipc_sock_fd_ >= 0) {
        shutdown(ipc_sock_fd_, SHUT_RDWR);
        close(ipc_sock_fd_);
        ipc_sock_fd_ = -1;
    }
    unlink(IPC::IPC_SOCKET_PATH);

    if (lua_sock_fd_ >= 0) {
        shutdown(lua_sock_fd_, SHUT_RDWR);
        close(lua_sock_fd_);
        lua_sock_fd_ = -1;
    }

    if (ipc_thread_.joinable()) ipc_thread_.join();
    if (lua_thread_.joinable()) lua_thread_.join();
    if (watchdog_thread_.joinable()) watchdog_thread_.join();
    if (audio_thread_.joinable()) audio_thread_.join();

    ReleasePidLock();
}

uint32_t DaemonController::QueryFreeRamMB() const {
    uint32_t free_pages = 0;
    size_t len = sizeof(free_pages);
    int page_size = 16384; // PS5 default 16KB page
    size_t plen = sizeof(page_size);

    sysctlbyname("hw.pagesize", &page_size, &plen, nullptr, 0);
    if (sysctlbyname("vm.stats.vm.v_free_count", &free_pages, &len, nullptr, 0) == 0) {
        uint64_t bytes = static_cast<uint64_t>(free_pages) * static_cast<uint64_t>(page_size);
        return static_cast<uint32_t>(bytes / (1024ULL * 1024ULL));
    }
    return 4096; // Safe fallback
}

float DaemonController::QueryCpuTempC() const {
#if HAS_PS5_SDK
    int temp_c = 55;
    if (sceKernelGetCpuTemperature(&temp_c) == 0) {
        return static_cast<float>(temp_c);
    }
#endif
    return 54.0f;
}

int DaemonController::ScanActiveGameProcess(std::string& out_title_id) const {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t size = 0;
    if (sysctl(mib, 4, nullptr, &size, nullptr, 0) < 0 || size == 0) {
        out_title_id = "NONE";
        return -1;
    }

    std::vector<uint8_t> buf(size);
    if (sysctl(mib, 4, buf.data(), &size, nullptr, 0) < 0) {
        out_title_id = "NONE";
        return -1;
    }

    size_t offset = 0;
    while (offset + sizeof(struct kinfo_proc) <= size) {
        const auto* kp = reinterpret_cast<const struct kinfo_proc*>(buf.data() + offset);
        if (kp->ki_structsize <= 0) break;

        std::string comm(kp->ki_comm);
        if (comm.rfind("PPSA", 0) == 0 || comm.rfind("CUSA", 0) == 0) {
            out_title_id = comm;
            return kp->ki_pid;
        }
        offset += static_cast<size_t>(kp->ki_structsize);
    }

    out_title_id = "NONE";
    return -1;
}

bool DaemonController::SetAutoPauseEnabled(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(cfg_mtx_);
        cfg_.auto_pause_on_overlay = enabled;
    }
    if (!enabled) {
        ForceResumeActiveGame();
    }
    return true;
}

bool DaemonController::ForceResumeActiveGame() {
    std::lock_guard<std::mutex> lock(proc_mtx_);
    if (tracked_game_pid_ > 0 && tracked_game_paused_) {
        kill(tracked_game_pid_, SIGCONT);
        tracked_game_paused_ = false;
        return true;
    }
    return false;
}

IPC::TelemetrySnapshot DaemonController::GetTelemetrySnapshot() {
    IPC::TelemetrySnapshot snap{};
    snap.cpu_temp_c   = QueryCpuTempC();
    snap.soc_power_w  = 85.0f + (snap.cpu_temp_c - 50.0f) * 2.1f;
    snap.free_ram_mb  = QueryFreeRamMB();
    snap.total_ram_mb = 16384;

    Config::AppConfig c = GetConfigCopy();
    snap.thermal_throttled = (snap.cpu_temp_c >= static_cast<float>(c.thermal_throttle_c)) ? 1 : 0;

    std::string tid;
    int pid = ScanActiveGameProcess(tid);
    {
        std::lock_guard<std::mutex> lock(proc_mtx_);
        tracked_game_pid_ = pid;
        tracked_title_id_ = tid;
        snap.game_active  = (pid > 0) ? 1 : 0;
        snap.game_paused  = tracked_game_paused_ ? 1 : 0;
        std::snprintf(snap.active_title_id, sizeof(snap.active_title_id), "%s", tid.c_str());
    }

    for (int i = 0; i < 4; ++i) snap.core_load[i] = snap.game_active ? (snap.game_paused ? 2 : 78) : 12;
    for (int i = 4; i < 8; ++i) snap.core_load[i] = qwen_loaded_.load() ? 85 : 18;
    for (int i = 0; i < 8; ++i) snap.gddr6_activity[i] = snap.game_active ? 72 : 20;

    snap.qwen_loaded          = qwen_loaded_.load() ? 1 : 0;
    snap.qwen_active_billions = qwen_billions_.load();
    return snap;
}

void DaemonController::UpdateHardwareLedForState(bool throttled, bool game_paused, bool qwen_busy) {
    Config::AppConfig c = GetConfigCopy();
    uint8_t r = c.led_r, g = c.led_g, b = c.led_b;

    if (c.status_sync) {
        if (throttled) {
            r = 255; g = 40; b = 0;     // Thermal Warning Red-Orange
        } else if (qwen_busy) {
            r = 180; g = 0; b = 255;    // AI Inference Purple
        } else if (game_paused) {
            r = 255; g = 200; b = 0;    // Auto-Pause Amber
        }
    }

#if HAS_PS5_MEDIA_LIBS
    SceUserServiceUserId user_id = 0;
    if (sceUserServiceGetInitialUser(&user_id) == 0) {
        int pad_handle = scePadGetHandle(user_id, 0, 0);
        if (pad_handle >= 0) {
            ScePadLightBarParam param{ r, g, b, 0 };
            scePadSetLightBar(pad_handle, &param);
        }
    }
#else
    (void)r; (void)g; (void)b;
#endif
}

void DaemonController::WatchdogLoop() {
    PinDaemonCores0xF0();
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (!running_.load()) break;

        Config::AppConfig c = GetConfigCopy();
        const uint32_t free_ram = QueryFreeRamMB();
        const float temp_c = QueryCpuTempC();

        // 1. Live sysctl RAM Guard (< 2000 MB free -> immediate AI unload)
        if (free_ram < static_cast<uint32_t>(c.min_free_ram_mb) && qwen_loaded_.load()) {
            UnloadQwenNow();
        }

        // 2. Idle Auto-Unload (60s default)
        if (qwen_loaded_.load()) {
            const uint64_t idle_sec = NowEpochSec() - last_qwen_use_sec_.load();
            if (idle_sec >= static_cast<uint64_t>(c.qwen_idle_unload_sec)) {
                UnloadQwenNow();
            }
        }

        // 3. Thermal Guard (75C Throttle / 82C Emergency Shutdown of AI)
        if (temp_c >= static_cast<float>(c.thermal_emergency_c) && qwen_loaded_.load()) {
            UnloadQwenNow();
        }

        // 4. Process Monitor & Status LED Sync
        std::string tid;
        int pid = ScanActiveGameProcess(tid);
        bool is_paused = false;
        {
            std::lock_guard<std::mutex> lock(proc_mtx_);
            if (pid <= 0) {
                tracked_game_pid_ = -1;
                tracked_game_paused_ = false;
                tracked_title_id_ = "NONE";
            } else {
                tracked_game_pid_ = pid;
                tracked_title_id_ = tid;
                is_paused = tracked_game_paused_;
            }
        }

        UpdateHardwareLedForState(temp_c >= static_cast<float>(c.thermal_throttle_c), is_paused, qwen_loaded_.load());
    }
}

void DaemonController::IpcServerLoop() {
    PinDaemonCores0xF0();
    unlink(IPC::IPC_SOCKET_PATH);

    ipc_sock_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
    if (ipc_sock_fd_ < 0) return;

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", IPC::IPC_SOCKET_PATH);

    if (bind(ipc_sock_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(ipc_sock_fd_);
        ipc_sock_fd_ = -1;
        return;
    }
    chmod(IPC::IPC_SOCKET_PATH, 0777);
    listen(ipc_sock_fd_, 8);

    while (running_.load()) {
        int client = accept(ipc_sock_fd_, nullptr, nullptr);
        if (client < 0) continue;

        IPC::PacketHeader hdr{};
        if (recv(client, &hdr, sizeof(hdr), MSG_WAITALL) == sizeof(hdr) && IPC::ValidateHeader(hdr)) {
            std::vector<char> payload(hdr.payload_len + 1, 0);
            if (hdr.payload_len > 0) {
                recv(client, payload.data(), hdr.payload_len, MSG_WAITALL);
            }

            const auto op = static_cast<IPC::Opcode>(hdr.opcode);
            IPC::PacketHeader resp{ IPC::IPC_MAGIC, IPC::IPC_VERSION, 1, hdr.opcode, 0 };
            std::string resp_data;

            switch (op) {
                case IPC::Opcode::DAEMON_PING:
                    resp_data = "PONG_V095";
                    break;
                case IPC::Opcode::TELEMETRY_GET_SNAPSHOT: {
                    auto snap = GetTelemetrySnapshot();
                    resp_data.assign(reinterpret_cast<const char*>(&snap), sizeof(snap));
                    break;
                }
                case IPC::Opcode::GAME_AUTOPAUSE_TOGGLE: {
                    std::lock_guard<std::mutex> lock(proc_mtx_);
                    if (tracked_game_pid_ > 0) {
                        if (!tracked_game_paused_) {
                            kill(tracked_game_pid_, SIGSTOP);
                            tracked_game_paused_ = true;
                        } else {
                            kill(tracked_game_pid_, SIGCONT);
                            tracked_game_paused_ = false;
                        }
                    }
                    resp_data = tracked_game_paused_ ? "PAUSED" : "RUNNING";
                    break;
                }
                case IPC::Opcode::GAME_FORCE_RESUME:
                    ForceResumeActiveGame();
                    resp_data = "RESUMED";
                    break;
                case IPC::Opcode::QWEN_CLI_QUERY:
                    resp_data = RunQwenQuery(std::string(payload.data(), hdr.payload_len));
                    break;
                case IPC::Opcode::QWEN_UNLOAD_NOW:
                    UnloadQwenNow();
                    resp_data = "UNLOADED";
                    break;
                case IPC::Opcode::MP3_PLAY_FILE:
                    PlayMp3(std::string(payload.data(), hdr.payload_len));
                    resp_data = "PLAYING";
                    break;
                case IPC::Opcode::MP3_PAUSE_RESUME:
                    TogglePauseMp3();
                    resp_data = "TOGGLED";
                    break;
                case IPC::Opcode::MP3_STOP:
                    StopMp3();
                    resp_data = "STOPPED";
                    break;
                case IPC::Opcode::MP3_NEXT_FAVORITE:
                    NextFavoriteMp3();
                    resp_data = "NEXT";
                    break;
                case IPC::Opcode::AUDIO_SET_ROUTE:
                    SetAudioRoute(Config::SafeStoi(payload.data(), 1));
                    resp_data = "ROUTE_OK";
                    break;
                case IPC::Opcode::AUDIO_SET_VOLUME:
                    SetMp3Volume(Config::SafeStoi(payload.data(), 75));
                    resp_data = "VOL_OK";
                    break;
                case IPC::Opcode::LED_SET_RGB:
                    if (hdr.payload_len >= 3) {
                        SetLedRgb(static_cast<uint8_t>(payload[0]),
                                  static_cast<uint8_t>(payload[1]),
                                  static_cast<uint8_t>(payload[2]));
                    }
                    resp_data = "LED_OK";
                    break;
                default:
                    resp.flags = 2;
                    resp_data = "UNSUPPORTED_OPCODE";
                    break;
            }

            resp.payload_len = static_cast<uint32_t>(resp_data.size());
            send(client, &resp, sizeof(resp), 0);
            if (!resp_data.empty()) {
                send(client, resp_data.data(), resp_data.size(), 0);
            }
        }
        close(client);
    }
}

void DaemonController::LuaSandboxLoop() {
    PinDaemonCores0xF0();
    Config::AppConfig c = GetConfigCopy();
    if (!c.lua_sandbox_enabled) return;

    lua_sock_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (lua_sock_fd_ < 0) return;

    int opt = 1;
    setsockopt(lua_sock_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // Localhost only by default for safety
    addr.sin_port = htons(c.lua_port);

    if (bind(lua_sock_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(lua_sock_fd_);
        lua_sock_fd_ = -1;
        return;
    }
    listen(lua_sock_fd_, 4);

    while (running_.load()) {
        int client = accept(lua_sock_fd_, nullptr, nullptr);
        if (client < 0) continue;
        char buf[1024]{};
        ssize_t n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n > 0) {
            std::string ack = "[HyperHEN Lua Sandbox 9026] Received " + std::to_string(n) + " bytes\n";
            send(client, ack.c_str(), ack.size(), 0);
        }
        close(client);
    }
}

void DaemonController::LoadFavoritesM3U() {
    std::lock_guard<std::mutex> lock(audio_mtx_);
    favorites_list_.clear();
    std::ifstream in(Config::M3U_PATH);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        line = Config::Trim(line);
        if (line.empty() || line[0] == '#') continue;
        favorites_list_.push_back(line);
    }
}

bool DaemonController::PlayMp3(const std::string& path) {
    StopMp3();
    {
        std::lock_guard<std::mutex> lock(audio_mtx_);
        current_mp3_path_ = path;
    }
    mp3_stop_req_.store(false);
    mp3_paused_.store(false);
    mp3_playing_.store(true);
    audio_thread_ = std::thread(&DaemonController::AudioPlaybackLoop, this);
    return true;
}

void DaemonController::TogglePauseMp3() {
    if (mp3_playing_.load()) {
        mp3_paused_.store(!mp3_paused_.load());
    }
}

void DaemonController::StopMp3() {
    mp3_stop_req_.store(true);
    if (audio_thread_.joinable()) {
        audio_thread_.join();
    }
    mp3_playing_.store(false);
    mp3_paused_.store(false);
}

bool DaemonController::NextFavoriteMp3() {
    std::string next_path;
    {
        std::lock_guard<std::mutex> lock(audio_mtx_);
        if (favorites_list_.empty()) return false;
        favorite_idx_ = (favorite_idx_ + 1) % favorites_list_.size();
        next_path = favorites_list_[favorite_idx_];
    }
    return PlayMp3(next_path);
}

void DaemonController::SetAudioRoute(int route) {
    std::lock_guard<std::mutex> lock(cfg_mtx_);
    cfg_.audio_route = std::clamp(route, 0, 2);
}

void DaemonController::SetMp3Volume(int vol_0_100) {
    std::lock_guard<std::mutex> lock(cfg_mtx_);
    cfg_.mp3_volume = std::clamp(vol_0_100, 0, 100);
}

void DaemonController::AudioPlaybackLoop() {
    PinDaemonCores0xF0();
    std::string path;
    {
        std::lock_guard<std::mutex> lock(audio_mtx_);
        path = current_mp3_path_;
    }

    drmp3 mp3{};
    if (!drmp3_init_file(&mp3, path.c_str(), nullptr)) {
        mp3_playing_.store(false);
        return;
    }

#if HAS_PS5_MEDIA_LIBS
    SceUserServiceUserId user_id = 0;
    sceUserServiceGetInitialUser(&user_id);
    int main_port = sceAudioOutOpen(user_id, SCE_AUDIO_OUT_PORT_TYPE_MAIN, 0, 1024, 48000, SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    int pad_port  = sceAudioOutOpen(user_id, SCE_AUDIO_OUT_PORT_TYPE_PADSPK, 0, 1024, 48000, SCE_AUDIO_OUT_PARAM_FORMAT_S16_MONO);
#endif

    std::vector<drmp3_int16> pcm_stereo(1024 * 2);
    std::vector<int16_t> pcm_mono(1024);

    while (!mp3_stop_req_.load()) {
        if (mp3_paused_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
            continue;
        }

        drmp3_uint64 frames = drmp3_read_pcm_frames_s16(&mp3, 1024, pcm_stereo.data());
        if (frames == 0) break;

        Config::AppConfig c = GetConfigCopy();
        const float gain = static_cast<float>(c.mp3_volume) / 100.0f;

        for (drmp3_uint64 i = 0; i < frames; ++i) {
            int32_t l = static_cast<int32_t>(pcm_stereo[i * 2] * gain);
            int32_t r = static_cast<int32_t>(pcm_stereo[i * 2 + 1] * gain);
            pcm_stereo[i * 2]     = static_cast<int16_t>(std::clamp(l, -32768, 32767));
            pcm_stereo[i * 2 + 1] = static_cast<int16_t>(std::clamp(r, -32768, 32767));
            pcm_mono[i]           = static_cast<int16_t>((l + r) / 2);
        }

#if HAS_PS5_MEDIA_LIBS
        if ((c.audio_route == 0 || c.audio_route == 2) && main_port >= 0) {
            sceAudioOutOutput(main_port, pcm_stereo.data());
        }
        if ((c.audio_route == 1 || c.audio_route == 2) && pad_port >= 0) {
            sceAudioOutOutput(pad_port, pcm_mono.data());
        }
#else
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
#endif
    }

#if HAS_PS5_MEDIA_LIBS
    if (main_port >= 0) sceAudioOutClose(main_port);
    if (pad_port >= 0) sceAudioOutClose(pad_port);
#endif
    drmp3_uninit(&mp3);
    mp3_playing_.store(false);
}

void DaemonController::SetLedRgb(uint8_t r, uint8_t g, uint8_t b) {
    {
        std::lock_guard<std::mutex> lock(cfg_mtx_);
        cfg_.led_r = r;
        cfg_.led_g = g;
        cfg_.led_b = b;
    }
    UpdateHardwareLedForState(false, false, qwen_loaded_.load());
}

void DaemonController::SetLedStatusSync(bool sync) {
    std::lock_guard<std::mutex> lock(cfg_mtx_);
    cfg_.status_sync = sync;
}

std::string DaemonController::RunQwenQuery(const std::string& prompt) {
    Config::AppConfig c = GetConfigCopy();
    std::string tid;
    const bool game_active = (ScanActiveGameProcess(tid) > 0);
    const uint32_t free_ram = QueryFreeRamMB();
    const float temp_c = QueryCpuTempC();

    AI::ExecutionPlan plan = AI::BuildExecutionPlan(c, game_active, free_ram, temp_c);
    if (!plan.allowed) {
        return "[Qwen Guard Blocked] " + plan.deny_reason;
    }

    qwen_loaded_.store(true);
    qwen_billions_.store(plan.active_billions);
    last_qwen_use_sec_.store(NowEpochSec());

    // Hook point for llama.cpp / ggml inference backend using `plan`
    return "[Qwen " + std::to_string(plan.active_billions) + "B | ctx=" +
           std::to_string(plan.n_ctx) + " | gpu=" + std::to_string(plan.gpu_layers) +
           "] Ready for prompt: " + prompt;
}

void DaemonController::UnloadQwenNow() {
    qwen_loaded_.store(false);
    qwen_billions_.store(0);
}

Config::AppConfig DaemonController::GetConfigCopy() {
    std::lock_guard<std::mutex> lock(cfg_mtx_);
    return cfg_;
}

void DaemonController::UpdateConfig(const Config::AppConfig& new_cfg) {
    {
        std::lock_guard<std::mutex> lock(cfg_mtx_);
        cfg_ = new_cfg;
    }
    Config::SaveDefaultConfig(new_cfg);
}

} // namespace HyperHEN::Subsystems
