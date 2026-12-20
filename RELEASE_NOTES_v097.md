Release Notes — HyperHEN v0.9.7


🚀 What's New in v0.9.7 (DualSense Voice-Autopilot & Hardening)


🎙️ Voice-to-Cheat Autopilot & ShellUI Bridge

• DualSense Voice Trigger: Press L1 + R1 + Square to route live voice transcripts directly to the cheat engine, audio/LED subsystems, telemetry, or local AI assistant.
• Live Voice & Text Controls: Supports instant toggling (toggle / umschalten) and original-byte memory rollback (undo / restore / rückgängig).
• Atomic Cheat Auto-Save: Automatically detects the active game's TITLE_ID and saves verified cheats atomically to /data/HyperHEN/cheats/<TITLE_ID>_voice.json for seamless background daemon loading.
• Full Localization: Integrated into the ShellUI Toolbox with translations across all 28 supported locales.

🛡️ 3-Stage Userland Memory Protection

• Zero-Blind-Write Guard: Enforces strict userland memory bounds (0x400000 – 0x7FFFFFFFFFFF), pointer alignment checks, 4 KB page-boundary validation, and thread-safe mutex locking before any memory patch is applied.

🧠 PS5 Pro Model Tiering & In-Game Guard

• Dual-Path GGUF Lookup: Automatically scans both /data/HyperHEN/models/ and legacy /data/Hyper/models/.
• Hardware-Aware Scaling: Supports 7B models when idle and 3B models during gameplay on PS5 Pro (CFI-70xx/71xx), with automatic 1.5B / 0.5B fallback on standard PS5 consoles.
• In-Game Small Model Guard: Forces compact models whenever a game process is active to eliminate out-of-memory crashes and black screens.

🛠️ Diagnostics & Per-Title Profiles (Phase 2)

• Diagnostics Analyzer: Built-in crash log inspection and saved cheat address verification.
• Title Profile Manager: Automatically saves and restores per-game LED and subsystem configurations in /data/HyperHEN/profiles/<TITLE_ID>.ini.

📦 Foundation Included from v0.9.6

• Native C++ core subsystems architecture replacing legacy wrappers for improved stability, hardware telemetry, and lower memory overhead.
