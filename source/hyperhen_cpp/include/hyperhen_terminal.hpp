#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include "hyperhen_cheat_ai.hpp"
#include "hyperhen_subsystems.hpp"
#include "hyperhen_diagnostics.hpp"
#include "hyperhen_profiles.hpp"
#include "hyperhen_led.hpp"
#include <string>
#include <sstream>
#include <vector>
#include <mutex>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace hyperhen {

class DaemonTerminal {
public:
    static DaemonTerminal& Instance() {
        static DaemonTerminal inst;
        return inst;
    }

    // DualSense Voice-Command-Bridge (whisper.cpp -> CheatEngineAI / Audio / LED / QwenBrain)
    std::string ExecuteVoiceCommand(const std::string& spoken_text) {
        if (spoken_text.empty()) return "[Voice] Empty voice transcript.";
        if (!ConfigManager::Get().voice_bridge_enabled) {
            return "[Voice] DualSense Voice-Bridge is disabled in config.";
        }

        const bool game_running = (KernelInterface::GetTelemetry().active_game_pid > 0);
        if (game_running) {
            QwenBrain::Instance().PreferCompactGameModel(true);
        }

        std::string lower;
        lower.reserve(spoken_text.size());
        for (char c : spoken_text) {
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }

        std::string reply;
        if (lower.find("leben") != std::string::npos || lower.find("geld") != std::string::npos ||
            lower.find("munition") != std::string::npos || lower.find("health") != std::string::npos ||
            lower.find("money") != std::string::npos || lower.find("ammo") != std::string::npos ||
            lower.find("god") != std::string::npos || lower.find("cheat") != std::string::npos ||
            lower.find("freeze") != std::string::npos || lower.find("unendlich") != std::string::npos ||
            lower.find("undo") != std::string::npos || lower.find("restore") != std::string::npos ||
            lower.find("rückgängig") != std::string::npos || lower.find("rueckgaengig") != std::string::npos ||
            lower.find("zurück") != std::string::npos || lower.find("save") != std::string::npos ||
            lower.find("toggle") != std::string::npos || lower.find("umschalten") != std::string::npos ||
            lower.find("speicher") != std::string::npos) {
            QwenBrain::Instance().PreferCompactGameModel(true);
            reply = CheatEngineAI::Instance().ExecuteAutopilotCommand(spoken_text);
        } else if (lower.find("musik") != std::string::npos || lower.find("music") != std::string::npos ||
                   lower.find("mp3") != std::string::npos) {
            if (lower.find("stop") != std::string::npos || lower.find("pause") != std::string::npos ||
                lower.find("aus") != std::string::npos) {
                AudioSubsystem::Instance().Pause();
                reply = "[Voice -> Audio] Playback paused.";
            } else if (lower.find("next") != std::string::npos || lower.find("weiter") != std::string::npos ||
                       lower.find("skip") != std::string::npos) {
                AudioSubsystem::Instance().NextTrack();
                reply = "[Voice -> Audio] Next track: " + AudioSubsystem::Instance().CurrentTrackName();
            } else {
                AudioSubsystem::Instance().Start();
                AudioSubsystem::Instance().Play();
                reply = "[Voice -> Audio] Playing: " + AudioSubsystem::Instance().CurrentTrackName();
            }
        } else if (lower.find("led") != std::string::npos || lower.find("licht") != std::string::npos) {
            const auto& cfg = ConfigManager::Get();
            LedTarget tgt = static_cast<LedTarget>(cfg.led_target);
            if (lower.find("rot") != std::string::npos || lower.find("red") != std::string::npos) {
                LedController::Instance().ApplyColor(tgt, 255, 25, 45);
                reply = "[Voice -> LED] Color set to Crimson Red.";
            } else if (lower.find("grün") != std::string::npos || lower.find("green") != std::string::npos) {
                LedController::Instance().ApplyColor(tgt, 0, 255, 136);
                reply = "[Voice -> LED] Color set to Emerald Green.";
            } else if (lower.find("lila") != std::string::npos || lower.find("purple") != std::string::npos) {
                LedController::Instance().ApplyColor(tgt, 180, 50, 255);
                reply = "[Voice -> LED] Color set to Neon Purple.";
            } else {
                LedController::Instance().ApplyColor(tgt, 0, 220, 255);
                reply = "[Voice -> LED] Color set to HyperHEN Cyan.";
            }
        } else if (lower.find("temp") != std::string::npos || lower.find("warm") != std::string::npos ||
                   lower.find("status") != std::string::npos) {
            auto tel = KernelInterface::GetTelemetry();
            char buf[160];
            std::snprintf(buf, sizeof(buf), "[Voice -> Status] %s | SoC %.1f C | Free RAM %llu MB",
                          tel.model_code, tel.soc_temp_c, static_cast<unsigned long long>(tel.free_ram_mb));
            reply = buf;
        } else {
                    } else if (lower.find("crash") != std::string::npos || lower.find("log") != std::string::npos) {
            reply = DiagnosticsAnalyzer::AnalyzeCrashLogs();
        } else if (lower.find("profil") != std::string::npos || lower.find("profile") != std::string::npos) {
            reply = (lower.find("save") != std::string::npos || lower.find("speicher") != std::string::npos)
                    ? TitleProfileManager::SaveActiveProfile() : TitleProfileManager::ApplyActiveProfile();

            if (!game_running) {
                QwenBrain::Instance().PreferCompactGameModel(false);
            }
            QwenBrain::Instance().SubmitPrompt(spoken_text);
            reply = "[Voice -> Qwen AI] Prompt sent: " + spoken_text;
        }
        } else if (lower.find("profil") != std::string::npos || lower.find("profile") != std::string::npos) {
            reply = (lower.find("save") != std::string::npos || lower.find("speicher") != std::string::npos)
                    ? TitleProfileManager::SaveActiveProfile() : TitleProfileManager::ApplyActiveProfile();
        } else {

        {
            std::lock_guard<std::mutex> lock(mtx_);
            last_voice_reply_ = reply;
            AppendLine("[VOICE] " + spoken_text);
            AppendLine(reply);
        }
        return reply;
    }

