#pragma once
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>

#include "server/admin/settings.h"
#include "server/auth/auth.h"
#include "server/common/event_types.h"
#include "server/common/json.h"
#include "server/common/records.h"
#include "server/storage/event_log.h"
#include "server/storage/fixed_file.h"

// One row per live setting: JSON name, config.bin slot, allowed range, default.
struct SettingInfo {
    const char* name;
    int slot;
    int32_t minV;
    int32_t maxV;
    int32_t def;
};

static const int SETTING_COUNT = 14;

inline const SettingInfo* settingTable() {
    static const SettingInfo table[SETTING_COUNT] = {
        {"reportsX",         CFG_REPORTS_X,       1,   100,   5},
        {"windowMinutes",    CFG_WINDOW_MIN,      1,   1440,  60},
        {"expiryHours",      CFG_EXPIRY_HOURS,    1,   720,   48},
        {"minConfirmations", CFG_MIN_CONFIRMS,    1,   10,    2},
        {"nightMultiplier",  CFG_NIGHT_MULT,      10,  50,    15},
        {"nightStart",       CFG_NIGHT_START,     0,   23,    20},
        {"nightEnd",         CFG_NIGHT_END,       0,   23,    6},
        {"riskThreshold",    CFG_RISK_THRESH,     1,   50,    6},
        {"maxSeverity",      CFG_MAX_SEVERITY,    1,   10,    5},
        {"refreshSeconds",   CFG_REFRESH_SEC,     1,   3,     2},
        {"lockMode",         CFG_LOCK_MODE,       0,   1,     0},
        {"snapshotEvery",    CFG_SNAPSHOT_EVERY,  10,  10000, 100},
        {"utcOffsetHours",   CFG_UTC_OFFSET,      -12, 14,    5},
        {"sessionHours",     CFG_SESSION_HOURS,   1,   168,   12},
    };
    return table;
}

// Checks every setting against its range. why names the first bad one.
inline bool settingsValid(const Settings& s, std::string& why) {
    const SettingInfo* t = settingTable();
    for (int i = 0; i < SETTING_COUNT; i++) {
        int32_t v = s.v[t[i].slot];
        if (v < t[i].minV || v > t[i].maxV) {
            why = std::string(t[i].name) + " must be between " + std::to_string(t[i].minV) +
                  " and " + std::to_string(t[i].maxV);
            return false;
        }
    }
    return true;
}

// Lock mode: while it is on, every changing request from a non-admin is refused.
inline bool lockBlocks(const Settings& s, const UserRec& user, Response& err) {
    if (s.get(CFG_LOCK_MODE) == 1 && user.role != 1) {
        err.status = 423;
        err.body = errorJson("LOCKED", "AEGIS is read-only for moderation.");
        return true;
    }
    return false;
}

// config.bin: header + one 64-byte record with the 16 settings.
// Saving is all or nothing: write config.tmp, then rename it over config.bin.
class ConfigFile {
public:
    explicit ConfigFile(const std::string& path) : path_(path) {}

    // Loads the settings. Creates the file with defaults if it does not exist.
    // A file with a bad header or an out-of-range value is refused (never deleted).
    bool load(Settings& out, std::string& err) {
        std::error_code ec;
        if (!std::filesystem::exists(path_, ec)) {
            Settings defaults;
            if (!save(defaults, err)) return false;
            out = defaults;
            return true;
        }
        FixedFile<ConfigRec> f;
        if (!f.open(path_, err)) return false;
        if (f.count() != 1) {
            err = path_ + ": expected exactly one config record";
            return false;
        }
        ConfigRec r;
        if (!f.read(0, r)) {
            err = path_ + ": cannot read the config record";
            return false;
        }
        Settings s;
        for (int i = 0; i < 16; i++) s.v[i] = r.slot[i];
        std::string why;
        if (!settingsValid(s, why)) {
            err = path_ + ": " + why;
            return false;
        }
        out = s;
        return true;
    }

