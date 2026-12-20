#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_cheat_ai.hpp"
#include "hyperhen_led.hpp"
#include <string>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

namespace hyperhen {

class TitleProfileManager {
public:
    static std::string SaveActiveProfile(uint8_t r = 0, uint8_t g = 220, uint8_t b = 255) {
        const std::string tid = CheatEngineAI::DetectActiveTitleId();
        mkdir("/data/HyperHEN/profiles", 0755);

        const std::string final_path = "/data/HyperHEN/profiles/" + tid + ".ini";
        const std::string tmp_path   = final_path + ".tmp";

        std::ofstream out(tmp_path);
        if (!out.is_open()) return "[Profiles] Failed to write profile for " + tid;

        out << "title_id=" << tid << "\n"
            << "led_r=" << static_cast<int>(r) << "\n"
            << "led_g=" << static_cast<int>(g) << "\n"
            << "led_b=" << static_cast<int>(b) << "\n"
            << "voice_cheats=" << tid << "_voice.json\n";
        out.close();

        if (std::rename(tmp_path.c_str(), final_path.c_str()) != 0) {
            return "[Profiles] Atomic rename failed for " + tid;
        }
        return "[Profiles] Saved profile " + tid + ".ini";
    }

    static std::string ApplyActiveProfile() {
        const std::string tid = CheatEngineAI::DetectActiveTitleId();
        const std::string path = "/data/HyperHEN/profiles/" + tid + ".ini";
        std::ifstream in(path);
        if (!in.is_open()) {
            return "[Profiles] No custom profile found for " + tid + " (using defaults).";
        }

        int r = 0, g = 220, b = 255;
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("led_r=", 0) == 0) r = std::atoi(line.c_str() + 6);
            else if (line.rfind("led_g=", 0) == 0) g = std::atoi(line.c_str() + 6);
            else if (line.rfind("led_b=", 0) == 0) b = std::atoi(line.c_str() + 6);
        }

        LedTarget tgt = static_cast<LedTarget>(ConfigManager::Get().led_target);
        LedController::Instance().ApplyColor(
            tgt, static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)
        );
        return "[Profiles] Applied profile " + tid + ".ini (LED updated).";
    }
};

} // namespace hyperhen
