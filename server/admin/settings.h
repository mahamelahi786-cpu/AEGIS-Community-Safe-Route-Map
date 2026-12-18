#pragma once
#include <cstdint>
#include "server/common/records.h"

// The 14 live settings (slots as in the ConfigSlot enum).
// For now only defaults; A10 will load and save them from config.bin.
struct Settings {
    int32_t v[16];

    Settings() { setDefaults(); }

    void setDefaults() {
        for (int i = 0; i < 16; i++) v[i] = 0;
        v[CFG_REPORTS_X] = 5;
        v[CFG_WINDOW_MIN] = 60;
        v[CFG_EXPIRY_HOURS] = 48;
        v[CFG_MIN_CONFIRMS] = 2;
        v[CFG_NIGHT_MULT] = 15;
        v[CFG_NIGHT_START] = 20;
        v[CFG_NIGHT_END] = 6;
        v[CFG_RISK_THRESH] = 6;
        v[CFG_MAX_SEVERITY] = 5;
        v[CFG_REFRESH_SEC] = 2;
        v[CFG_LOCK_MODE] = 0;
        v[CFG_SNAPSHOT_EVERY] = 100;
        v[CFG_UTC_OFFSET] = 5;
        v[CFG_SESSION_HOURS] = 12;
    }

    int32_t get(ConfigSlot s) const { return v[s]; }
};
