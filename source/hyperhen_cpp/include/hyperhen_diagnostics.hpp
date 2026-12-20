#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_cheat_ai.hpp"

#include <string>
#include <fstream>
#include <sstream>
#include <vector>
#include <cstdint>
#include <cstdlib>
#include <dirent.h>

namespace hyperhen {

class DiagnosticsAnalyzer {
public:
    static std::string AnalyzeCrashLogs() {
        const char* candidates[] = {
            "/data/HyperHEN/HyperHEN_crash.log",
            "/data/HyperHEN/daemon.log",
            "/data/Hyper/daemon.log"
        };

        std::string found_path;
        std::string tail_text;
        for (const char* path : candidates) {
            std::string content = ReadFileTail(path, 2560);
            if (!content.empty()) {
                found_path = path;
                tail_text = std::move(content);
                break;
            }
        }

        if (tail_text.empty()) {
            return "[Diagnostics] No crash or error log entries found on system.";
        }

        if (KernelInterface::GetTelemetry().active_game_pid > 0) {
            QwenBrain::Instance().PreferCompactGameModel(true);
        }

        std::string prompt =
            "Analyze this PS5 HyperHEN log snippet from " + found_path +
            " and explain the root cause and fix in 3 short sentences:\n" + tail_text;
        QwenBrain::Instance().SubmitPrompt(prompt);
        return "[Diagnostics] Analyzing " + found_path + " with Qwen AI...";
    }

    static std::string VerifySavedCheats() {
        const std::string dir_path = ConfigManager::Get().ce_cheat_dir;
        DIR* dir = opendir(dir_path.c_str());
        if (!dir) {
            return "[Diagnostics] Cheat directory not found: " + dir_path;
        }

        int files_checked = 0;
        int valid_addrs = 0;
        int blocked_addrs = 0;

        struct dirent* ent = nullptr;
        while ((ent = readdir(dir)) != nullptr) {
            std::string name = ent->d_name;
            if (name.size() < 6 || name.substr(name.size() - 5) != ".json") continue;
            ++files_checked;

            std::ifstream in(dir_path + "/" + name);
            std::string line;
            while (std::getline(in, line)) {
                size_t pos = line.find("0x");
                if (pos == std::string::npos) continue;
                uint64_t addr = std::strtoull(line.c_str() + pos, nullptr, 16);
                if (CheatEngineAI::IsSafeUserAddress(addr, 4)) ++valid_addrs;
                else ++blocked_addrs;
            }
        }
        closedir(dir);

        return "[Diagnostics] Checked " + std::to_string(files_checked) + " cheat JSON(s): " +
               std::to_string(valid_addrs) + " safe userland addr(s), " +
               std::to_string(blocked_addrs) + " out-of-bounds addr(s).";
    }

private:
    static std::string ReadFileTail(const char* path, size_t max_bytes) {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in.is_open()) return {};
        std::streamsize total = in.tellg();
        if (total <= 0) return {};

        std::streamsize to_read = (total > static_cast<std::streamsize>(max_bytes))
                                      ? static_cast<std::streamsize>(max_bytes)
                                      : total;
        in.seekg(total - to_read, std::ios::beg);
        std::string buf(static_cast<size_t>(to_read), '\0');
        in.read(&buf[0], to_read);
        return buf;
    }
};

} // namespace hyperhen
