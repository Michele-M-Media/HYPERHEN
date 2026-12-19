#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#include "hyperhen_subsystems.hpp"
#include "hyperhen_config.hpp"
#include "hyperhen_zen_opt.hpp"

#include <fstream>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <dirent.h>
#include <unistd.h>

#if __has_include(<sce/audioout.h>) && __has_include(<sce/userservice.h>)
extern "C" {
#include <sce/audioout.h>
#include <sce/userservice.h>
}
#define HAS_PS5_AUDIO_SDK 1
#else
#define HAS_PS5_AUDIO_SDK 0
#endif

namespace hyperhen {

bool AudioSubsystem::Start() {
    if (running_.load()) return true;
    const auto& cfg = ConfigManager::Get();
    if (!cfg.audio_enabled || cfg.daemon_mode == 2) return true;

    volume_.store(cfg.audio_volume);

    if (cfg.audio_auto_mode) {
        if (cfg.auto_load_favorites) LoadPlaylistM3U(cfg.playlist_path);
        ScanUsbDrives();
    }

    running_.store(true);
    if (pthread_create(&thread_, nullptr, &AudioSubsystem::AudioThreadEntry, this) != 0) {
        running_.store(false);
        return false;
    }
    return true;
}

void AudioSubsystem::Stop() {
    if (!running_.load()) return;
    playing_.store(false);
    running_.store(false);
    pthread_join(thread_, nullptr);
}

int AudioSubsystem::ScanUsbDrives() {
    std::lock_guard<std::mutex> lock(list_mtx_);
    int found = 0;
    const char* subdirs[] = { "", "/music", "/Music", "/MP3" };

    for (int usb = 0; usb < 8; ++usb) {
        for (const char* sub : subdirs) {
            char dir_path[128];
            std::snprintf(dir_path, sizeof(dir_path), "/mnt/usb%d%s", usb, sub);
            DIR* d = opendir(dir_path);
            if (!d) continue;

            struct dirent* ent = nullptr;
            while ((ent = readdir(d)) != nullptr) {
                std::string name = ent->d_name;
                if (name.size() > 4 &&
                    (name.substr(name.size() - 4) == ".mp3" || name.substr(name.size() - 4) == ".MP3")) {
                    std::string full = std::string(dir_path) + "/" + name;
                    if (std::find(playlist_.begin(), playlist_.end(), full) == playlist_.end()) {
                        playlist_.push_back(full);
                        ++found;
                    }
                }
            }
            closedir(d);
        }
    }
    return found;
}

void AudioSubsystem::AddWebStreamUrl(const std::string& url) {
    if (url.empty()) return;
    std::lock_guard<std::mutex> lock(list_mtx_);
    playlist_.push_back(url);
    track_index_.store(playlist_.size() - 1);
    playing_.store(true);
}

void AudioSubsystem::Play()  { playing_.store(true); }
void AudioSubsystem::Pause() { playing_.store(false); }

void AudioSubsystem::NextTrack() {
    std::lock_guard<std::mutex> lock(list_mtx_);
    if (!playlist_.empty()) {
        track_index_.store((track_index_.load() + 1) % playlist_.size());
    }
}

void AudioSubsystem::SetVolume(float vol) {
    volume_.store(std::clamp(vol, 0.0f, 1.0f));
}

void AudioSubsystem::SetRoute(int route) {
    ConfigManager::Get().audio_route = std::clamp(route, 0, 2);
    reopen_port_.store(true);
}

void AudioSubsystem::SetQuality(int quality) {
    ConfigManager::Get().audio_quality = std::clamp(quality, 0, 2);
    reopen_port_.store(true);
}

void AudioSubsystem::SetEqPreset(int eq) {
    ConfigManager::Get().audio_eq = std::clamp(eq, 0, 3);
}

std::string AudioSubsystem::CurrentTrackName() const {
    std::lock_guard<std::mutex> lock(list_mtx_);
    if (playlist_.empty()) return "No tracks loaded (scan USB or favorites.m3u)";
    const auto& full = playlist_[track_index_.load() % playlist_.size()];
    if (full.rfind("http://", 0) == 0 || full.rfind("https://", 0) == 0) {
        return "[WebStream] " + full;
    }
    auto pos = full.find_last_of('/');
    return (pos == std::string::npos) ? full : full.substr(pos + 1);
}

void AudioSubsystem::LoadPlaylistM3U(const std::string& m3u_path) {
    std::lock_guard<std::mutex> lock(list_mtx_);
    playlist_.clear();
    std::ifstream file(m3u_path);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (!line.empty()) playlist_.push_back(line);
    }
}

