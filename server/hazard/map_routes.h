#pragma once
#include <algorithm>
#include "server/hazard/hazard_routes.h"
#include "server/hazard/map_response.h"
#include "server/algo/route_response.h"
#include "server/net/router.h"

//return static city map
inline Response handleStaticMap(
    const Request& request,
    Auth& auth,
    HazardRuntime& runtime,
    int64_t now){

    UserRec user{

    };

    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    if(runtime.grid.empty()){
        return hazardReply(500, errorJson("MAP_NOT_LOADED", "Grid is not loaded"));
    }

    response.body = buildStaticMapResponse(runtime.grid);

    return response;
}

//update runtime before reading current map or routes
inline bool updateMapRuntime(HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    std::string err;
    int expiredCount = 0;
    now = std::max(now, log.lastTime());
    if(!runtime.tick(log, settings, now, expiredCount, err)){
        runtimeFailed = true;
        return false;
    }

    return true;
}

//return current hazards, risks and map version
inline Response handleDynamicMap(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){
    UserRec user{

    };

    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long clientVersion = -1;
    std::string since;

    if(queryParam(request.query, "since", since)){
        if(!queryInt(request.query, "since", clientVersion) || clientVersion < -1){
            return hazardReply(400, errorJson("BAD_INPUT", "Invalid map version"));
        }
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update map"));
    }

    ConfigRec config = makeHazardConfig(settings);
    response.body = buildDynamicMapResponse(runtime.grid, runtime.store, config, runtime.mapVersion, clientVersion, runtime.night);
    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//compare shortest and safest routes
inline Response handleRouteRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){

    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    long long startX, startY, endX, endY;

    if(!queryInt(request.query, "startX", startX) || !queryInt(request.query, "startY", startY) || !queryInt(request.query, "endX", endX) || !queryInt(request.query, "endY", endY)){
        return hazardReply(400, errorJson("BAD_INPUT", "Missing or invalid route coordinates"));
    }

    if(startX < 0 || startX >= runtime.grid.getWidth() || endX < 0 || endX >= runtime.grid.getWidth() || startY < 0 || startY >= runtime.grid.getHeight() || endY < 0 || endY >= runtime.grid.getHeight()){
        return hazardReply(400, errorJson("INVALID_ENDPOINTS", "Coordinates outside map"));
    }

    if(!runtime.grid.isTraversable(startX, startY) || !runtime.grid.isTraversable(endX, endY)){
        return hazardReply(400, errorJson("INVALID_ENDPOINTS", "Select roads or landmarks"));
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update route risks"));
    }

    ConfigRec config = makeHazardConfig(settings);

    response.body = buildRouteResponse(runtime.grid, config, static_cast<int>(startX), static_cast<int>(startY), static_cast<int>(endX), static_cast<int>(endY));

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 404;
    }

    return response;
}