    bool save(const Settings& s, std::string& err) {
        namespace fs = std::filesystem;
        std::string tmp = fs::path(path_).replace_filename("config.tmp").string();
        std::error_code ec;
        fs::remove(tmp, ec);
        {
            FixedFile<ConfigRec> f;
            if (!f.open(tmp, err)) return false;
            ConfigRec r;
            for (int i = 0; i < 16; i++) r.slot[i] = s.v[i];
            if (!f.append(r)) {
                err = "cannot write " + tmp;
                return false;
            }
        }  // file is closed here
        fs::rename(tmp, path_, ec);
        if (ec) {
            err = "cannot replace " + path_;
            return false;
        }
        return true;
    }

private:
    std::string path_;
};

// GET and PUT /admin/config (admin only).
class AdminConfig {
public:
    AdminConfig(Auth& auth, ConfigFile& file, Settings& settings, EventLog& log)
        : auth_(auth), file_(file), st_(settings), log_(log) {}

    // Partner B hooks in here: recompute risks, clusters and totals.
    std::function<void()> onChanged;

    Response get(const Request& req, int64_t now) {
        UserRec admin;
        Response err;
        if (!auth_.authenticateAdmin(req, now, admin, err)) return err;
        return reply(200, describe());
    }

    Response put(const Request& req, int64_t now) {
        UserRec admin;
        Response err;
        if (!auth_.authenticateAdmin(req, now, admin, err)) return err;

        FlatJson j;
        if (!j.parse(req.body))
            return reply(400, errorJson("BAD_JSON", "Request body must be a flat JSON object"));
        std::vector<std::string> keys = j.keys();
        if (keys.empty())
            return reply(400, errorJson("BAD_INPUT", "Send at least one setting"));

        // Check everything first. Any problem: answer 400 and change nothing.
        const SettingInfo* t = settingTable();
        Settings next = st_;
        int changed = 0;
        for (const std::string& key : keys) {
            int idx = -1;
            for (int i = 0; i < SETTING_COUNT; i++)
                if (key == t[i].name) idx = i;
            if (idx < 0)
                return reply(400, errorJson("UNKNOWN_SETTING", "Unknown setting: " + key));
            long long v = 0;
            if (!j.getInt(key, v))
                return reply(400, errorJson("BAD_VALUE", key + " must be a whole number"));
            if (v < t[idx].minV || v > t[idx].maxV)
                return reply(400, errorJson("OUT_OF_RANGE",
                    key + " must be between " + std::to_string(t[idx].minV) + " and " +
                    std::to_string(t[idx].maxV)));
            if (next.v[t[idx].slot] != (int32_t)v) changed++;
            next.v[t[idx].slot] = (int32_t)v;
        }

        if (changed == 0) return reply(200, describe());

        // Save the file first, then the event, then switch the live settings.
        std::string serr;
        if (!file_.save(next, serr))
            return reply(500, errorJson("STORAGE_ERROR", "Could not save the settings"));
        EventRec e;
        std::memset(&e, 0, sizeof e);
        e.evType = EV_CONFIG_CHANGED;
        e.actorId = admin.id;
        e.valueA = changed;
        if (log_.append(e, now) == 0)
            return reply(500, errorJson("STORAGE_ERROR", "Could not record the change"));
        st_ = next;
        if (onChanged) onChanged();
        return reply(200, describe());
    }

private:
    static Response reply(int status, const std::string& body) {
        Response r;
        r.status = status;
        r.body = body;
        return r;
    }

    std::string describe() const {
        const SettingInfo* t = settingTable();
        JsonWriter values, ranges;
        for (int i = 0; i < SETTING_COUNT; i++) {
            values.num(t[i].name, st_.v[t[i].slot]);
            ranges.raw(t[i].name, JsonWriter()
                                      .num("min", t[i].minV)
                                      .num("max", t[i].maxV)
                                      .num("default", t[i].def)
                                      .finish());
        }
        return JsonWriter()
            .boolean("ok", true)
            .raw("settings", values.finish())
            .raw("ranges", ranges.finish())
            .finish();
    }

    Auth& auth_;
    ConfigFile& file_;
    Settings& st_;
    EventLog& log_;
};
