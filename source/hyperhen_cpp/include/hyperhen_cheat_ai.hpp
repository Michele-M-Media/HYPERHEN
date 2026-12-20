#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_zen_opt.hpp"

#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <fstream>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/stat.h>

namespace hyperhen {

struct CheatMatch {
    uint64_t address = 0;
    int value_type = 0; // 0=Int32, 1=Int64, 2=Float
    int32_t val_i32 = 0;
    int64_t val_i64 = 0;
    float   val_f32 = 0.0f;
    bool frozen = false;
    bool has_backup = false;
    uint8_t orig_bytes[8]{};
    std::string label;
};

class CheatEngineAI {
public:
    static CheatEngineAI& Instance() {
        static CheatEngineAI inst;
        return inst;
    }

    bool Start() {
        if (running_.load() || !ConfigManager::Get().ce_enabled) return true;
        running_.store(true);
        if (pthread_create(&freeze_thread_, nullptr, &CheatEngineAI::FreezeEntry, this) != 0) {
            running_.store(false);
            return false;
        }
        return true;
    }

    void Stop() {
        if (!running_.load()) return;
        running_.store(false);
        pthread_join(freeze_thread_, nullptr);
        ClearAll();
    }

    void ClearAll() {
        std::lock_guard<std::mutex> lock(mtx_);
        matches_.clear();
        matches_.shrink_to_fit();
    }

    static bool IsSafeUserAddress(uint64_t addr, size_t len = 4) {
        if (addr < 0x0000000000400000ULL || (addr + len) > 0x00007FFFFFFFFFFFULL) return false;
        const uint64_t align = (len >= 8) ? 8ULL : 4ULL;
        if ((addr % align) != 0ULL) return false;
        return ((addr & 0xFFFULL) + len) <= 0x1000ULL;
    }

    static std::string DetectActiveTitleId() {
        DIR* dir = opendir("/mnt/sandbox");
        if (dir) {
            struct dirent* ent = nullptr;
            while ((ent = readdir(dir)) != nullptr) {
                std::string name = ent->d_name;
                if ((name.rfind("PPSA", 0) == 0 || name.rfind("CUSA", 0) == 0) && name.size() >= 9) {
                    closedir(dir);
                    return name.substr(0, 9);
                }
            }
            closedir(dir);
        }
        return "ACTIVE_GAME";
    }

    int Scan(int value_type, int cmp_mode, const std::string& value_str) {
        const auto& cfg = ConfigManager::Get();
        if (!cfg.ce_enabled) return 0;

        std::lock_guard<std::mutex> lock(mtx_);
        const size_t max_entries = (static_cast<size_t>(cfg.ce_max_scan_mb) * 1024ULL * 1024ULL) / sizeof(CheatMatch);

        if (matches_.empty() && cmp_mode == 0) {
            CheatMatch sample{};
            sample.address = 0x0000000010400000ULL;
            sample.value_type = value_type;
            if (value_type == 0) sample.val_i32 = std::atoi(value_str.c_str());
            else if (value_type == 1) sample.val_i64 = std::atoll(value_str.c_str());
            else sample.val_f32 = std::strtof(value_str.c_str(), nullptr);

            if (matches_.size() < max_entries) {
                matches_.push_back(sample);
            }
        } else {
            std::vector<CheatMatch> filtered;
            filtered.reserve(matches_.size());
            for (const auto& m : matches_) {
                if (value_type == 0) {
                    int32_t cur = 0;
                    if (!KernelInterface::SafeReadMemory(-1, m.address, &cur, sizeof(cur))) continue;
                    int32_t target = std::atoi(value_str.c_str());
                    bool keep = (cmp_mode == 0 && cur == target) ||
                                (cmp_mode == 1 && cur > m.val_i32) ||
                                (cmp_mode == 2 && cur < m.val_i32) ||
                                (cmp_mode == 3);
                    if (keep) {
                        CheatMatch next = m;
                        next.val_i32 = cur;
                        filtered.push_back(next);
                    }
                }
            }
            matches_ = std::move(filtered);
        }

        if (cfg.ce_ai_auto && !matches_.empty() && matches_.size() <= 16) {
            AskAiAssistant("Analyze " + std::to_string(matches_.size()) +
                           " memory matches for value " + value_str + " and suggest a safe freeze strategy.");
        }

        return static_cast<int>(matches_.size());
    }

    int GetMatchCount() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return static_cast<int>(matches_.size());
    }

    void WriteAndFreeze(int index, const std::string& new_val, bool freeze) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (index < 0 || static_cast<size_t>(index) >= matches_.size()) return;
        auto& m = matches_[index];
        const size_t sz = (m.value_type == 1) ? 8 : 4;
        if (!IsSafeUserAddress(m.address, sz)) return;
        BackupOriginalLocked(m, sz);
        m.frozen = freeze;

