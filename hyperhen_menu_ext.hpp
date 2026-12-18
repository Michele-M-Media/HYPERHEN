#pragma once
#include <cstdint>
#include <cstddef>

namespace HyperHEN::IPC {

constexpr const char* IPC_SOCKET_PATH = "/system_tmp/onionhen/ipc/hyperhen_ipc";
constexpr const char* DAEMON_PID_PATH = "/system_tmp/onionhen/daemon.pid";
constexpr uint32_t IPC_MAGIC          = 0x48485639; // "HHV9"
constexpr uint16_t IPC_VERSION        = 0x0095;
constexpr size_t   IPC_MAX_PAYLOAD    = 4096;

enum class Opcode : uint32_t {
    // Daemon Manager & Root CLI (0x48480011 - 0x48480014)
    DAEMON_PING             = 0x48480011,
    DAEMON_STATUS_QUERY     = 0x48480012,
    DAEMON_RESTART_SAFE     = 0x48480013,
    ROOT_CLI_EXEC           = 0x48480014,

    // Qwen Dual-Brain AI & Hardware Tuning (0x48480015 - 0x48480018)
    QWEN_CLI_QUERY          = 0x48480015,
    QWEN_SET_MODE           = 0x48480016,
    QWEN_UNLOAD_NOW         = 0x48480017,
    HW_SET_THERMAL_GUARD    = 0x48480018,

    // 3D X-Ray Telemetry HUD & Auto-Pause (0x48480019 - 0x4848001B)
    TELEMETRY_GET_SNAPSHOT  = 0x48480019,
    GAME_AUTOPAUSE_TOGGLE   = 0x4848001A,
    GAME_FORCE_RESUME       = 0x4848001B,

    // MP3 Submenu & Dual-Audio Routing (0x4848001C - 0x48480021)
    MP3_PLAY_FILE           = 0x4848001C,
    MP3_PAUSE_RESUME        = 0x4848001D,
    MP3_STOP                = 0x4848001E,
    MP3_NEXT_FAVORITE       = 0x4848001F,
    AUDIO_SET_ROUTE         = 0x48480020, // 0 = TV MAIN, 1 = DualSense PADSPK, 2 = Dual
    AUDIO_SET_VOLUME        = 0x48480021,

    // LED / Lightbar RGB & DualSense Pro Controls (0x48480022 - 0x48480025)
    LED_SET_RGB             = 0x48480022,
    LED_SET_STATUS_SYNC     = 0x48480023,
    DUALSENSE_SET_TRIGGERS  = 0x48480024,
    DUALSENSE_SWIPE_BIND    = 0x48480025,

    // Lua Sandbox Port 9026 Control (0x48480026 - 0x48480027)
    LUA_SANDBOX_TOGGLE      = 0x48480026,
    LUA_SANDBOX_EXEC        = 0x48480027
};

#pragma pack(push, 1)
struct PacketHeader {
    uint32_t magic;       // Must equal IPC_MAGIC (0x48485639)
    uint16_t version;     // IPC_VERSION (0x0095)
    uint16_t flags;       // 0 = Request, 1 = Response OK, 2 = Response Error
    uint32_t opcode;      // Opcode enum
    uint32_t payload_len; // Byte size following header (<= IPC_MAX_PAYLOAD)
};

struct TelemetrySnapshot {
    float cpu_temp_c;
    float soc_power_w;
    uint32_t free_ram_mb;
    uint32_t total_ram_mb;
    uint8_t core_load[8];      // Cores 0-3 Game, Cores 4-7 Daemon (0xF0)
    uint8_t gddr6_activity[8]; // 8 GDDR6 modules
    uint8_t game_active;
    uint8_t game_paused;
    uint8_t qwen_loaded;
    uint8_t qwen_active_billions; // 0, 1 (1.5B), 7, or 14
    uint8_t thermal_throttled;
    char active_title_id[16];  // e.g., "PPSA01234" or "CUSA03492"
};
#pragma pack(pop)

inline bool ValidateHeader(const PacketHeader& hdr) {
    return hdr.magic == IPC_MAGIC &&
           hdr.version == IPC_VERSION &&
           hdr.payload_len <= IPC_MAX_PAYLOAD;
}

} // namespace HyperHEN::IPC
