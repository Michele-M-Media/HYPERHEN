#pragma once
#include "hyperhen_kernel.hpp"
#include <pthread.h>
#include <sched.h>
#include <algorithm>
#include <cstdint>

#if __has_include(<pthread_np.h>)
#include <pthread_np.h>
#define HAS_BSD_PTHREAD_NP 1
#else
#define HAS_BSD_PTHREAD_NP 0
#endif

namespace hyperhen {

enum class ZenThreadRole {
    BACKGROUND_DAEMON, // Audio DSP & Cheat-Freeze -> OS-reserved logical CPU 15
    QWEN_INGAME,       // In-Game AI -> OS-reserved physical Cores 6 & 7 (CPUs 12, 14)
    QWEN_IDLE_BURST    // Idle Dashboard AI -> Single CCX1 physical Cores 4,5,6,7 (CPUs 8, 10, 12, 14)
};

class Zen2Optimizer {
public:
    static void OptimizeCurrentThread(ZenThreadRole role) {
#if HAS_BSD_PTHREAD_NP
        cpuset_t allowed_mask;
        CPU_ZERO(&allowed_mask);

        if (pthread_getaffinity_np(pthread_self(), sizeof(cpuset_t), &allowed_mask) != 0) {
            return;
        }

        cpuset_t desired_mask;
        CPU_ZERO(&desired_mask);

        if (role == ZenThreadRole::BACKGROUND_DAEMON) {
            AddIfAllowed(desired_mask, allowed_mask, 15);
            if (CPU_COUNT(&desired_mask) == 0) AddIfAllowed(desired_mask, allowed_mask, 14);
            if (CPU_COUNT(&desired_mask) == 0) AddIfAllowed(desired_mask, allowed_mask, 7);
        } else if (role == ZenThreadRole::QWEN_INGAME) {
            AddIfAllowed(desired_mask, allowed_mask, 12);
            AddIfAllowed(desired_mask, allowed_mask, 14);
            if (CPU_COUNT(&desired_mask) == 0) {
                AddIfAllowed(desired_mask, allowed_mask, 6);
                AddIfAllowed(desired_mask, allowed_mask, 7);
            }
        } else {
            AddIfAllowed(desired_mask, allowed_mask, 8);
            AddIfAllowed(desired_mask, allowed_mask, 10);
            AddIfAllowed(desired_mask, allowed_mask, 12);
            AddIfAllowed(desired_mask, allowed_mask, 14);
            if (CPU_COUNT(&desired_mask) == 0) {
                for (int c = 4; c <= 7; ++c) AddIfAllowed(desired_mask, allowed_mask, c);
            }
        }

        if (CPU_COUNT(&desired_mask) > 0) {
            pthread_setaffinity_np(pthread_self(), sizeof(cpuset_t), &desired_mask);
        }

        struct sched_param sp{};
        sp.sched_priority = 0;
        pthread_setschedparam(pthread_self(), SCHED_OTHER, &sp);
#else
        (void)role;
#endif
    }

    static int GetRecommendedThreads(bool is_game_running) {
        return is_game_running ? 2 : 4;
    }

    static uint64_t GetMaxIdleModelBytes(int base_limit_gb) {
        uint64_t effective_gb = static_cast<uint64_t>(base_limit_gb);
        if (KernelInterface::IsProModel() && effective_gb < 7) {
            effective_gb += 1; // PS5 Pro (CFI-70xx) extra DDR5 OS RAM allows up to 7 GB safely
        }
        return effective_gb * 1024ULL * 1024ULL * 1024ULL;
    }

    static int GetRecommendedContextSize(int base_ctx, bool is_game_running) {
        if (KernelInterface::IsProModel()) {
            return is_game_running ? std::max(base_ctx, 1536) : std::max(base_ctx, 4096);
        }
        return base_ctx;
    }

private:
    static void AddIfAllowed(cpuset_t& target, const cpuset_t& allowed, int cpu_id) {
        if (cpu_id >= 0 && cpu_id < CPU_SETSIZE && CPU_ISSET(cpu_id, &allowed)) {
            CPU_SET(cpu_id, &target);
        }
    }
};

} // namespace hyperhen
