#pragma once

#include <string>
#include "server/algo/routes.h"
#include "server/common/json.h"

//convert one route into JSON
inline std::string buildRouteJson(const RouteResult& route){

    std::string pathJson = "[";

    for(size_t i = 0; i < route.path.size(); i++){
        if(i > 0){
            pathJson += ",";
        }
        JsonWriter cell;
        cell.num("x", route.path[i].first);
        cell.num("y", route.path[i].second);
        pathJson += cell.finish();
    }

    pathJson += "]";

    std::string hazardsJson = "[";

    for(size_t i = 0; i < route.hazardIds.size(); i++){
        if(i > 0){
            hazardsJson += ",";
        }
        hazardsJson += std::to_string(route.hazardIds[i]);
    }

    hazardsJson += "]";
    JsonWriter json;

    json.boolean("found", route.found);
    json.num("steps", route.steps);
    json.num("maxRisk", route.maxRisk);
    json.num("hazardCells", route.hazardCells);

    json.raw("path", pathJson);
    json.raw("hazardIds", hazardsJson);

    return json.finish();
}

//build complete shortest and safest route response
inline std::string buildRouteResponse(const Grid& grid, const ConfigRec& config, int startX, int startY, int endX, int endY){

    if(!grid.isTraversable(startX, startY) || !grid.isTraversable(endX, endY)){
       return errorJson("INVALID_ENDPOINTS", "Invalid route endpoints");
    }

    RouteComparison result = findRoutes(grid, config, startX, startY, endX, endY);

    if(!result.shortest.found){
        return errorJson("NO_ROUTE", "No route available");
    }

    JsonWriter json;
    json.boolean("ok", true);
    json.boolean("withinThreshold", result.withinThreshold);
    json.boolean("fallback", result.fallback);

    json.num("riskLimit", result.riskLimit);
    json.num("threshold", config.slot[CFG_RISK_THRESH]);

    json.raw("shortest", buildRouteJson(result.shortest));
    json.raw("safest", buildRouteJson(result.safest));

    if(result.fallback){
        json.str("warning", "No route within the configured risk threshold. Showing the shortest route instead.");
    }
    else if(result.safest.maxRisk > config.slot[CFG_RISK_THRESH]){
        json.str("warning", "Start or destination exceeds the configured risk threshold.");
    }
    else{
        json.str("warning", "");
    }
    return json.finish();
}