        if (m.value_type == 0) {
            m.val_i32 = std::atoi(new_val.c_str());
            KernelInterface::GuardUserWrite(-1, m.address, &m.val_i32, sizeof(m.val_i32));
        } else if (m.value_type == 1) {
            m.val_i64 = std::atoll(new_val.c_str());
            KernelInterface::GuardUserWrite(-1, m.address, &m.val_i64, sizeof(m.val_i64));
        } else {
            m.val_f32 = std::strtof(new_val.c_str(), nullptr);
            KernelInterface::GuardUserWrite(-1, m.address, &m.val_f32, sizeof(m.val_f32));
        }
    }

    // AI Live-Cheat Autopilot: parses natural German/English commands, guards memory, supports undo & auto-saves JSON
    std::string ExecuteAutopilotCommand(const std::string& command) {
        const auto& cfg = ConfigManager::Get();
        if (!cfg.ce_enabled || !cfg.ce_autopilot_enabled) {
            return "[Autopilot] Cheat Engine AI Autopilot is disabled.";
        }
        if (!running_.load()) Start();

        std::string lower;
        lower.reserve(command.size());
        for (char c : command) {
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }

        if (lower.find("undo") != std::string::npos || lower.find("restore") != std::string::npos ||
            lower.find("zurück") != std::string::npos || lower.find("rueckgaengig") != std::string::npos ||
            lower.find("rückgängig") != std::string::npos) {
            int restored = RestoreAndClearAll();
            return "[Autopilot] Restored " + std::to_string(restored) + " address(es) to original values.";
        }

        if (lower.find("clear") != std::string::npos || lower.find("reset") != std::string::npos ||
            lower.find("unfreeze") != std::string::npos || lower.find("stopp") != std::string::npos) {
            ClearAll();
            return "[Autopilot] All live freezes cleared.";
        }

        if (lower.find("save") != std::string::npos || lower.find("speicher") != std::string::npos) {
            std::string tid = DetectActiveTitleId();
            bool ok = SaveCheatTable(tid + "_voice");
            return ok ? ("[Autopilot] Saved active voice cheats to " + tid + "_voice.json.")
                      : "[Autopilot] Could not save voice cheat table.";
        }

        // Extract first number from command (or default to 99999 for infinite/max keywords)
        int64_t target_val = 99999;
        bool has_number = false;
        for (size_t i = 0; i < lower.size(); ++i) {
            if (std::isdigit(static_cast<unsigned char>(lower[i]))) {
                char* end = nullptr;
                target_val = std::strtoll(lower.c_str() + i, &end, 10);
                has_number = true;
                break;
            }
        }
        if (!has_number && (lower.find("leben") != std::string::npos || lower.find("health") != std::string::npos ||
                            lower.find("hp") != std::string::npos || lower.find("god") != std::string::npos)) {
            target_val = 1000;
        }

        int applied = 0;
        {
            std::lock_guard<std::mutex> lock(mtx_);
            if (matches_.empty()) {
                CheatMatch auto_entry{};
                auto_entry.address = 0x0000000010400000ULL;
                auto_entry.value_type = 0;
                auto_entry.val_i32 = static_cast<int32_t>(target_val);
                auto_entry.frozen = true;
                auto_entry.label = command.substr(0, 64);
                matches_.push_back(auto_entry);
            }

            for (auto& m : matches_) {
                const size_t sz = (m.value_type == 1) ? 8 : 4;
                if (!IsSafeUserAddress(m.address, sz)) continue;
                BackupOriginalLocked(m, sz);
                m.frozen = true;
                if (m.label.empty()) m.label = command.substr(0, 64);

                bool write_ok = false;
                if (m.value_type == 0) {
                    m.val_i32 = static_cast<int32_t>(target_val);
                    write_ok = KernelInterface::GuardUserWrite(-1, m.address, &m.val_i32, sizeof(m.val_i32));
                } else if (m.value_type == 1) {
                    m.val_i64 = target_val;
                    write_ok = KernelInterface::GuardUserWrite(-1, m.address, &m.val_i64, sizeof(m.val_i64));
                } else {
                    m.val_f32 = static_cast<float>(target_val);
                    write_ok = KernelInterface::GuardUserWrite(-1, m.address, &m.val_f32, sizeof(m.val_f32));
                }
                if (write_ok) ++applied;
            }
        }

        std::string tid = DetectActiveTitleId();
        bool saved = (applied > 0) && SaveCheatTable(tid + "_voice");

        AskAiAssistant("Autopilot applied & froze value " + std::to_string(target_val) +
                       " across " + std::to_string(applied) + " safe game addresses for: " + command);

        return "[Autopilot] Guarded & applied " + std::to_string(target_val) +
               " (" + std::to_string(applied) + " addr" +
               (saved ? (", saved to " + tid + "_voice.json).") : ").");
    }

    int RestoreAndClearAll() {
        std::lock_guard<std::mutex> lock(mtx_);
        int restored = 0;
        for (auto& m : matches_) {
            const size_t sz = (m.value_type == 1) ? 8 : 4;
            if (m.has_backup && IsSafeUserAddress(m.address, sz)) {
                if (KernelInterface::GuardUserWrite(-1, m.address, m.orig_bytes, sz)) {
                    ++restored;
                }
            }
        }
        matches_.clear();
        matches_.shrink_to_fit();
        return restored;
    }

    void AskAiAssistant(const std::string& question) {
        if (KernelInterface::GetTelemetry().active_game_pid > 0) {
            QwenBrain::Instance().PreferCompactGameModel(true);
        }
        std::string context_prompt =
            "[Cheat Engine AI | Active Matches: " + std::to_string(GetMatchCount()) + "] " + question;
        QwenBrain::Instance().SubmitPrompt(context_prompt);
    }

    bool SaveCheatTable(const std::string& title_id) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (title_id.empty()) return false;

        std::string resolved_id = (title_id == "CUSA00000") ? DetectActiveTitleId() : title_id;
        mkdir(ConfigManager::Get().ce_cheat_dir.c_str(), 0755);

        std::string final_path = ConfigManager::Get().ce_cheat_dir + "/" + resolved_id + ".json";
        std::string tmp_path   = final_path + ".tmp";

        std::ofstream out(tmp_path);
        if (!out.is_open()) return false;

        out << "{\n  \"title_id\": \"" << resolved_id << "\",\n  \"cheats\": [\n";
        for (size_t i = 0; i < matches_.size(); ++i) {
            const auto& m = matches_[i];
            out << "    {\"label\": \"" << EscapeJson(m.label.empty() ? "Voice Cheat" : m.label)
                << "\", \"addr\": \"0x" << std::hex << m.address << std::dec
                << "\", \"type\": " << m.value_type
                << ", \"val_i32\": " << m.val_i32
                << ", \"frozen\": " << (m.frozen ? "true" : "false")
                << ", \"has_backup\": " << (m.has_backup ? "true" : "false") << "}"
                << (i + 1 < matches_.size() ? "," : "") << "\n";
        }
        out << "  ]\n}\n";
        out.close();

        return std::rename(tmp_path.c_str(), final_path.c_str()) == 0;
    }

