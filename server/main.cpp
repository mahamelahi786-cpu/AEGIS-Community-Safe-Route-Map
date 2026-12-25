#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>

#include "server/admin/config.h"
#include "server/admin/snapshots.h"
#include "server/admin/stats.h"
#include "server/storage/archive.h"
#include "server/admin/settings.h"
#include "server/auth/auth.h"
#include "server/common/json.h"
#include "server/common/timeutil.h"
#include "server/net/http_server.h"
#include "server/net/router.h"
#include "server/storage/banned_names.h"
#include "server/storage/event_index.h"
#include "server/storage/event_log.h"
#include "server/storage/recovery.h"
#include "server/storage/redo_registry.h"
#include "server/hazard/hazard_runtime.h"
#include "server/hazard/hazard_routes.h"
#include "server/hazard/user_event_recovery.h"
#include "server/hazard/map_routes.h"
#include "server/leaderboard/leaderboard.h"
#include "server/hazard/lifecycle_routes.h"
#include "server/places/place_routes.h"
#include "server/hazard/insight_routes.h"
#include "server/hazard/history_routes.h"

static HttpServer* g_server = nullptr;

static void onSignal(int) {
    if (g_server) g_server->stop();
}

int main(int argc, char** argv) {
    int port = 8080;
    std::string origin = "http://localhost:5500";
    std::string dataDir = "data";

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--port" && i + 1 < argc) port = atoi(argv[++i]);
        else if (a == "--origin" && i + 1 < argc) origin = argv[++i];
        else if (a == "--data-dir" && i + 1 < argc) dataDir = argv[++i];
    }

    std::error_code ec;
    std::filesystem::create_directories(dataDir, ec);
    if (ec) {
        std::cerr << "Cannot create data directory " << dataDir << std::endl;
        return 1;
    }

    // 1. Open every file. A wrong header stops the server (data is never deleted).
    std::string err;
    EventLog eventLog;
    UserStore users;
    SessionStore sessions;
    Settings settings;
    BannedNames banned;
    ConfigFile configFile(dataDir + "/config.bin");
    if (!eventLog.open(dataDir + "/events.log", err) ||
        !users.open(dataDir + "/users.bin", err) ||
        !sessions.open(dataDir + "/sessions.bin", err, nowSeconds()) ||
        !banned.open(dataDir + "/banned.bin", err) ||
        !configFile.load(settings, err)) {
        std::cerr << "Startup error: " << err << std::endl;
        return 1;
    }
    if (banned.count() == 0)
        std::cout << "Note: banned.bin is empty. Run: ./build/gen_banned --out " << dataDir << std::endl;

    //open hazard and map files before recovery
    HazardRuntime hazardRuntime(nowSeconds());
    if(!hazardRuntime.open(dataDir, err)){
        std::cerr << "Hazard startup error: " << err << std::endl;
        return 1;
    }
    //2.recovery: drop users without a SIGNUP event, redo events.

    RedoRegistry redo;

    //register hazard events for startup recovery
    registerHazardRedo(redo, hazardRuntime.store);
    //recover both hazard record and report quota
    redo.set(EV_REPORT, [&](const EventRec& event){
        if(!redoHazardEvent(hazardRuntime.store, event)){
            return false;
        }
        return redoReportQuota(users, event);
    });

    //recover confirmation and reporter reputation
    redo.set(EV_CONFIRM, [&](const EventRec& event){
        if(!redoHazardEvent(hazardRuntime.store, event)){
            return false;
        }
        return redoConfirmReputation(users, hazardRuntime.store, event);
    });

    RecoveryReport rep;
    if (!recoverStartup(eventLog, users, redo, rep, err)) {
        std::cerr << "Recovery error: " << err << std::endl;
        return 1;
    }
    std::cout << "Recovery: " << rep.eventsSeen << " events, " << rep.redoApplied << " redone, "
              << rep.skipped << " without redo function, " << rep.redoFailed << " failed, "
              << rep.usersRemoved << " incomplete users removed" << std::endl;


    //stop startup if any event could not be recovered
    if(rep.redoFailed != 0 || rep.eventsSeen != eventLog.lastSeq()){
        std::cerr << "Incomplete event recovery" << std::endl;
        return 1;
    }

    //rebuild hazard structures after recovery
    if(!hazardRuntime.rebuild(settings, nowSeconds(), err, &eventLog)){
        std::cerr << "Hazard rebuild error: " << err << std::endl;
        return 1;
    }

    //3. events.idx: repair, load into the skip list, keep it up to date.
    EventIndex eventIndex;
    if (!eventIndex.open(dataDir + "/events.idx", eventLog, err)) {
        std::cerr << "Startup error: " << err << std::endl;
        return 1;
    }
    eventLog.onAppend = [&eventIndex](const EventRec& e) { eventIndex.onEvent(e); };

    // 4. archive.bin: every block is checked, a broken tail is cut off.
    Archive archive;
    if (!archive.open(dataDir + "/archive.bin", err)) {
        std::cerr << "Startup error: " << err << std::endl;
        return 1;
    }

    Auth auth(users, sessions, eventLog, settings);
    auth.setBanned(&banned);
    AdminConfig adminConfig(auth, configFile, settings, eventLog);
    SnapshotService snapshots(archive, eventLog, settings, auth);
    AdminStats stats(auth, eventLog, users, sessions, banned, archive, dataDir);
    stats.queueDepth = []() { return g_server ? g_server->queueDepth() : (size_t)0; };

    //collect active hazards for snapshots
    snapshots.collectActive = [&](std::vector<HazardRec>& active, std::string& err){
        return collectActiveHazards(hazardRuntime.store, active, err);
    };

    //connect hazard statistics
    stats.hazardsTotal = [&](){
        return hazardRuntime.totalHazards();
    };

    stats.hazardsActive = [&](uint32_t& count, std::string& err){
        return hazardRuntime.activeHazardCount(count, err);
    };
    stats.bloom = &hazardRuntime.bloom;

    const char* adminUser = getenv("AEGIS_ADMIN_USER");
    const char* adminPass = getenv("AEGIS_ADMIN_PASS");
    if (adminUser && adminPass) {
        if (!auth.ensureAdmin(adminUser, adminPass, nowSeconds(), err))
            std::cerr << "Admin account problem: " << err << std::endl;
    } else {
        std::cout << "Note: AEGIS_ADMIN_USER / AEGIS_ADMIN_PASS not set, no admin account" << std::endl;
    }

    //rebuild leaderboard from saved users
    Leaderboard leaderboard;
    if(!leaderboard.rebuild(users, err)){
        std::cerr << "Leaderboard rebuild error: "<< err << std::endl;
        return 1;
    }

    Router router;
    router.add("GET", "/ping", [](const Request&) {
        Response r;
        r.body = JsonWriter().boolean("ok", true).str("message", "pong").finish();
        return r;
    });
    router.add("POST", "/signup", [&](const Request& r) { return auth.signup(r, nowSeconds()); });
    router.add("POST", "/login", [&](const Request& r) { return auth.login(r, nowSeconds()); });
    router.add("POST", "/logout", [&](const Request& r) { return auth.logout(r); });
    //return user details and undo availability
    router.add("GET", "/me", [&](const Request& r){
        return handleMeWithUndo(r, auth, hazardRuntime, settings, nowSeconds());
    });
    router.add("GET", "/admin/config", [&](const Request& r) { return adminConfig.get(r, nowSeconds()); });
    router.add("PUT", "/admin/config", [&](const Request& r) { return adminConfig.put(r, nowSeconds()); });
    router.add("POST", "/admin/archive", [&](const Request& r) { return snapshots.post(r, nowSeconds()); });
    router.add("GET", "/admin/stats", [&](const Request& r) { return stats.get(r, nowSeconds()); });

    //return updated user rankings
    router.add("GET", "/leaderboard", [&](const Request& r){
        UserRec user{};
        Response response;

        if(!auth.authenticate(r, nowSeconds(), user, response)){
            return response;
        }

        std::string leaderboardErr;

        if(!leaderboard.syncUsers(users, leaderboardErr)){
            return hazardReply(500, errorJson("LEADERBOARD_ERROR", leaderboardErr));
        }
        response.body = leaderboard.buildResponse(users, 10);
        if(response.body.find("\"ok\":true") == std::string::npos){
            response.status = 500;
        }
        return response;
    });

    bool runtimeFailed = false;

    //connect hazard report endpoint
    router.add("POST", "/hazard", [&](const Request& r)
    {
        return handleHazardReport(r, auth, users, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //connect hazard report endpoint
    router.add("POST", "/hazard/confirm", [&](const Request& r){
        return handleHazardVote(r, auth, users, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //undo latest eligible hazard report
    router.add("POST", "/hazard/undo", [&](const Request& r){
        return handleHazardUndo(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //remove hazard by admin
    router.add("POST", "/admin/hazard/remove", [&](const Request& r){
        return handleAdminRemoval(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //view recently removed or undone hazards
    router.add("GET", "/admin/recycle", [&](const Request& r){
        return handleRecycleList(r, auth, hazardRuntime, nowSeconds());
    });

    //restore latest recycled hazard
    router.add("POST", "/admin/restore", [&](const Request& r){
        return handleAdminRestore(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return static map structure
    router.add("GET", "/map/static", [&](const Request& r){
        return handleStaticMap(r, auth, hazardRuntime, nowSeconds());
    });

    //return live map state
    router.add("GET", "/map", [&](const Request& r){
        return handleDynamicMap(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return shortest and safest routes
    router.add("GET", "/route", [&](const Request& r){
        return handleRouteRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //search streets and landmarks
    router.add("GET", "/search", [&](const Request& r){
        return handlePlaceSearch(r, auth, hazardRuntime, nowSeconds());
    });

    //return area hierarchy with risk totals
    router.add("GET", "/areas", [&](const Request& r){
        return handleAreasRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return nearby hazards using BFS
    router.add("GET", "/nearby", [&](const Request& r){
        return handleNearbyRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return highest risk zones using max heap
    router.add("GET", "/hotzones", [&](const Request& r){
        return handleHotZonesRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return dangerous streets using merge sort
    router.add("GET", "/danger", [&](const Request& r){
        return handleDangerRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return sorted active hazards
    router.add("GET", "/hazards", [&](const Request& r){
        return handleHazardsRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return hazard details and history
    router.add("GET", "/hazard", [&](const Request& r){
        return handleHazardDetailsRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });

    //return user's reports and votes
    router.add("GET", "/me/history", [&](const Request& r){
        return handleUserHistoryRequest(r, auth, hazardRuntime, eventLog, settings, nowSeconds(), runtimeFailed);
    });


    //update risks when admin changes settings
    adminConfig.onChanged = [&](){
        std::string riskErr;
        if(!hazardRuntime.refreshRisk(settings, nowSeconds(), riskErr)){
            runtimeFailed = true;
            std::cerr << "Risk refresh failed: " << riskErr << std::endl;
        }
    };

    //process automatic expiry and day or night changes
    std::function<void(int64_t)> onTick = [&](int64_t now){
        int expiredCount = 0;
        std::string tickErr;
        if(!hazardRuntime.tick(eventLog, settings, now, expiredCount, tickErr)){
            runtimeFailed = true;
            std::cerr << "Hazard tick failed: " << tickErr << std::endl;
        }
    };

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, onSignal);
    signal(SIGTERM, onSignal);

        HttpServer server(port, origin, [&](const Request& r){
        if(runtimeFailed){
            Response response;
            response.status = 503;
            response.body = errorJson("RECOVERY_REQUIRED", "Server requires restart and recovery");
            return response;
        }
        if(r.method == "TICK"){
            int64_t now = nowSeconds();
            auth.tick(now);
            if(onTick) onTick(now);
            if(!runtimeFailed){
                snapshots.tick(now);
            }

            return Response();
        }

        Response response = router.dispatch(r);

        if(runtimeFailed){
            response.status = 500;
            response.body = errorJson("RECOVERY_REQUIRED", "Runtime update failed; restart required");
        }

        return response;
    });

    g_server = &server;
    std::cout << "AEGIS server on port " << port << ", origin " << origin << ", data dir " << dataDir << std::endl;
    return server.run();
}