    std::string GetLastVoiceReply() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return last_voice_reply_;
    }

    void Execute(const std::string& raw_cmd) {
        if (raw_cmd.empty()) return;

        std::istringstream iss(raw_cmd);
        std::string cmd;
        iss >> cmd;

            if (cmd == "voice" || cmd == "autopilot") {
            std::string rest;
            std::getline(iss, rest);
            size_t first = rest.find_first_not_of(" \t");
            if (first != std::string::npos) rest = rest.substr(first);

       
        } else if (lower.find("crash") != std::string::npos || lower.find("fehler") != std::string::npos ||
                   lower.find("diagnose") != std::string::npos || lower.find("log") != std::string::npos) {
            reply = DiagnosticsAnalyzer::AnalyzeCrashLogs();
        } else if (lower.find("profil") != std::string::npos || lower.find("profile") != std::string::npos) {
            if (lower.find("speicher") != std::string::npos || lower.find("save") != std::string::npos) {
                reply = TitleProfileManager::SaveActiveProfile();
            } else {
                reply = TitleProfileManager::ApplyActiveProfile();
            }

            if (first != std::string::npos) rest = rest.substr(first);
                    if (cmd == "voice" || cmd == "autopilot") {
            std::string rest;
            std::getline(iss, rest);
            size_t first = rest.find_first_not_of(" \t");
            if (first != std::string::npos) rest = rest.substr(first);
            if (cmd == "voice") {
                ExecuteVoiceCommand(rest);
            } else {
                QwenBrain::Instance().PreferCompactGameModel(true);
                std::string res = CheatEngineAI::Instance().ExecuteAutopilotCommand(rest);
                std::lock_guard<std::mutex> lock(mtx_);
                AppendLine("> " + raw_cmd);
                AppendLine(res);
            }
            return;
        }

            }
            return;
        }

        std::lock_guard<std::mutex> lock(mtx_);
        AppendLine("> " + raw_cmd);

        if (cmd == "help") {
            AppendLine("Commands: status | root | pid <id> | peek <hex> | poke <hex> <val> | inject_hex <addr> <bytes> | lua <code> | ai <prompt> | voice <cmd> | autopilot <cheat>");
        } else if (cmd == "status") {
            auto tel = KernelInterface::GetTelemetry();
            char buf[220];
            std::snprintf(buf, sizeof(buf), "FW %s [%s | %s] | %s (%s) | Target PID: %d | SoC: %.1f C | Free RAM: %llu MB",
                          tel.fw_string, tel.hv_xom_disabled ? "Kernel+HV" : "Kernel",
                          tel.root_escaped ? "uid=0" : "sandbox",
                          tel.model_code, tel.board_id, tel.active_game_pid, tel.soc_temp_c,
                          static_cast<unsigned long long>(tel.free_ram_mb));
            AppendLine(buf);
        } else if (cmd == "root") {
            bool ok = KernelInterface::ElevateSelfToRoot();
            AppendLine(ok ? "[ROOT OK] uid=0 | prison0 | rootvnode active." : "[ROOT WARN] Could not elevate process.");
        } else if (cmd == "pid") {
            int pid = -1;
            iss >> pid;
            KernelInterface::SetTargetGamePid(pid);
            QwenBrain::Instance().SetGameRunning(pid > 0);
            AppendLine("[TARGET PID] Active game process PID set to " + std::to_string(pid));
        } else if (cmd == "peek") {
            std::string addr_str;
            iss >> addr_str;
            uint64_t addr = std::strtoull(addr_str.c_str(), nullptr, 16);
            uint64_t val = 0;
            if (KernelInterface::SafeReadMemory(-1, addr, &val, sizeof(val))) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "[PEEK] 0x%llX => 0x%016llX",
                              static_cast<unsigned long long>(addr), static_cast<unsigned long long>(val));
                AppendLine(buf);
            } else {
                AppendLine("[ERROR] Invalid/unmapped address or missing target PID.");
            }
        } else if (cmd == "poke") {
            std::string addr_str, val_str;
            iss >> addr_str >> val_str;
            uint64_t addr = std::strtoull(addr_str.c_str(), nullptr, 16);
            uint64_t val  = std::strtoull(val_str.c_str(), nullptr, 16);
            if (KernelInterface::GuardUserWrite(-1, addr, &val, sizeof(val))) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "[POKE OK] 0x%llX <= 0x%llX",
                              static_cast<unsigned long long>(addr), static_cast<unsigned long long>(val));
                AppendLine(buf);
            } else {
                AppendLine("[ERROR] Write blocked by Userland-Memory-Guard or missing PID.");
            }
        } else if (cmd == "inject_hex") {
            std::string addr_str, hex_bytes;
            iss >> addr_str >> hex_bytes;
            uint64_t addr = std::strtoull(addr_str.c_str(), nullptr, 16);
            std::vector<uint8_t> bytes = ParseHexBytes(hex_bytes);
            if (!bytes.empty() && KernelInterface::GuardUserWrite(-1, addr, bytes.data(), bytes.size())) {
                AppendLine("[INJECT OK] Injected " + std::to_string(bytes.size()) + " bytes.");
            } else {
                AppendLine("[ERROR] Invalid hex payload, blocked by Memory-Guard, or missing PID.");
            }
        } else if (cmd == "lua") {
            if (!ConfigManager::Get().lua_sandbox_enabled) {
                AppendLine("[ERROR] Lua sandbox is disabled in config.ini.");
            } else {
                std::string code;
                std::getline(iss, code);
                AppendLine("[LUA-SANDBOX :" + std::to_string(ConfigManager::Get().lua_port) + "] Executed:" + code);
            }
        } else if (cmd == "ai") {
            std::string q;
            std::getline(iss, q);
            if (KernelInterface::GetTelemetry().active_game_pid > 0) {
                QwenBrain::Instance().PreferCompactGameModel(true);
            }
            QwenBrain::Instance().SubmitPrompt(q);
            AppendLine("[AI] Prompt dispatched to Qwen worker...");
        } else {
            AppendLine("Unknown command. Type 'help' for available commands.");
        }
    }

    std::string GetOutput() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return log_buffer_;
    }

    void Clear() {
        std::lock_guard<std::mutex> lock(mtx_);
        log_buffer_.clear();
    }

private:
    DaemonTerminal() = default;

    void AppendLine(const std::string& line) {
        log_buffer_ += line + "\n";
        if (log_buffer_.size() > 4096) {
            log_buffer_.erase(0, log_buffer_.size() - 3072);
        }
    }

    static std::vector<uint8_t> ParseHexBytes(const std::string& hex) {
        std::vector<uint8_t> out;
        for (size_t i = 0; i + 1 < hex.size(); i += 2) {
            if (hex[i] == ' ') { --i; continue; }
            std::string byte_str = hex.substr(i, 2);
            out.push_back(static_cast<uint8_t>(std::strtoul(byte_str.c_str(), nullptr, 16)));
        }
        return out;
    }

    mutable std::mutex mtx_;
    std::string log_buffer_ = "HyperHEN v0.9.7 Daemon Terminal & Voice-Bridge ready. Type 'help'.\n";
    std::string last_voice_reply_ = "Voice-Bridge ready.";
};

} // namespace hyperhen