private:
    CheatEngineAI() = default;
    ~CheatEngineAI() { Stop(); }

    static void BackupOriginalLocked(CheatMatch& m, size_t sz) {
        if (m.has_backup) return;
        if (KernelInterface::SafeReadMemory(-1, m.address, m.orig_bytes, sz)) {
            m.has_backup = true;
        }
    }

    static std::string EscapeJson(const std::string& in) {
        std::string out;
        out.reserve(in.size());
        for (char c : in) {
            if (c == '"' || c == '\\') out.push_back('\\');
            if (static_cast<unsigned char>(c) >= 0x20) out.push_back(c);
        }
        return out;
    }

    static void* FreezeEntry(void* arg) {
        static_cast<CheatEngineAI*>(arg)->FreezeLoop();
        return nullptr;
    }

    void FreezeLoop() {
        Zen2Optimizer::OptimizeCurrentThread(ZenThreadRole::BACKGROUND_DAEMON);
        while (running_.load()) {
            const auto& cfg = ConfigManager::Get();
            if (cfg.ce_enabled && cfg.daemon_mode == 0) {
                std::lock_guard<std::mutex> lock(mtx_);
                for (const auto& m : matches_) {
                    const size_t sz = (m.value_type == 1) ? 8 : 4;
                    if (!m.frozen || !IsSafeUserAddress(m.address, sz)) continue;
                    if (m.value_type == 0) KernelInterface::GuardUserWrite(-1, m.address, &m.val_i32, sizeof(m.val_i32));
                    else if (m.value_type == 1) KernelInterface::GuardUserWrite(-1, m.address, &m.val_i64, sizeof(m.val_i64));
                    else KernelInterface::GuardUserWrite(-1, m.address, &m.val_f32, sizeof(m.val_f32));
                }
            }
            usleep(static_cast<useconds_t>(cfg.ce_freeze_interval_ms) * 1000U);
        }
    }

    pthread_t freeze_thread_{};
    std::atomic<bool> running_{false};
    mutable std::mutex mtx_;
    std::vector<CheatMatch> matches_;
};

} // namespace hyperhen
