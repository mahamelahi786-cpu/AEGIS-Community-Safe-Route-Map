#pragma once
#include <filesystem>
#include <functional>
#include <string>

#include "server/auth/auth.h"
#include "server/common/json.h"
#include "server/ds/bloom.h"
#include "server/storage/archive.h"
#include "server/storage/banned_names.h"
#include "server/storage/event_log.h"

//GET /admin/stats (admin only): queue depth, counts, Bloom filter numbers,
//compression numbers of the newest snapshot and the size of every data file.
class AdminStats {
public:
    AdminStats(Auth& auth, EventLog& log, UserStore& users, SessionStore& sessions, BannedNames& banned, Archive& archive, const std::string& dataDir) : auth_(auth), log_(log), users_(users), sessions_(sessions), banned_(banned), archive_(archive), dir_(dataDir) {}

    //Hooks (Partner B and main.cpp fill these in; empty ones report 0).
    std::function<size_t()> queueDepth;
    std::function<uint32_t()> hazardsTotal;   //every hazard ever reported
    std::function<bool(uint32_t&, std::string&)> hazardsActive;
    CountingBloom* bloom = nullptr;

    Response get(const Request& req, int64_t now) {
        UserRec admin;
        Response err;
        if (!auth_.authenticateAdmin(req, now, admin, err)) return err;

        uint32_t activeCount = 0;
        std::string hazardErr;

        if(hazardsActive && !hazardsActive(activeCount, hazardErr)){
            return reply(500, errorJson("STORAGE_ERROR", hazardErr));
        }
        JsonWriter hz;
        hz.num("total", hazardsTotal ? hazardsTotal() : 0);
        hz.num("active", activeCount);

        JsonWriter bl;
        bl.num("positives", bloom ? (long long)bloom->positives : 0);
        bl.num("realDuplicates", bloom ? (long long)bloom->realDuplicates : 0);
        bl.num("falsePositives", bloom ? (long long)bloom->falsePositives : 0);

        JsonWriter bn;
        bn.num("count", banned_.count());
        bn.num("bloomNo", (long long)banned_.bloomNo);
        bn.num("diskLookups", (long long)banned_.diskLookups);
        bn.num("found", (long long)banned_.found);

        // Ratio is only meaningful with 100+ hazards (tiny tables are bigger than the data).
        JsonWriter cp;
        cp.num("snapshots", archive_.count());
        SnapshotInfo s;
        if (archive_.count() > 0 && archive_.metaOf(archive_.count() - 1, s)) {
            cp.num("lastItems", s.items);
            cp.num("originalBytes", s.origBytes);
            cp.num("blockBytes", s.blockBytes);
            cp.num("savedPercent", s.savedPercent);
            cp.num("lastSeq", s.lastSeq);
            cp.num("snapTime", s.snapTime);
            cp.boolean("ratioMeaningful", s.items >= 100);
        } else {
            cp.boolean("ratioMeaningful", false);
        }

        static const char* files[] = {"users.bin", "sessions.bin", "hazards.bin", "map.bin",
                                      "places.bin", "config.bin", "events.log", "events.idx",
                                      "archive.bin", "banned.bin"};
        JsonWriter fs;
        for (const char* f : files) {
            std::error_code ec;
            uint64_t size = std::filesystem::file_size(dir_ + "/" + f, ec);
            fs.num(f, ec ? 0 : (long long)size);
        }

        return reply(200, JsonWriter()
                              .boolean("ok", true)
                              .num("queueDepth", queueDepth ? (long long)queueDepth() : 0)
                              .num("users", users_.count())
                              .num("sessions", (long long)sessions_.liveCount())
                              .raw("hazards", hz.finish())
                              .num("events", log_.lastSeq())
                              .raw("bloom", bl.finish())
                              .raw("bannedNames", bn.finish())
                              .raw("compression", cp.finish())
                              .raw("fileSizes", fs.finish())
                              .finish());
    }

private:
    static Response reply(int status, const std::string& body) {
        Response r;
        r.status = status;
        r.body = body;
        return r;
    }

    Auth& auth_;
    EventLog& log_;
    UserStore& users_;
    SessionStore& sessions_;
    BannedNames& banned_;
    Archive& archive_;
    std::string dir_;
};