void AudioSubsystem::ApplyDspEq(int16_t* pcm, size_t frames, float vol, int eq) {
    static float low_l = 0.0f, low_r = 0.0f;
    for (size_t i = 0; i < frames; ++i) {
        float l = static_cast<float>(pcm[i * 2]);
        float r = static_cast<float>(pcm[i * 2 + 1]);

        if (eq == 1) { // Bass Boost
            low_l = 0.85f * low_l + 0.15f * l;
            low_r = 0.85f * low_r + 0.15f * r;
            l += low_l * 0.45f;
            r += low_r * 0.45f;
        } else if (eq == 2) { // Vocal / Clear
            low_l = 0.85f * low_l + 0.15f * l;
            low_r = 0.85f * low_r + 0.15f * r;
            l = (l - low_l * 0.35f) * 1.15f;
            r = (r - low_r * 0.35f) * 1.15f;
        } else if (eq == 3) { // Night Mode (Dynamic Compression)
            l *= 0.65f;
            r *= 0.65f;
        }

        l = std::clamp(l * vol, -32767.0f, 32767.0f);
        r = std::clamp(r * vol, -32767.0f, 32767.0f);
        pcm[i * 2]     = static_cast<int16_t>(l);
        pcm[i * 2 + 1] = static_cast<int16_t>(r);
    }
}

void* AudioSubsystem::AudioThreadEntry(void* arg) {
    static_cast<AudioSubsystem*>(arg)->AudioLoop();
    return nullptr;
}

void AudioSubsystem::AudioLoop() {
    Zen2Optimizer::OptimizeCurrentThread(ZenThreadRole::BACKGROUND_DAEMON);

#if HAS_PS5_AUDIO_SDK
    sceAudioOutInit();
    auto open_port = []() -> int32_t {
        const auto& cfg = ConfigManager::Get();
        int port_type = SCE_AUDIO_OUT_PORT_TYPE_MAIN; // 0 = TV / HDMI
        if (cfg.audio_route == 1) port_type = SCE_AUDIO_OUT_PORT_TYPE_PERSONAL; // 1 = Headphones
        else if (cfg.audio_route == 2) port_type = SCE_AUDIO_OUT_PORT_TYPE_PADSPK; // 2 = DualSense Speaker

        return sceAudioOutOpen(SCE_USER_SERVICE_USER_ID_SYSTEM, port_type, 0, 256, 48000,
                               SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    };
    int32_t handle = open_port();
    if (handle < 0) {
        running_.store(false);
        return;
    }
#endif

    int16_t pcm_buf[256 * 2]{};
    while (running_.load()) {
#if HAS_PS5_AUDIO_SDK
        if (reopen_port_.exchange(false)) {
            sceAudioOutClose(handle);
            handle = open_port();
            if (handle < 0) { running_.store(false); return; }
        }
#endif
        if (!playing_.load() || ConfigManager::Get().daemon_mode != 0) {
            usleep(25000);
            continue;
        }

        std::string current_file;
        size_t active_idx = track_index_.load();
        {
            std::lock_guard<std::mutex> lock(list_mtx_);
            if (playlist_.empty()) {
                playing_.store(false);
                continue;
            }
            current_file = playlist_[active_idx % playlist_.size()];
        }

        drmp3 mp3;
        if (!drmp3_init_file(&mp3, current_file.c_str(), nullptr)) {
            NextTrack();
            usleep(50000);
            continue;
        }

        while (running_.load() && playing_.load() &&
               !reopen_port_.load() && track_index_.load() == active_idx) {
            drmp3_uint64 frames = drmp3_read_pcm_frames_s16(&mp3, 256, pcm_buf);
            if (frames == 0) {
                NextTrack();
                break;
            }

            ApplyDspEq(pcm_buf, static_cast<size_t>(frames),
                       volume_.load(), ConfigManager::Get().audio_eq);

#if HAS_PS5_AUDIO_SDK
            sceAudioOutOutput(handle, pcm_buf);
#else
            usleep(5000);
#endif
        }
        drmp3_uninit(&mp3);
    }

#if HAS_PS5_AUDIO_SDK
    sceAudioOutClose(handle);
#endif
}

} // namespace hyperhen
