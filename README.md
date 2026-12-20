<p align="center">
  <img src="assets/logo.png" alt="HyperHEN" height="128" width="128"/>
</p>

<p align="center">
  <b>HyperHEN</b><br/>
  An all-in-one HEN and Toolbox for PlayStation 5
</p>

<p align="center">
  <b><a href="#features">Features</a></b>
  ·
  <b><a href="#hyper--local-voice-assistant-beta">Hyper</a></b>
  ·
  <b><a href="#run">Run</a></b>
  ·
  <b><a href="#build">Build</a></b>
  ·
  <b><a href="#configuration">Configuration</a></b>
  ·
  <b><a href="docs/COMPONENTS_AND_TECHNICAL_OVERVIEW.md">Technical overview</a></b>
  ·
  <b><a href="#credits">Credits</a></b>
</p>

---

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="license"/></a>
  <img src="https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&logo=playstation" alt="PlayStation 5"/>
  <img src="https://img.shields.io/badge/C-00599C?style=flat&logo=c&logoColor=white" alt="C"/>
  <img src="https://img.shields.io/badge/C++-00599C?style=flat&logo=cplusplus&logoColor=white" alt="C++"/>
  <img src="https://img.shields.io/badge/Build-CMake-064F8C?style=flat&logo=cmake" alt="CMake"/>
</p>

<p align="center">
  HyperHEN is a modular payload stack for the PS5. One entry ELF prepares
  the system, injects a ShellUI Toolbox,<br/>and then runs overlays, cheats,
  payloads, and background services.
</p>


What's new in 0.9.7

• DualSense Voice-to-Cheat Autopilot: press L1 + R1 + □ to route voice commands directly to the cheat engine, audio/LED controls, telemetry, or local AI, with live toggle (toggle / umschalten) and original-byte rollback (undo / restore / rückgängig).
• 3-stage Userland Memory Guard & atomic auto-save: validates userland address bounds, pointer alignment, 4 KB page boundaries, and mutex locks before patching, and saves working cheats automatically to /data/HyperHEN/cheats/<TITLE_ID>_voice.json.
• PS5 Pro model tiering & In-Game Guard: resolves GGUF files across /data/HyperHEN/models/ and /data/Hyper/models/, scales 7B (idle) / 3B (in-game) on PS5 Pro (1.5B / 0.5B fallback on base PS5), and forces compact models while a game is running.
• ShellUI & 28-locale i18n: adds Toolbox controls and full translations across all 28 supported languages, plus built-in crash-log diagnostics and per-title .ini profiles.
• 0.9.6 C++ subsystems foundation: builds on the native C++ subsystems refactor for improved runtime stability and hardware telemetry.
