#pragma once

#include "server/algo/bfs.h"
#include "server/algo/dfs.h"
#include "server/common/records.h"

struct RouteComparison{
    RouteResult shortest;
    RouteResult safest;
    bool withinThreshold = false;
    bool fallback = false;
    int riskLimit = -1;
};

//find shortest and safest routes
inline RouteComparison findRoutes(const Grid& grid, const ConfigRec& config, int startX, int startY, int endX, int endY){
    RouteComparison result;

    //shortest route without risk restriction
    result.shortest = bfsRoute(grid, startX, startY, endX, endY);

    if(!result.shortest.found){
        return result;
    }

    int threshold = config.slot[CFG_RISK_THRESH];
    //check if acceptable risk route exists
    if(threshold < 0 || !dfsReachable(grid, startX, startY, endX, endY, threshold)){
        result.safest = result.shortest;
        result.fallback = true;
        return result;
    }

    //find route with lowest possible risk limit
    for(int limit = 0; ; limit++){
        RouteResult route = bfsRoute(grid, startX, startY, endX, endY, limit);
        if(route.found){
            result.safest = route;
            result.withinThreshold = true;
            result.riskLimit = limit;
            return result;
        }

        if(limit == threshold){
            break;
        }
    }

    result.safest = result.shortest;
    result.fallback = true;

    return result;
}