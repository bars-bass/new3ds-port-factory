#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PORT_UPDATER_TOOL_NAME "New 3DS Port Factory"
#define PORT_UPDATER_TOOL_URL  "bars-bass.github.io/new3ds-port-factory"
#define PORT_UPDATER_DEFAULT_URL "https://bars-bass.github.io/new3ds-port-factory/updates.json"

typedef struct {
    const char* game_id;        /* "xxl", "xxl2", "olympic", "gt4", "burnout3" */
    const char* game_title;     /* Display name, e.g. "Gran Turismo 4" */
    const char* port_version;   /* Semver string, e.g. "1.0.0" */
    int         port_build;     /* Monotonic build number, e.g. 100 */
    uint64_t    title_id;       /* 64-bit 3DS Title ID, e.g. 0x000400000FB3A400ull */
    const char* data_dir;       /* Per-game SD dir, e.g. "sdmc:/3ds/gt4" */
    const char* default_url;    /* NULL -> PORT_UPDATER_DEFAULT_URL */
    const char* tool_name;      /* NULL -> PORT_UPDATER_TOOL_NAME */
    const char* tool_url;       /* NULL -> PORT_UPDATER_TOOL_URL */
    int         skip_check;     /* Non-zero in headless autotests (overridden by update_test.txt) */
} PortUpdaterCfg;

/*
 * Run startup splash ("Ported with New 3DS Port Factory") and optional Wi-Fi update check.
 * Call right after gfxInitDefault() and BEFORE C3D_Init() / main game heap allocations.
 * Frees all temporary socket/TLS buffers before returning.
 *
 * Returns 1 if a Luma3DS patch was installed and app relaunch was requested (caller should exit),
 * or 0 to continue launching the game normally.
 */
int port_updater_run(const PortUpdaterCfg* cfg);

#ifdef __cplusplus
}
#endif
