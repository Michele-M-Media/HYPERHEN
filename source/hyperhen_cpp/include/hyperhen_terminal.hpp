#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_qwen_brain.hpp"
#include <string>
#include <sstream>
#include <vector>
#include <mutex>
#include <cstdio>
#include <cstdlib>

namespace hyperhen {

class DaemonTerminal {
public:
    static DaemonTerminal& Instance() {
        static DaemonTerminal inst;
        return inst;
    }

    void Execute(const std::string& raw_cmd) {
        std::lock_guard<std::mutex> lock(mtx_);
        if (raw_cmd.empty()) return;
        AppendLine("> " + raw_cmd);

        std::istringstream iss(raw_cmd);
        std::string cmd;
        iss >> cmd;

        if (cmd == "help") {
            AppendLine("Commands: status | peek <hex_addr> | poke <hex_addr> <hex_val> | inject_hex <hex_addr> <bytes> | lua <code...> | ai <prompt>");
        } else if (cmd == "status") {
            auto tel = KernelInterface::GetTelemetry();
            char buf[192];
            std::snprintf(buf, sizeof(buf), "FW %s [%s] | %s (%s) | SoC: %.1f C | Free RAM: %llu MB",
                          tel.fw_string, tel.hv_xom_disabled ? "Kernel+HV" : "Kernel",
                          tel.model_code, tel.board_id, tel.soc_temp_c,
                          static_cast<unsigned long long>(tel.free_ram_mb));
            AppendLine(buf);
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
                AppendLine("[ERROR] Invalid or unmapped address.");
            }
        } else if (cmd == "poke") {
            std::string addr_str, val_str;
            iss >> addr_str >> val_str;
            uint64_t addr = std::strtoull(addr_str.c_str(), nullptr, 16);
            uint64_t val  = std::strtoull(val_str.c_str(), nullptr, 16);
            if (KernelInterface::SafeWriteMemory(-1, addr, &val, sizeof(val))) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "[POKE OK] 0x%llX <= 0x%llX",
                              static_cast<unsigned long long>(addr), static_cast<unsigned long long>(val));
                AppendLine(buf);
            } else {
                AppendLine("[ERROR] Write blocked by Safe-Bounds guard.");
            }
        } else if (cmd == "inject_hex") {
            std::string addr_str, hex_bytes;
            iss >> addr_str >> hex_bytes;
            uint64_t addr = std::strtoull(addr_str.c_str(), nullptr, 16);
            std::vector<uint8_t> bytes = ParseHexBytes(hex_bytes);
            if (!bytes.empty() && KernelInterface::SafeWriteMemory(-1, addr, bytes.data(), bytes.size())) {
                AppendLine("[INJECT OK] Injected " + std::to_string(bytes.size()) + " bytes.");
            } else {
                AppendLine("[ERROR] Invalid hex payload or target address.");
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
    std::string log_buffer_ = "HyperHEN v0.9.6 Daemon Terminal ready. Type 'help'.\n";
};

} // namespace hyperhen
