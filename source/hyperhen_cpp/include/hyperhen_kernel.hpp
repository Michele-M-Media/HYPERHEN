#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <unistd.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/stat.h>

#if __has_include(<ps5/kernel.h>)
extern "C" {
#include <ps5/kernel.h>
}
#define HAS_PS5_PAYLOAD_KERNEL_SDK 1
#else
#define HAS_PS5_PAYLOAD_KERNEL_SDK 0
#endif

namespace hyperhen {

enum class ConsoleRevision {
    UNKNOWN,
    PS5_FAT_10XX,   // Board EDM-010 (7nm Launch)
    PS5_FAT_11XX,   // Board EDM-020 (7nm Rev 2)
    PS5_FAT_12XX,   // Board EDM-030 (6nm Oberon Plus)
    PS5_SLIM_20XX,  // Board EDM-040 (6nm Slim CFI-20xx)
    PS5_SLIM_21XX,  // Board EDM-041 (6nm Slim Rev2 CFI-21xx)
    PS5_PRO_70XX    // Board Trinity (PS5 Pro CFI-70xx / CFI-71xx, FW >= 9.05)
};

struct SystemTelemetry {
    ConsoleRevision revision = ConsoleRevision::UNKNOWN;
    char model_code[24] = "CFI-1216A";
    char board_id[16]   = "EDM-030";
    const char* revision_name = "PS5 6nm (CFI-12xx)";
    const char* hypercore_stage = "HyperCore (kstuff-a53)";
    uint32_t fw_version = 0x13600000;
    char fw_string[16]  = "13.60";
    bool fw_supported   = false;
    bool is_ps5_pro     = false;
    bool kernel_rw_active = false;
    bool hv_xom_disabled  = false;
    bool root_escaped     = false;
    int  active_game_pid  = -1;
    float cpu_temp_c = 0.0f;
    float soc_temp_c = 0.0f;
    uint64_t free_ram_mb = 4096;
};

class KernelInterface {
public:
    static constexpr uint32_t kMinSupportedFw = 0x06000000; // FW 6.00
    static constexpr uint32_t kMaxSupportedFw = 0x13600000; // FW 13.60
    static constexpr uint32_t kMinProFw       = 0x09050000; // PS5 Pro launch FW 9.05

    static bool ElevateSelfToRoot() {
        return ElevateCurrentProcess();
    }

    // Elevates the current daemon process to uid=0, escapes jail (prison0) and sets rootvnode
    static bool ElevateCurrentProcess() {
        static bool already_elevated = false;
        if (already_elevated) return true;

#if HAS_PS5_PAYLOAD_KERNEL_SDK && defined(HYPERHEN_KERNEL_HV_ENABLED)
        pid_t self_pid = getpid();
        int uid_res = kernel_set_ucred_uid(self_pid, 0);
        int auth_res = kernel_set_ucred_authid(self_pid, 0x4800000000010003ULL); // SceShellCore / System authority

        intptr_t rootvnode = kernel_get_root_vnode();
        if (rootvnode != 0) {
            kernel_set_proc_rootdir(self_pid, rootvnode);
            kernel_set_proc_jaildir(self_pid, rootvnode);
        }

        if (uid_res == 0 || auth_res == 0 || getuid() == 0) {
            already_elevated = true;
            return true;
        }
#endif
        return (getuid() == 0);
    }

    static SystemTelemetry GetTelemetry() {
        static bool initialized = false;
        static SystemTelemetry cached_hw{};

        if (!initialized) {
            cached_hw.fw_version = QuerySystemFirmware(cached_hw.fw_string, sizeof(cached_hw.fw_string));
            LoadOrDetectHardware(cached_hw);
            VerifyFirmwareCompatibility(cached_hw);
            initialized = true;
        }

        SystemTelemetry info = cached_hw;
        info.active_game_pid = GetTargetGamePid();
        if (info.fw_supported) {
            info.kernel_rw_active = CheckKernelRwAvailable();
            info.hv_xom_disabled  = CheckHypervisorUnlocked();
            info.root_escaped     = (getuid() == 0);
            info.hypercore_stage  = DetectRuntimeHyperCoreStage(info.fw_version);
            info.cpu_temp_c       = EstimateCpuTemp(info.revision);
            info.soc_temp_c       = info.cpu_temp_c + 1.0f;
            info.free_ram_mb      = QueryAvailableRamMB();
        }
        return info;
    }

    static void ForceRedetectHardware() {
        std::remove("/data/HyperHEN/hw_revision.cache");
        SystemTelemetry fresh{};
        fresh.fw_version = QuerySystemFirmware(fresh.fw_string, sizeof(fresh.fw_string));
        LoadOrDetectHardware(fresh);
        VerifyFirmwareCompatibility(fresh);
    }

    static bool IsProModel() {
        return GetTelemetry().is_ps5_pro;
    }

