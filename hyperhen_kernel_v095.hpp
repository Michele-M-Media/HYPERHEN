#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <vector>

namespace HyperHEN::Kernel {

// Firmware Offsets & RVAs
#if defined(FW_1423)
    constexpr const char* TARGET_FW_STR   = "14.23";
    constexpr uintptr_t RVA_SYSENT_BASE   = 0x00000000; // Pending 14.23 kernel dump verification
    constexpr uintptr_t RVA_NOSYS_HANDLER = 0x00000000; // Pending 14.23 kernel dump verification
    constexpr bool HAS_VERIFIED_OFFSETS   = false;
#else // Default: FW 13.60 (Michele's primary target)
    #ifndef FW_1360
        #define FW_1360
    #endif
    constexpr const char* TARGET_FW_STR   = "13.60";
    constexpr uintptr_t RVA_SYSENT_BASE   = 0x00E6E5C0;
    constexpr uintptr_t RVA_NOSYS_HANDLER = 0x00265760;
    constexpr bool HAS_VERIFIED_OFFSETS   = true;
#endif

struct DynamicSymbols {
    uintptr_t kernel_base = 0;
    uintptr_t allproc     = 0;
    uintptr_t prison0     = 0;
    uintptr_t rootvnode   = 0;
    bool resolved         = false;
};

// Hypervisor-safe Data-Only Read/Write Primitives (NO CR0.WP bit-flipping)
using KernelReadFn  = bool (*)(uintptr_t kaddr, void* uaddr, size_t len);
using KernelWriteFn = bool (*)(uintptr_t kaddr, const void* uaddr, size_t len);

class KernelBridge {
public:
    KernelReadFn  kread  = nullptr;
    KernelWriteFn kwrite = nullptr;
    DynamicSymbols syms{};

    void InitPrimitives(KernelReadFn read_fn, KernelWriteFn write_fn, uintptr_t kbase) {
        kread = read_fn;
        kwrite = write_fn;
        syms.kernel_base = kbase;
    }

    // Safe data-only copyin wrapper (never touches CR0.WP to prevent HV panic)
    bool kernel_copyin(const void* src, uintptr_t kdst, size_t len) const {
        if (!kwrite || !src || kdst == 0 || len == 0) return false;
        return kwrite(kdst, src, len);
    }

    bool kernel_copyout(uintptr_t ksrc, void* dst, size_t len) const {
        if (!kread || !dst || ksrc == 0 || len == 0) return false;
        return kread(ksrc, dst, len);
    }

    // 6-Byte x86-64 safe return-stub patch (mov eax, val; ret) for data/JIT-safe hooks
    bool WriteReturnStub6(uintptr_t target_addr, uint32_t ret_val) const {
        uint8_t stub[6] = {
            0xB8,
            static_cast<uint8_t>(ret_val & 0xFF),
            static_cast<uint8_t>((ret_val >> 8) & 0xFF),
            static_cast<uint8_t>((ret_val >> 16) & 0xFF),
            static_cast<uint8_t>((ret_val >> 24) & 0xFF),
            0xC3
        };
        return kernel_copyin(stub, target_addr, sizeof(stub));
    }

    // AOB Pattern Scanner (supports wildcard -1 / 0x100)
    static uintptr_t ScanAOB(const uint8_t* buffer, size_t buf_size, const std::vector<int>& pattern) {
        if (!buffer || pattern.empty() || buf_size < pattern.size()) return 0;
        const size_t pat_len = pattern.size();
        for (size_t i = 0; i <= buf_size - pat_len; ++i) {
            bool match = true;
            for (size_t j = 0; j < pat_len; ++j) {
                if (pattern[j] >= 0 && buffer[i + j] != static_cast<uint8_t>(pattern[j])) {
                    match = false;
                    break;
                }
            }
            if (match) return i;
        }
        return 0;
    }

    // Dynamic SDK / Kernel Symbol Resolver (allproc, prison0, rootvnode)
    bool ResolveDynamicSymbols(uintptr_t sym_allproc, uintptr_t sym_prison0, uintptr_t sym_rootvnode) {
        if (syms.kernel_base == 0) return false;
        syms.allproc   = sym_allproc;
        syms.prison0   = sym_prison0;
        syms.rootvnode = sym_rootvnode;
        syms.resolved  = (syms.allproc != 0 && syms.prison0 != 0 && syms.rootvnode != 0);
        return syms.resolved;
    }
};

} // namespace HyperHEN::Kernel
