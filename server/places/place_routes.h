#pragma once
#include "server/places/place_response.h"
#include "server/hazard/map_routes.h"

//return matching streets and landmarks
inline Response handlePlaceSearch(const Request& request, Auth& auth, HazardRuntime& runtime, int64_t now){

    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    std::string prefix;

    if(!queryParam(request.query, "q", prefix)){
        return hazardReply(400, errorJson("BAD_INPUT", "Missing search prefix"));
    }

    if(prefix.size() > 31){
        return hazardReply(400, errorJson("BAD_INPUT", "Search prefix is too long"));
    }

    response.body = buildSearchResponse(runtime.placeBST, runtime.places, prefix);

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}

//return area hierarchy with updated risks
inline Response handleAreasRequest(const Request& request, Auth& auth, HazardRuntime& runtime, EventLog& log, const Settings& settings, int64_t now, bool& runtimeFailed){

    UserRec user{};
    Response response;

    if(!auth.authenticate(request, now, user, response)){
        return response;
    }

    std::string view = "outline";

    std::string requestedView;

    if(queryParam(request.query, "view", requestedView)){
        view = requestedView;
    }

    if(view != "outline" && view != "levels"){
        return hazardReply(400, errorJson("BAD_INPUT", "Invalid area view"));
    }

    if(!updateMapRuntime(runtime, log, settings, now, runtimeFailed)){
        return hazardReply(500, errorJson("RECOVERY_REQUIRED", "Cannot update area risks"));
    }

    response.body = buildAreasResponse(runtime.grid, runtime.places, runtime.areaTree, view);

    if(response.body.find("\"ok\":false") != std::string::npos){
        response.status = 500;
    }

    return response;
}
