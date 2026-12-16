#pragma once

#include <cstdint>
#include <string>
#include <algorithm>
#include <limits>
#include "server/common/timeutil.h"
#include "server/hazard/hazard_rules.h"
#include "server/hazard/hazard_store.h"
#include "server/ds/grid.h"

// check whether current time is night
inline bool isNightTime(int64_t now, const ConfigRec& config){
    int hour = localHour(now, config.slot[CFG_UTC_OFFSET]);
    return isNightHour(hour, config.slot[CFG_NIGHT_START], config.slot[CFG_NIGHT_END]);
}

// calculate risk of an individual hazard
inline int calculateHazardRisk(const HazardRec& hazard, const ConfigRec& config, bool isNight){
    if(!isActiveHazard(hazard)){
        return 0;
    }
    int severity = hazard.severity;
    int trustMultiplier;
    if(isTrustedHazard(hazard, config)){
        trustMultiplier = 10;
    }
    else{
        trustMultiplier = 5;
    }

    int nightMultiplier;
    if(isNight){
        nightMultiplier = config.slot[CFG_NIGHT_MULT];
    }
    else{
        nightMultiplier = 10;
    }

    int64_t risk = (static_cast<int64_t>(severity) * trustMultiplier * nightMultiplier + 50) / 100;
    if(risk < 1){
        risk = 1;
    }
    if(risk > std::numeric_limits<int>::max()){
        return std::numeric_limits<int>::max();
    }
    return static_cast<int>(risk);
}

// calculate maximum risk of a cell
inline bool calculateCellRisk(const Grid& grid, HazardStore& store, const ConfigRec& config, int x, int y, bool isNight, int& risk){
    if(!grid.inBounds(x, y)){
        return false;
    }
    risk = 0;
    if(!grid.isTraversable(x, y)){
        return true;
    }
    for(int type = POTHOLE; type <= ACCIDENT; type++){
        uint32_t id = grid.getActiveHazard(x, y, type);
        if(id == 0){
            continue;
        }
        HazardRec hazard{

        };
        if(!store.get(id, hazard)){
            return false;
        }
        // verify hazard and grid consistency
        if(!isActiveHazard(hazard) || hazard.x != x || hazard.y != y || hazard.type != type){
            return false;
        }
        int hazardRisk = calculateHazardRisk(hazard, config, isNight);

        risk = std::max(risk, hazardRisk);
    }

    return true;
}

// recalculate risk of the complete grid
inline bool recalculateGridRisk(Grid& grid, HazardStore& store, const ConfigRec& config, int64_t now, std::string& err){
    if(grid.empty()){
        err = "Grid is not loaded";
        return false;
    }
    bool isNight = isNightTime(now, config);
    Grid newGrid = grid;
    for(int y = 0; y < newGrid.getHeight(); y++){
        for(int x = 0; x < newGrid.getWidth(); x++){
            if(!newGrid.isTraversable(x, y)){
                continue;
            }
            int risk = 0;
            if(!calculateCellRisk(newGrid, store, config, x, y, isNight, risk)){
                err = "Cannot calculate risk at cell (" + std::to_string(x) + ", " + std::to_string(y) + ")";
                return false;
            }
            if(!newGrid.setRisk(x, y, risk)){
                err = "Cannot update cell risk";
                return false;
            }
        }
    }

    grid = newGrid;
    err.clear();
    return true;
}