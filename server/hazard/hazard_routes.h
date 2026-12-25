#pragma once
#include <cstdint>
#include <string>
#include "server/hazard/hazard_runtime.h"
#include "server/auth/auth.h"
#include "server/auth/users.h"
#include "server/auth/limiter.h"
#include "server/common/json.h"
#include "server/admin/config.h"
#include "server/hazard/user_event_recovery.h"

//check bloom and verify duplicate using actual grid
inline uint32_t checkReportDuplicate(HazardRuntime& runtime, int x, int y, int type){
    std::string key = hazardKey(x, y, type);
    bool possibleDuplicate = runtime.bloom.maybe(key);
    uint32_t existingId = findDuplicateHazard(runtime.grid, x, y, type);
    if(possibleDuplicate){
        runtime.bloom.noteResult(existingId != 0);
    }
    return existingId;
}

//prepare HTTP response
inline Response hazardReply(int status, const std::string& body){
    Response response;
    response.status = status;
    response.body = body;
    return response;
}

//confirm an existing hazard without using report quota
inline Response confirmExistingHazard(uint32_t hazardId, const UserRec& user, UserStore& users, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool duplicate, bool& runtimeFailed){
    std::string err;
    ConfigRec config = makeHazardConfig(settings);

    EventRec event{};

    if(!prepareConfirmEvent(runtime.store, log, config, hazardId, user.id, now, event, err, &runtime.history)){
        if(err == "Cannot read event history"){
            return hazardReply(500, errorJson("HISTORY_ERROR", err));
        }

        return hazardReply(409, errorJson("CONFIRM_FAILED", err));
    }

    HazardRec hazard{};
    UserRec reporter{};

    if(!runtime.store.get(hazardId, hazard) || !users.get(hazard.reporterId, reporter)){
        return hazardReply(500, errorJson("STORAGE_ERROR", "Cannot read hazard or reporter"));
    }

    //prepare updated reputation before saving event
    if(!saveConfirmReputationPayload(event, hazard, reporter, config)){
        return hazardReply(500,
            errorJson("REPUTATION_ERROR", "Cannot calculate reputation"));
    }

    //save confirmation and update expiry heap
    if(!saveVoteWithManagers(event, log, runtime.store, runtime.grid, config, runtime.mapVersion, runtime.expiryManager, err, &runtime.history)){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    //save updated reputation in users.bin
    if(!redoConfirmReputation(users, runtime.store, event)){

        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot save reputation"));
    }

    int threshold = config.slot[CFG_MIN_CONFIRMS];
    bool trusted = event.valueA >= threshold;

    std::string message;

    if(duplicate){
        message = "Counted as a confirmation";
    }
    else{
        message = "Hazard confirmed";
    }

    message += " (" + std::to_string(event.valueA) + " of " + std::to_string(threshold) + ").";

    if(trusted){
        message += " This hazard is now trusted.";
    }

    Quota quota = reportQuota(user, settings, now);

    return hazardReply(200, JsonWriter().boolean("ok", true).num("id", hazardId).boolean("duplicate", duplicate).num("confirms", event.valueA).boolean("trusted", trusted).num("reportsLeft", quota.left).str("message", message).finish());
}

//handle new hazard report
inline Response handleHazardReport(const Request& request, Auth& auth, UserStore& users, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;
    std::string err;

    //check user authentication
    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    //check admin lock mode
    if(lockBlocks(settings, user, response)){
        return response;
    }

    FlatJson json;
    if(!json.parse(request.body)){
        return hazardReply(400, errorJson("BAD_JSON", "Invalid JSON body"));
    }

    long long x, y, type, severity;

    //read report details
    if(!json.getInt("x", x) || !json.getInt("y", y) || !json.getInt("type", type) || !json.getInt("severity", severity)){
        return hazardReply(400, errorJson("BAD_INPUT", "Missing report details"));
    }

    if(x < 0 || x > 255 || y < 0 || y > 255 || type < 1 || type > 8 || severity < 1 || severity > 255){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid report details"));
    }

    ConfigRec config = makeHazardConfig(settings);

    if(!validateHazardReport(runtime.grid, config, user.id, x, y, type, severity, err)){
        return hazardReply(400, errorJson("BAD_INPUT", err));
    }

    now = std::max(now, log.lastTime());
    //process overdue hazards before checking duplicates
    int expiredCount = 0;

    if(!runtime.tick(log, settings, now, expiredCount, err)){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    //check duplicate using bloom and grid
    uint32_t duplicateId = checkReportDuplicate(runtime, x, y, type);

    if(duplicateId != 0){
        return confirmExistingHazard(duplicateId, user, users, runtime, log, settings, now, true, runtimeFailed);
    }

    //check remaining report quota
    if(!reportAllowed(user, settings, now, err)){
        return hazardReply(429, errorJson("RATE_LIMIT", err));
    }

    EventRec event{};

    //prepare new report event
    if(!prepareReportEvent(runtime.grid, runtime.store, log, config, user.id, x, y, type, severity, now, event, err)){
        return hazardReply(400, errorJson("REPORT_FAILED", err));
    }

    //prepare updated quota before saving event
    countReport(user);

    if(!saveReportQuotaPayload(event, user)){
        return hazardReply(500, errorJson("QUOTA_ERROR", "Cannot prepare report quota"));
    }

    //save report and update undo stack and expiry heap
    if(!saveReportWithManagers(event, log, runtime.store, runtime.grid, config, runtime.mapVersion, runtime.undoManager, runtime.expiryManager, err)){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    //save updated user quota
    if(!redoReportQuota(users, event)){
        runtimeFailed = true;

        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot save user quota"));
    }

    //add new hazard to bloom
    runtime.bloom.add(hazardKey(x, y, type));
    Quota quota = reportQuota(user, settings, now);

    return hazardReply(200, JsonWriter().boolean("ok", true).num("id", event.targetId).boolean("duplicate", false).num("reportsLeft", quota.left).str("message", "Hazard reported successfully").finish());
}


//handle Still There and Fixed votes
inline Response handleHazardVote(const Request& request, Auth& auth, UserStore& users, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;
    std::string err;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    if(lockBlocks(settings, user, response)){
        return response;
    }

    FlatJson json;

    if(!json.parse(request.body)){
        return hazardReply(400, errorJson("BAD_JSON", "Invalid JSON body"));
    }

    long long id;
    std::string action;

    if(!json.getInt("id", id) || !json.getString("action", action)){
        return hazardReply(400, errorJson("BAD_INPUT", "Missing vote details"));
    }

    if(id <= 0 || id > std::numeric_limits<uint32_t>::max() || (action != "still" && action != "fixed")){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid vote details"));
    }

    now = std::max(now, log.lastTime());
    int expiredCount = 0;

    if(!runtime.tick(log, settings, now, expiredCount, err)){
        runtimeFailed = true;

        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    uint32_t hazardId = static_cast<uint32_t>(id);

    HazardRec hazard{};

    if(!runtime.store.get(hazardId, hazard)){
        return hazardReply(404, errorJson("NOT_FOUND", "Hazard not found"));
    }

    //reuse confirmation logic
    if(action == "still"){
        return confirmExistingHazard(hazardId, user, users, runtime, log, settings, now, false, runtimeFailed);
    }

    ConfigRec config = makeHazardConfig(settings);

    EventRec event{};

    //prepare fixed vote
    if(!prepareFixedVoteEvent(runtime.store, log, config, hazardId, user.id, now, event, err, &runtime.history)){

        if(err == "Cannot read event history"){
            return hazardReply(500, errorJson("HISTORY_ERROR", err));
        }
        return hazardReply(409, errorJson("VOTE_FAILED", err));
    }

    //save fixed vote
    if(!saveVoteWithManagers(event, log, runtime.store, runtime.grid, config, runtime.mapVersion, runtime.expiryManager, err, &runtime.history)){
        runtimeFailed = true;
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
    }

    bool fixed = event.valueC == 1;

    //remove resolved hazard from Bloom filter
    if(fixed){
        if(!runtime.rebuildBloom(err)){
            runtimeFailed = true;

            return hazardReply(500, errorJson("RECOVERY_REQUIRED", err));
        }
    }

    std::string message = "Fixed vote recorded (" + std::to_string(event.valueA) + " of " + std::to_string(config.slot[CFG_MIN_CONFIRMS]) + ").";

    if(fixed){
        message += " This hazard is now fixed.";
    }

    return hazardReply(200,
        JsonWriter().boolean("ok", true).num("id", hazardId).num("fixedVotes", event.valueA).boolean("fixed", fixed).str("message", message).finish());
}