# Changelog - HyperHEN v0.9.6 (C++20 Subsystems & Native Toolbox Bridge)

## Added & Upgraded (0.9.5 -> 0.9.6)
- **Full Kernel + Hypervisor Support (FW 6.00 – 13.60, All PS5 Revisions)**: Dynamic firmware verification via PS5 Payload SDK (`<ps5/kernel.h>`), one-time hardware revision detection (`CFI-10xx` through `CFI-70xx Pro`) cached in `/data/HyperHEN/hw_revision.cache`, safe memory bounds validation, and S3 Rest-Mode suspend/resume lifecycle hooks (`HyperHEN_Cpp_OnEnterRestMode`, `HyperHEN_Cpp_OnResumeRestMode`).
- **6 Native `HyperHEN-Toolbox` Submenus with Master & Auto-Mode Toggles**:
  1. **Qwen AI Assistant**: Real `llama.cpp` inference (`../../third_party/llama.cpp`) with live token streaming, Dual-Model auto-switching (`<= 6 GB` idle model vs. `1.5B` in-game), thermal throttling (`75°C / 82°C`), and daemon RAM protection (`min_free_ram_mb=2000`).
  2. **Cheat Engine AI**: Safe-bounds memory scanner (`Int32`, `Int64`, `Float`, `Exact/Increased/Decreased/Unknown`), value freeze worker, Qwen AI offset/strategy analysis, and `.json` cheat table export (`/data/HyperHEN/cheats/`).
  3. **Daemon Control & Integrated Terminal**: Live status telemetry, `Active / Standby (Smart Eco) / Disabled` modes with safe resource draining, plus a built-in terminal (`help`, `status`, `peek`, `poke`, `inject_hex`, `lua`, `ai`) for direct code/memory injection.
  4. **Audio & MP3 Player**: Background `dr_mp3` + `libSceAudioOut` playback, automatic USB drive scanner (`/mnt/usb0..7`), web stream URL support, output routing (`TV / Headphones / DualSense Speaker`), quality profiles, and 3-band DSP equalizer.
  5. **LED Control**: Independent or synchronized RGB color control (8 presets + custom R/G/B) for **DualSense Controller Lightbar** and **PS5 Console Chassis LED**.
  6. **X-Ray 3D HUD**: Isometric 3D digital motherboard (APU, GDDR6 RAM, I/O) with animated glowing bus traces, thermal glow, cached revision badge, and configurable opacity (`10–100%`), 3D board, trace animation, and scale settings.
