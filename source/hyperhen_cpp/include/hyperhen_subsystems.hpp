#pragma once
#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <pthread.h>

namespace hyperhen {

class AudioSubsystem {
public:
    static AudioSubsystem& Instance() {
        static AudioSubsystem inst;
        return inst;
    }

    bool Start();
    void Stop();

    int ScanUsbDrives();
    void AddWebStreamUrl(const std::string& url);

    void Play();
    void Pause();
    void NextTrack();
    void SetVolume(float vol);
    void SetRoute(int route);     // 0=TV/HDMI, 1=Headphones, 2=DualSense Speaker
    void SetQuality(int quality); // 0=Eco (24kHz), 1=Standard (44.1kHz), 2=Hi-Fi (48kHz)
    void SetEqPreset(int eq);     // 0=Flat, 1=Bass Boost, 2=Vocal/Clear, 3=Night Mode

    bool IsPlaying() const { return playing_.load(); }
    std::string CurrentTrackName() const;

private:
    AudioSubsystem() = default;
    ~AudioSubsystem() { Stop(); }

    static void* AudioThreadEntry(void* arg);
    void AudioLoop();
    void LoadPlaylistM3U(const std::string& m3u_path);
    void ApplyDspEq(int16_t* pcm, size_t frames, float vol, int eq);

    pthread_t thread_{};
    std::atomic<bool> running_{false};
    std::atomic<bool> playing_{false};
    std::atomic<bool> reopen_port_{false};
    std::atomic<float> volume_{0.75f};
    std::atomic<size_t> track_index_{0};

    mutable std::mutex list_mtx_;
    std::vector<std::string> playlist_;
};

} // namespace hyperhen
