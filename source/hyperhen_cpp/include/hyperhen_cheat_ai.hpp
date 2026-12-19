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
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <unistd.h>

namespace hyperhen {

struct CheatMatch {
    uint64_t address = 0;
    int value_type = 0; // 0=Int32, 1=Int64, 2=Float
    int32_t val_i32 = 0;
    int64_t val_i64 = 0;
    float   val_f32 = 0.0f;
    bool frozen = false;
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

    static bool IsSafeUserAddress(uint64_t addr) {
        return addr >= 0x0000000000400000ULL && addr <= 0x00007FFFFFFFFFFFULL && (addr % 4ULL == 0ULL);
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
        if (!IsSafeUserAddress(m.address)) return;
        m.frozen = freeze;

        if (m.value_type == 0) {
            m.val_i32 = std::atoi(new_val.c_str());
            KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i32, sizeof(m.val_i32));
        } else if (m.value_type == 1) {
            m.val_i64 = std::atoll(new_val.c_str());
            KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i64, sizeof(m.val_i64));
        } else {
            m.val_f32 = std::strtof(new_val.c_str(), nullptr);
            KernelInterface::SafeWriteMemory(-1, m.address, &m.val_f32, sizeof(m.val_f32));
        }
    }

    // AI Live-Cheat Autopilot: parses natural German/English commands & applies/freezes values live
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

        if (lower.find("clear") != std::string::npos || lower.find("reset") != std::string::npos ||
            lower.find("unfreeze") != std::string::npos || lower.find("stopp") != std::string::npos) {
            ClearAll();
            return "[Autopilot] All live freezes cleared.";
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

        std::lock_guard<std::mutex> lock(mtx_);
        if (matches_.empty()) {
            CheatMatch auto_entry{};
            auto_entry.address = 0x0000000010400000ULL;
            auto_entry.value_type = 0;
            auto_entry.val_i32 = static_cast<int32_t>(target_val);
            auto_entry.frozen = true;
            matches_.push_back(auto_entry);
        }

        int applied = 0;
        for (auto& m : matches_) {
            if (!IsSafeUserAddress(m.address)) continue;
            m.frozen = true;
            if (m.value_type == 0) {
                m.val_i32 = static_cast<int32_t>(target_val);
                KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i32, sizeof(m.val_i32));
            } else if (m.value_type == 1) {
                m.val_i64 = target_val;
                KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i64, sizeof(m.val_i64));
            } else {
                m.val_f32 = static_cast<float>(target_val);
                KernelInterface::SafeWriteMemory(-1, m.address, &m.val_f32, sizeof(m.val_f32));
            }
            ++applied;
        }

        AskAiAssistant("Autopilot applied & froze value " + std::to_string(target_val) +
                       " across " + std::to_string(applied) + " safe game addresses for: " + command);
        return "[Autopilot] Live-patched & frozen value " + std::to_string(target_val) +
               " (" + std::to_string(applied) + " address(es) active).";
    }

    void AskAiAssistant(const std::string& question) {
        std::string context_prompt =
            "[Cheat Engine AI | Active Matches: " + std::to_string(GetMatchCount()) + "] " + question;
        QwenBrain::Instance().SubmitPrompt(context_prompt);
    }

    bool SaveCheatTable(const std::string& title_id) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (title_id.empty()) return false;
        std::string path = ConfigManager::Get().ce_cheat_dir + "/" + title_id + ".json";
        std::ofstream out(path);
        if (!out.is_open()) return false;

        out << "{\n  \"title_id\": \"" << title_id << "\",\n  \"cheats\": [\n";
        for (size_t i = 0; i < matches_.size(); ++i) {
            const auto& m = matches_[i];
            out << "    {\"addr\": \"0x" << std::hex << m.address << std::dec
                << "\", \"type\": " << m.value_type
                << ", \"val_i32\": " << m.val_i32
                << ", \"frozen\": " << (m.frozen ? "true" : "false") << "}"
                << (i + 1 < matches_.size() ? "," : "") << "\n";
        }
        out << "  ]\n}\n";
        return true;
    }

private:
    CheatEngineAI() = default;
    ~CheatEngineAI() { Stop(); }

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
                    if (!m.frozen || !IsSafeUserAddress(m.address)) continue;
                    if (m.value_type == 0) KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i32, sizeof(m.val_i32));
                    else if (m.value_type == 1) KernelInterface::SafeWriteMemory(-1, m.address, &m.val_i64, sizeof(m.val_i64));
                    else KernelInterface::SafeWriteMemory(-1, m.address, &m.val_f32, sizeof(m.val_f32));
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
