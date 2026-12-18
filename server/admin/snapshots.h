#pragma once
#include <functional>
#include <string>
#include <vector>

#include "server/admin/settings.h"
#include "server/auth/auth.h"
#include "server/common/json.h"
#include "server/storage/archive.h"
#include "server/storage/event_log.h"

// Makes snapshots of all active hazards: every N events (setting snapshotEvery,
// checked by the 10 s tick) and on the admin button (POST /admin/archive).
class SnapshotService {
public:
    SnapshotService(Archive& archive, EventLog& log, const Settings& settings, Auth& auth)
        : archive_(archive), log_(log), st_(settings), auth_(auth) {}

    // Partner B sets this: returns a copy of every ACTIVE hazard record.
    std::function<std::vector<HazardRec>()> collectActive;

    std::string lastError;

    bool take(int64_t now, SnapshotInfo& info, std::string& err) {
        if (!collectActive) {
            err = "Hazard data is not connected yet";
            return false;
        }
        // One worker thread: no event can arrive between these two lines.
        std::vector<HazardRec> items = collectActive();
        return archive_.write(items, now, log_.lastSeq(), info, err);
    }

    // Called from the 10 s tick.
    void tick(int64_t now) {
        if (!collectActive) return;
        int64_t every = st_.get(CFG_SNAPSHOT_EVERY);
        if (every <= 0) return;
        if ((int64_t)log_.lastSeq() < (int64_t)archive_.lastSnapshotSeq() + every) return;
        SnapshotInfo info;
        std::string err;
        if (!take(now, info, err)) lastError = err;
    }

    // POST /admin/archive
    Response post(const Request& req, int64_t now) {
        UserRec admin;
        Response err;
        if (!auth_.authenticateAdmin(req, now, admin, err)) return err;
        if (!collectActive) return reply(503, errorJson("NOT_READY", "Hazard data is not connected yet"));
        SnapshotInfo info;
        std::string e;
        if (!take(now, info, e)) return reply(500, errorJson("ARCHIVE_ERROR", e));
        return reply(200, JsonWriter()
                              .boolean("ok", true)
                              .num("block", info.block)
                              .num("items", info.items)
                              .num("originalBytes", info.origBytes)
                              .num("blockBytes", info.blockBytes)
                              .num("savedPercent", info.savedPercent)
                              .num("lastSeq", info.lastSeq)
                              .boolean("ratioMeaningful", info.items >= 100)
                              .finish());
    }

private:
    static Response reply(int status, const std::string& body) {
        Response r;
        r.status = status;
        r.body = body;
        return r;
    }

    Archive& archive_;
    EventLog& log_;
    const Settings& st_;
    Auth& auth_;
};