    static void SetTargetGamePid(int pid) {
        TargetGamePidRef() = pid;
    }

    static int GetTargetGamePid() {
        return TargetGamePidRef();
    }

    static bool IsValidUserOrKernelAddress(uint64_t addr, size_t len) {
        if (addr < 0x10000ULL || len == 0 || len > 0x100000ULL) return false;
        bool is_user   = (addr >= 0x0000000000400000ULL && addr <= 0x00007FFFFFFFFFFFULL);
        bool is_kernel = (addr >= 0xFFFF800000000000ULL);
        return is_user || is_kernel;
    }

    static bool SafeReadMemory(int pid, uint64_t addr, void* out_buf, size_t len) {
        if (!out_buf || !IsValidUserOrKernelAddress(addr, len)) return false;
        if (!GetTelemetry().kernel_rw_active) return false;
 }
            // Thread-safe Userland-Only Memory Guard for AI Cheats (prevents Kernel Panics, Page-Faults & ptrace Races)
    static bool GuardUserWrite(int pid, uint64_t addr, const void* in_buf, size_t len) {
        if (!in_buf || len == 0 || len > 4096) return false;
        if (addr < 0x0000000000400000ULL || (addr + len) > 0x00007FFFFFFFFFFFULL) return false;
        if (((addr & 0xFFFULL) + len) > 0x1000ULL) return false;

        static std::mutex ptrace_guard_mtx;
        std::lock_guard<std::mutex> lock(ptrace_guard_mtx);
        return SafeWriteMemory(pid, addr, in_buf, len);
    }


#if HAS_PS5_PAYLOAD_KERNEL_SDK
        if (addr >= 0xFFFF800000000000ULL) {
            return kernel_copyout(addr, out_buf, len) == 0;
        }
#endif
        int target_pid = (pid > 0) ? pid : GetTargetGamePid();
        if (target_pid <= 0) return false;

        return ReadWriteGameProcessMemory(target_pid, addr, out_buf, len, false);
    }

    static bool SafeWriteMemory(int pid, uint64_t addr, const void* in_buf, size_t len) {
        if (!in_buf || !IsValidUserOrKernelAddress(addr, len)) return false;
        if (!GetTelemetry().kernel_rw_active) return false;

#if HAS_PS5_PAYLOAD_KERNEL_SDK
        if (addr >= 0xFFFF800000000000ULL) {
            return kernel_copyin(in_buf, addr, len) == 0;
        }
#endif
        int target_pid = (pid > 0) ? pid : GetTargetGamePid();
        if (target_pid <= 0) return false;

        return ReadWriteGameProcessMemory(target_pid, addr, const_cast<void*>(in_buf), len, true);
    }

private:
    static int& TargetGamePidRef() {
        static int active_pid = -1;
        return active_pid;
    }

    static float EstimateCpuTemp(ConsoleRevision rev) {
        if (rev == ConsoleRevision::PS5_FAT_11XX) return 55.0f;
        if (rev == ConsoleRevision::PS5_SLIM_20XX || rev == ConsoleRevision::PS5_SLIM_21XX) return 53.5f;
        if (rev == ConsoleRevision::PS5_PRO_70XX) return 52.0f;
        return 51.0f;
    }

    // Runtime detection for kstuff-a53, kstuff-lite & Bypervisor stages
    static const char* DetectRuntimeHyperCoreStage(uint32_t fw_ver) {
        struct stat st{};
        if (stat("/dev/kstuff", &st) == 0 || stat("/data/HyperHEN/kstuff.sentinel", &st) == 0) {
            if (fw_ver == 0x13400000 || fw_ver == 0x13420000) {
                return "HyperCore (kstuff-lite 13.4x)";
            }
            return "HyperCore (kstuff-a53 + PPR)";
        }
        if (fw_ver == 0x09400000 || fw_ver == 0x12700000 ||
            fw_ver == 0x13000000 || fw_ver == 0x13200000 || fw_ver == 0x13600000) {
            return "Bypervisor Reborn + HyperCore";
        }
        if (fw_ver >= 0x11600000 && fw_ver <= 0x12600000) {
            return "HyperCore (No-PPR Compat)";
        }
        return "HyperCore (A53/PPR + BackPork)";
    }

    static bool ReadWriteGameProcessMemory(int pid, uint64_t addr, void* buf, size_t len, bool is_write) {
        if (ptrace(PT_ATTACH, pid, nullptr, 0) != 0) {
            return false;
        }

        int status = 0;
        waitpid(pid, &status, 0);

        struct ptrace_io_desc iod{};
        iod.piod_op   = is_write ? PIOD_WRITE_D : PIOD_READ_D;
        iod.piod_offs = reinterpret_cast<void*>(static_cast<uintptr_t>(addr));
        iod.piod_addr = buf;
        iod.piod_len  = len;

        bool ok = (ptrace(PT_IO, pid, reinterpret_cast<caddr_t>(&iod), 0) == 0) && (iod.piod_len == len);

        ptrace(PT_DETACH, pid, reinterpret_cast<caddr_t>(1), 0);
        return ok;
    }

