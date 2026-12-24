#pragma once
#include <algorithm>
#include <limits>
#include "server/hazard/hazard_routes.h"

//read and validate hazard ID from request
inline bool readLifecycleId(const Request& request, uint32_t& id){
    FlatJson json;
    long long value;

    if(!json.parse(request.body) || !json.getInt("id", value)){
        return false;
    }

    if(value <= 0 || value > std::numeric_limits<uint32_t>::max()){
        return false;
    }

    id = static_cast<uint32_t>(value);
    return true;
}

//process overdue hazards before lifecycle operations
inline bool prepareLifecycle(HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t& now, std::string& err, bool& runtimeFailed){
    now = std::max(now, log.lastTime());
    int expiredCount = 0;

    if(!runtime.tick(log, settings, now, expiredCount, err)){
        runtimeFailed = true;
        return false;
    }

    return true;
}

//handle lifecycle failures
inline Response lifecycleError(EventLog& log, uint32_t previousSeq, const std::string& err, bool& runtimeFailed){
    if(log.lastSeq() != previousSeq || err.find("recovery required") != std::string::npos){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    if(err.find("Cannot read") != std::string::npos || err.find("Cannot append") != std::string::npos || err.find("Cannot save") != std::string::npos){
        return hazardReply(500, errorJson("STORAGE_ERROR", err));
    }

    return hazardReply(409, errorJson("LIFECYCLE_FAILED", err));
}

//synchronize bloom after a successful lifecycle operation
inline Response finishLifecycle(HazardRuntime& runtime, uint32_t id, const std::string& message, bool& runtimeFailed){
    std::string err;

    if(!runtime.rebuildBloom(err)){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    return hazardReply(200, JsonWriter().boolean("ok", true).num("id", id).str("message", message).finish());
}

//undo latest eligible report
inline Response handleHazardUndo(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;
    std::string err;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    if(lockBlocks(settings, user, response)){
        return response;
    }

    uint32_t id;

    if(!readLifecycleId(request, id)){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid hazard ID"));
    }

    if(!prepareLifecycle(runtime, log, settings, now, err, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    HazardRec hazard{};

    if(!runtime.undoManager.getNextUndo(runtime.store, user.id, now, hazard, err)){
        if(err.empty()){
            err = "No eligible hazard to undo";
        }

        return lifecycleError(log, log.lastSeq(), err, runtimeFailed);
    }

    //make sure user is undoing the intended report
    if(hazard.id != id){
        return hazardReply(409, errorJson("UNDO_TARGET_CHANGED", "Only your latest eligible report can be undone"));
    }

    ConfigRec config = makeHazardConfig(settings);
    uint32_t previousSeq = log.lastSeq();

    if(!processUndo(runtime.undoManager, runtime.recycleManager, runtime.store, log, runtime.grid, config, runtime.mapVersion, user.id, now, err)){
        return lifecycleError(log, previousSeq, err, runtimeFailed);
    }

    return finishLifecycle(runtime, id, "Hazard undone successfully", runtimeFailed);
}

//allow admin to remove a specific hazard
inline Response handleAdminRemoval(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec admin{};
    Response response;
    std::string err;

    if(!auth.authenticateAdmin(request, now, admin, response)){
        return response;
    }

    uint32_t id;

    if(!readLifecycleId(request, id)){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid hazard ID"));
    }

    if(!prepareLifecycle(runtime, log, settings, now, err, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    HazardRec hazard{};

    if(!runtime.store.get(id, hazard)){
        return hazardReply(404, errorJson("NOT_FOUND", "Hazard not found"));
    }

    ConfigRec config = makeHazardConfig(settings);
    uint32_t previousSeq = log.lastSeq();

    if(!processAdminRemoval(runtime.recycleManager, runtime.store, log, runtime.grid, config, runtime.mapVersion, admin.id, true, id, now, err)){
        return lifecycleError(log, previousSeq, err, runtimeFailed);
    }

    return finishLifecycle(runtime, id, "Hazard removed successfully", runtimeFailed);
}

//return latest five recycled hazards
inline Response handleRecycleList(const Request& request, Auth& auth, HazardRuntime& runtime, int64_t now){
    UserRec admin{};
    Response response;
    std::string err;

    if(!auth.authenticateAdmin(request, now, admin, response)){
        return response;
    }

    std::vector<HazardRec> hazards;

    if(!runtime.recycleManager.getRecent(runtime.store, hazards, err)){
        return hazardReply(500, errorJson("STORAGE_ERROR", err));
    }

    std::string items = "[";

    for(size_t i = 0; i < hazards.size(); i++){
        const HazardRec& hazard = hazards[i];

        if(i > 0){
            items += ",";
        }

        items += JsonWriter().num("id", hazard.id).num("reporterId", hazard.reporterId).num("x", hazard.x).num("y", hazard.y).num("type", hazard.type).num("severity", hazard.severity).num("status", hazard.status).num("confirms", hazard.confirms).num("fixedVotes", hazard.fixedVotes).num("resolvedAt", hazard.resolvedAt).finish();
    }

    items += "]";

    return hazardReply(200, JsonWriter().boolean("ok", true).raw("recycle", items).finish());
}

//restore latest recycled hazard
inline Response handleAdminRestore(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec admin{};
    Response response;
    std::string err;

    if(!auth.authenticateAdmin(request, now, admin, response)){
        return response;
    }

    if(!prepareLifecycle(runtime, log, settings, now, err, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    HazardRec hazard{};

    if(!runtime.recycleManager.getNextRestore(runtime.store, hazard, err)){
        if(err.empty()){
            err = "No hazard available to restore";
        }

        return lifecycleError(log, log.lastSeq(), err, runtimeFailed);
    }

    uint32_t id = hazard.id;
    ConfigRec config = makeHazardConfig(settings);
    uint32_t previousSeq = log.lastSeq();

    if(!processRestore(runtime.recycleManager, runtime.undoManager, runtime.expiryManager, runtime.store, log, runtime.grid, config, runtime.mapVersion, admin.id, true, now, err)){
        return lifecycleError(log, previousSeq, err, runtimeFailed);
    }

    return finishLifecycle(runtime, id, "Hazard restored successfully", runtimeFailed);
}

//return user information with latest undo target
inline Response handleMeWithUndo(const Request& request, Auth& auth, HazardRuntime& runtime, const Settings& settings, int64_t now){
    UserRec user{};
    Response response;
    std::string err;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    Quota quota = reportQuota(user, settings, now);

    HazardRec hazard{};
    std::string undoTarget = "null";

    if(runtime.undoManager.getNextUndo(runtime.store, user.id, now, hazard, err)){
        undoTarget = JsonWriter().num("id", hazard.id).num("x", hazard.x).num("y", hazard.y).num("type", hazard.type).num("severity", hazard.severity).finish();
    }
    else if(!err.empty() && err.find("Cannot read") != std::string::npos){
        return hazardReply(500, errorJson("STORAGE_ERROR", err));
    }

    std::string role;

    if(user.role == 1){
        role = "admin";
    }
    else{
        role = "user";
    }

    return hazardReply(200, JsonWriter().boolean("ok", true).num("id", user.id).str("username", UserStore::nameOf(user)).str("role", role).num("reputation", user.reputation).num("reportsLeft", quota.left).num("resetsInMinutes", quota.resetsInMinutes).raw("undoTarget", undoTarget).finish());
}