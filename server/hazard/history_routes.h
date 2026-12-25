#pragma once
#include <limits>
#include "server/hazard/history_response.h"
#include "server/hazard/map_routes.h"

//return details and history of a hazard
inline Response handleHazardDetailsRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long id;

    if(!queryInt(request.query, "id", id) || id <= 0 || id > std::numeric_limits<uint32_t>::max()){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid hazard ID"));
    }

    std::string order = "newest";
    std::string requestedOrder;

    if(queryParam(request.query, "order", requestedOrder)){
        order = requestedOrder;
    }

    if(order != "newest" && order != "oldest"){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid history order"));
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update hazard details"));
    }

    if(id > runtime.store.count()){
        return hazardReply(404, errorJson("NOT_FOUND", "Hazard not found"));
    }

    HazardRec hazard{};

    if(!runtime.store.get(static_cast<uint32_t>(id), hazard)){
        return hazardReply(500, errorJson("STORAGE_ERROR", "Cannot read hazard"));
    }

    std::string err;

    if(!runtime.history.sync(log, err)){
        return hazardReply(500, errorJson("HISTORY_ERROR", err));
    }

    ConfigRec config = makeHazardConfig(settings);

    response.body = buildHazardDetailsResponse(hazard, runtime.history, config, runtime.night, user.id, order == "newest");

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//return current user's reports and votes
inline Response handleUserHistoryRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    std::string order = "newest";
    std::string requestedOrder;

    if(queryParam(request.query, "order", requestedOrder)){
        order = requestedOrder;
    }

    if(order != "newest" && order != "oldest"){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid history order"));
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update user history"));
    }

    std::string err;

    if(!runtime.history.sync(log, err)){
        return hazardReply(500, errorJson("HISTORY_ERROR", err));
    }

    ConfigRec config = makeHazardConfig(settings);

    response.body = buildUserHistoryResponse(user.id, runtime.history, runtime.store, config, runtime.night, order == "newest");

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}
