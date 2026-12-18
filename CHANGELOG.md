# HyperHEN v0.9.5 — Hardened Subsystems, Dual-Brain AI & 3D X-Ray Telemetry HUD

## Overview
This release introduces a hardened Ring-3 background daemon, Hypervisor-safe kernel data primitives, context-aware Dual-Brain Qwen 2.5 Coder orchestration, hardware thermal/RAM protection guards, and a real-time 3D Cybernetic X-Ray ImGui HUD.

## What's New in v0.9.5

### 1. Hypervisor-Safe Kernel Primitives & Firmware Abstraction (`hyperhen_kernel_v095.hpp`)
- Added compile-time firmware switches (`-DFW_1360` default, `-DFW_1423` staging).
- Verified FW 13.60 RVAs (`sysent_base = 0x00E6E5C0`, `nosys_handler = 0x00265760`) and dynamic SDK symbol resolution (`allproc`, `prison0`, `rootvnode`).
- Enforced Hypervisor-safe data-only writes (`kernel_copyin` + 6-byte x86-64 return stubs) with **zero `CR0.WP` bit-flipping** and built-in AOB pattern scanning.

### 2. Ring-3 Daemon, Dual-Audio & Process Auto-Pause (`hyperhen_subsystems_v095.hpp/.cpp`)
- **CPU Core Isolation:** Pinned daemon threads strictly to Zen 2 cores 4–7 (`0xF0` affinity mask) so game cores 0–3 remain untouched.
- **Process & Lifecycle Safety:** PID lockfile (`/system_tmp/onionhen/daemon.pid`), socket `unlink()` cleanup, live `sysctl` (`kinfo_proc`) detection for `PPSA`/`CUSA` titles with `SIGSTOP`/`SIGCONT` Auto-Pause and emergency game resume on daemon exit.
- **Dual-Audio & MP3 Engine:** Integrated `dr_mp3.h` decoder + `/data/HyperHEN/favorites.m3u` playlist support routed to `SCE_AUDIO_OUT_PORT_TYPE_MAIN` (TV Stereo) and/or `SCE_AUDIO_OUT_PORT_TYPE_PADSPK` (DualSense Mono downmix).
- **Lua 5.4 Sandbox Listener:** Localhost TCP listener on port `9026`.

### 3. Hardware Protection & Dual-Brain Qwen AI (`hyperhen_qwen_brain.hpp`)
- **In-Game Mode:** Locks Qwen 2.5 Coder `1.5B Q4_K_M` (`n_ctx=512`, 2 CPU threads, **0 RDNA-2 GPU layers**) for low-overhead memory/AOB/x86-64 cheat assistance.
- **Home Menu / XMB Mode:** Scales up to 4 Zen 2 threads, 16 RDNA-2 GPU layers, `n_ctx=2048`, and dynamic RAM-based model selection (`14B` >= 9600 MB free, `7B` >= 5400 MB, `1.5B` fallback).
- **2-Second Watchdog:** Live `vm.stats.vm.v_free_count` RAM guard (2000 MB floor), 60s idle auto-unload, thermal throttling at `75°C`, and emergency AI cutoff at `82°C`.

### 4. IPC Framing, Config Parser & 3D X-Ray HUD (`hyperhen_menu_ext.hpp`, `hyperhen_config.hpp`, `hyperhen_settings_ui.hpp`, `hyperhen_xray_hud_render.hpp`)
- Strict binary IPC framing (`Magic 0x48485639`, Opcodes `0x48480011`–`0x48480027`).
- Crash-safe `SafeStoi` INI parser and auto-generator for `/data/HyperHEN/config.ini`.
- ImGui 4-tab settings interface and real-time 3D Cybernetic X-Ray HUD visualizing Zen 2 core loads, GDDR6 memory pulses, blower RPM, and the 2000 MB RAM guard threshold.

## Build & Linker Notes (`Makefile` / `CMakeLists.txt`)
- **Sources:** Add `src/hyperhen_subsystems_v095.cpp` (place `dr_mp3.h` in `src/`).
- **CXXFLAGS:** `-std=c++20 -O2 -Wall -DFW_1360` (or `-DFW_1423` for 14.23 userland testing).
- **LDFLAGS:** `-lSceAudioOut -lScePad -lSceUserService -lpthread`
