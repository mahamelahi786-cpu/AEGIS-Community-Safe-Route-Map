#pragma once
#include <limits>
#include "server/hazard/insight_response.h"
#include "server/hazard/map_routes.h"

//return nearby hazards using BFS
inline Response handleNearbyRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long x, y;
    long long steps = 3;

    if(!queryInt(request.query, "x", x) || !queryInt(request.query, "y", y)){
        return hazardReply(400, errorJson("BAD_INPUT", "Missing or invalid coordinates"));
    }

    if(x < 0 || x >= runtime.grid.getWidth() || y < 0 || y >= runtime.grid.getHeight()){
        return hazardReply(400, errorJson("BAD_INPUT", "Coordinates outside map"));
    }

    if(!runtime.grid.isTraversable(x, y)){
        return hazardReply(400, errorJson("BAD_INPUT", "Select a road or landmark"));
    }

    std::string requestedSteps;

    if(queryParam(request.query, "steps", requestedSteps)){

        if(!queryInt(request.query, "steps", steps) || steps < 0 || steps > std::numeric_limits<int>::max()){
            return hazardReply(400, errorJson("BAD_INPUT", "Invalid nearby steps"));
        }
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update nearby hazards"));
    }

    ConfigRec config = makeHazardConfig(settings);

    response.body = buildNearbyResponse(runtime.grid, runtime.store, config, runtime.night, static_cast<int>(x), static_cast<int>(y), static_cast<int>(steps));

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//return top risky zones using max heap
inline Response handleHotZonesRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long limit = 5;

    std::string requestedLimit;

    if(queryParam(request.query, "limit", requestedLimit)){

        if(!queryInt(request.query, "limit", limit) || limit < 0 || limit > std::numeric_limits<int>::max()){
            return hazardReply(400, errorJson("BAD_INPUT", "Invalid hot zones limit"));
        }
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update hot zones"));
    }

    response.body = buildHotZonesResponse(runtime.grid, runtime.places, runtime.areaTree, static_cast<int>(limit));

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//return dangerous streets using merge sort
inline Response handleDangerRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long limit = std::numeric_limits<int>::max();

    std::string requestedLimit;

    if(queryParam(request.query, "limit", requestedLimit)){

        if(!queryInt(request.query, "limit", limit) || limit < 0 || limit > std::numeric_limits<int>::max()){
            return hazardReply(400, errorJson("BAD_INPUT", "Invalid danger ranking limit"));
        }
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update danger rankings"));
    }

    response.body = buildDangerResponse(runtime.grid, runtime.places, runtime.areaTree, static_cast<int>(limit));

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//return sorted active hazards
inline Response handleHazardsRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    std::string order = "severity";
    std::string requestedOrder;

    if(queryParam(request.query, "sort", requestedOrder)){
        order = requestedOrder;
    }

    if(order != "severity" && order != "newest"){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid hazard sorting order"));
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update hazards"));
    }

    ConfigRec config = makeHazardConfig(settings);
    response.body = buildHazardsResponse(runtime.store, config, runtime.night, order);

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}
