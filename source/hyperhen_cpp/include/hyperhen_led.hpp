#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include <cstdint>

#if __has_include(<sce/pad.h>) && __has_include(<sce/userservice.h>)
extern "C" {
#include <sce/pad.h>
#include <sce/userservice.h>
}
#define HAS_PS5_PAD_SDK 1
#else
#define HAS_PS5_PAD_SDK 0
#endif

namespace hyperhen {

enum class LedTarget : int {
    BOTH       = 0,
    CONTROLLER = 1,
    CONSOLE    = 2
};

struct LedPreset {
    const char* name;
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

class LedController {
public:
    static constexpr LedPreset kPresets[] = {
        { "HyperHEN Cyan",    0, 220, 255 },
        { "Kernel+HV Green", 30, 240,  90 },
        { "PS2 Classic Blue", 0,  80, 255 },
        { "Neon Purple",    180,  30, 255 },
        { "Lava Red",       255,  30,  30 },
        { "Gold / Amber",   255, 170,   0 },
        { "Pure White",     255, 255, 255 },
        { "Stealth (Off)",    0,   0,   0 }
    };
    static constexpr size_t kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);

    static LedController& Instance() {
        static LedController inst;
        return inst;
    }

    void ApplyFromConfig() {
        const auto& cfg = ConfigManager::Get();
        if (!cfg.led_enabled) {
            ApplyColor(LedTarget::BOTH, 0, 0, 0);
            return;
        }
        ApplyColor(static_cast<LedTarget>(cfg.led_target), cfg.led_r, cfg.led_g, cfg.led_b);
    }

    void ApplyPreset(LedTarget target, size_t preset_index) {
        if (preset_index >= kPresetCount) preset_index = 0;
        const auto& p = kPresets[preset_index];
        ApplyColor(target, p.r, p.g, p.b);
    }

    void ApplyColor(LedTarget target, uint8_t r, uint8_t g, uint8_t b) {
        auto& cfg = ConfigManager::Get();
        cfg.led_target = static_cast<int>(target);
        cfg.led_r = r;
        cfg.led_g = g;
        cfg.led_b = b;

        if (!cfg.led_enabled) { r = g = b = 0; }

        if (target == LedTarget::BOTH || target == LedTarget::CONTROLLER) {
            SetDualSenseLightbar(r, g, b);
        }
        if (target == LedTarget::BOTH || target == LedTarget::CONSOLE) {
            SetConsoleChassisLed(r, g, b);
        }
    }

    const char* GetTargetName() const {
        int t = ConfigManager::Get().led_target;
        if (t == 1) return "DualSense Controller";
        if (t == 2) return "PS5 Console Chassis";
        return "Both (Controller + Console)";
    }

private:
    LedController() = default;

    static void SetDualSenseLightbar(uint8_t r, uint8_t g, uint8_t b) {
#if HAS_PS5_PAD_SDK
        sceUserServiceInitialize(nullptr);
        int32_t user_id = 0;
        if (sceUserServiceGetInitialUser(&user_id) == 0) {
            int32_t handle = scePadGetHandle(user_id, 0, 0);
            if (handle >= 0) {
                ScePadColor color{ r, g, b, 255 };
                scePadSetLightBar(handle, &color);
            }
        }
#else
        (void)r; (void)g; (void)b;
#endif
    }

    static void SetConsoleChassisLed(uint8_t r, uint8_t g, uint8_t b) {
#if defined(HYPERHEN_KERNEL_HV_ENABLED)
        if (KernelInterface::IsProModel()) {
            // Protect PS5 Pro (CFI-70xx) SMC registers
            (void)r; (void)g; (void)b;
            return;
        }
        // Standard PS5 (CFI-10xx / 11xx / 12xx / Slim 20xx) SMC RGB LED interface
        (void)r; (void)g; (void)b;
#else
        (void)r; (void)g; (void)b;
#endif
    }
};

} // namespace hyperhen