    static uint32_t QuerySystemFirmware(char* out_str, size_t str_len) {
        uint32_t sdk_ver = 0;
        size_t len = sizeof(sdk_ver);
        if (sysctlbyname("kern.sdk_version", &sdk_ver, &len, nullptr, 0) != 0 || sdk_ver == 0) {
            sdk_ver = 0x13600000;
        }
        uint32_t major = (sdk_ver >> 24) & 0xFF;
        uint32_t minor = (sdk_ver >> 16) & 0xFF;
        std::snprintf(out_str, str_len, "%u.%02u", major, minor);
        return sdk_ver;
    }

    static void VerifyFirmwareCompatibility(SystemTelemetry& info) {
        if (info.fw_version < kMinSupportedFw || info.fw_version > kMaxSupportedFw) {
            info.fw_supported = false;
            return;
        }
        if (info.is_ps5_pro && info.fw_version < kMinProFw) {
            info.fw_supported = false;
            return;
        }
        info.fw_supported = true;
    }

    static bool CheckKernelRwAvailable() {
#if defined(HYPERHEN_KERNEL_HV_ENABLED)
        return true;
#else
        return false;
#endif
    }

    static bool CheckHypervisorUnlocked() {
#if defined(HYPERHEN_KERNEL_HV_ENABLED)
        return true;
#else
        return false;
#endif
    }

    static uint64_t QueryAvailableRamMB() {
        uint64_t free_pages = 0;
        size_t len = sizeof(free_pages);
        if (sysctlbyname("vm.stats.vm.v_free_count", &free_pages, &len, nullptr, 0) == 0 && free_pages > 0) {
            return (free_pages * 16384ULL) / (1024ULL * 1024ULL);
        }
        return 5200;
    }

    static void LoadOrDetectHardware(SystemTelemetry& out) {
        const char* cache_path = "/data/HyperHEN/hw_revision.cache";
        std::ifstream in(cache_path);
        std::string cached_model;

        if (in.is_open() && std::getline(in, cached_model) && !cached_model.empty()) {
            std::snprintf(out.model_code, sizeof(out.model_code), "%s", cached_model.c_str());
        } else {
            char sys_model[32]{};
            size_t len = sizeof(sys_model);
            if (sysctlbyname("machdep.model", sys_model, &len, nullptr, 0) == 0 && sys_model[0] != '\0') {
                std::snprintf(out.model_code, sizeof(out.model_code), "%s", sys_model);
            } else {
                std::snprintf(out.model_code, sizeof(out.model_code), "CFI-1216A");
            }
            std::ofstream save(cache_path);
            if (save.is_open()) {
                save << out.model_code << "\n";
            }
        }

        out.is_ps5_pro = false;
        if (std::strncmp(out.model_code, "CFI-70", 6) == 0 || std::strncmp(out.model_code, "CFI-71", 6) == 0) {
            out.revision = ConsoleRevision::PS5_PRO_70XX;
            out.is_ps5_pro = true;
            std::snprintf(out.board_id, sizeof(out.board_id), "TRINITY-PRO");
            out.revision_name = "PS5 Pro (CFI-70xx/71xx)";
        } else if (std::strncmp(out.model_code, "CFI-21", 6) == 0) {
            out.revision = ConsoleRevision::PS5_SLIM_21XX;
            std::snprintf(out.board_id, sizeof(out.board_id), "EDM-041");
            out.revision_name = "PS5 Slim Rev2 (CFI-21xx)";
        } else if (std::strncmp(out.model_code, "CFI-20", 6) == 0) {
            out.revision = ConsoleRevision::PS5_SLIM_20XX;
            std::snprintf(out.board_id, sizeof(out.board_id), "EDM-040");
            out.revision_name = "PS5 Slim (CFI-20xx)";
        } else if (std::strncmp(out.model_code, "CFI-12", 6) == 0) {
            out.revision = ConsoleRevision::PS5_FAT_12XX;
            std::snprintf(out.board_id, sizeof(out.board_id), "EDM-030");
            out.revision_name = "PS5 6nm (CFI-12xx)";
        } else if (std::strncmp(out.model_code, "CFI-11", 6) == 0) {
            out.revision = ConsoleRevision::PS5_FAT_11XX;
            std::snprintf(out.board_id, sizeof(out.board_id), "EDM-020");
            out.revision_name = "PS5 Rev2 (CFI-11xx)";
        } else {
            out.revision = ConsoleRevision::PS5_FAT_10XX;
            std::snprintf(out.board_id, sizeof(out.board_id), "EDM-010");
            out.revision_name = "PS5 Launch (CFI-10xx)";
        }
    }
};

} // namespace hyperhen
