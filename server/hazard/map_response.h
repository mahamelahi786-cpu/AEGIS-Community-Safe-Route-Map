#pragma once

#include <string>
#include "server/common/json.h"
#include "server/ds/grid.h"
#include "server/hazard/risk.h"
#include "server/hazard/map_version.h"
#include "server/algo/clusters.h"
// generate static map JSON
inline std::string buildStaticMapResponse(const Grid& grid){
    if(grid.empty()){
        return errorJson("MAP_NOT_LOADED", "Grid is not loaded");
    }
    std::string terrain = "[";
    std::string zone = "[";
    std::string street = "[";
    bool first = true;
    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){
            const MapCell* cell = grid.getCell(x, y);
            if(!first){
                terrain += ",";
                zone += ",";
                street += ",";
            }
            first = false;
            terrain += std::to_string(cell->terrain);
            zone += std::to_string(cell->zoneId);
            street += std::to_string(cell->streetId);
        }
    }
    terrain += "]";
    zone += "]";
    street += "]";
    return JsonWriter()
        .num("width", grid.getWidth())
        .num("height", grid.getHeight())
        .raw("terrain", terrain)
        .raw("zone", zone)
        .raw("street", street)
        .finish();
}

inline std::string buildHazardJson(const HazardRec& hazard, const ConfigRec& config, bool isNight){
    return JsonWriter()
        .num("id", hazard.id)
        .num("reporterId", hazard.reporterId)
        .num("x", hazard.x)
        .num("y", hazard.y)
        .num("type", hazard.type)
        .str("name", getHazardName(hazard.type))
        .str("code", getHazardCode(hazard.type))
        .num("severity", hazard.severity)
        .num("status", hazard.status)
        .num("confirms", hazard.confirms)
        .num("fixedVotes", hazard.fixedVotes)
        .boolean("trusted", isTrustedHazard(hazard, config))
        .num("risk", calculateHazardRisk(hazard, config, isNight))
        .num("createdAt", hazard.createdAt)
        .num("expiresAt", hazard.expiresAt)
        .finish();
}

//convert DFS clusters into JSON
inline std::string buildClustersJson(const Grid& grid){

    auto clusters = findHazardClusters(grid);

    std::string result = "[";
    bool firstCluster = true;

    for(const auto& cluster : clusters){

        if(!firstCluster){
            result += ",";
        }

        firstCluster = false;

        std::string cells = "[";
        bool firstCell = true;

        for(const auto& cell : cluster.cells){

            if(!firstCell){
                cells += ",";
            }

            firstCell = false;

            cells += JsonWriter()
                .num("x", cell.first)
                .num("y", cell.second)
                .finish();
        }

        cells += "]";

        result += JsonWriter()
            .num("id", cluster.id)
            .num("size", cluster.size)
            .num("totalRisk", cluster.totalRisk)
            .num("minX", cluster.minX)
            .num("minY", cluster.minY)
            .num("maxX", cluster.maxX)
            .num("maxY", cluster.maxY)
            .raw("cells", cells)
            .finish();
    }

    result += "]";

    return result;
}

inline std::string buildDynamicMapResponse(const Grid& grid, HazardStore& store, const ConfigRec& config,const MapVersion& mapVersion, int64_t clientVersion,
    bool isNight){
    if(grid.empty()){
        return errorJson("MAP_NOT_LOADED", "Grid is not loaded");
    }
    if(mapVersion.isUnchanged(clientVersion)){
        return JsonWriter() .boolean("unchanged", true) .finish();
    }

    std::string risks = "[";
    std::string hazards = "[";

    bool firstRisk = true;
    bool firstHazard = true;

    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){
            if(!firstRisk){
                risks += ",";
            }
            firstRisk = false;
            risks += std::to_string(grid.getRisk(x, y));
            if(!grid.isTraversable(x, y)){
                continue;
            }
            for(int type = POTHOLE; type <= ACCIDENT; type++){
                uint32_t id = grid.getActiveHazard(x, y, type);
                if(id == 0){
                    continue;
                }
                HazardRec hazard{

                };
                if(!store.get(id, hazard)){
                    return errorJson("STORAGE_ERROR", "Cannot read hazard");
                }
                if(!isActiveHazard(hazard) || hazard.x != x || hazard.y != y || hazard.type != type){
                    return errorJson("MAP_ERROR", "Invalid hazard reference");
                }
                if(!firstHazard){
                    hazards += ",";
                }
                firstHazard = false;
                hazards += buildHazardJson(hazard, config, isNight);
            }
        }
    }

    risks += "]";
    hazards += "]";
    std::string clustersJson = buildClustersJson(grid);
    return JsonWriter()
        .num("version", mapVersion.getVersion())
        .boolean("isNight", isNight)
        .num("refreshSeconds", config.slot[CFG_REFRESH_SEC])
        .num("maxSeverity", config.slot[CFG_MAX_SEVERITY])
        .boolean("lockMode", config.slot[CFG_LOCK_MODE] != 0)
        .raw("risk", risks)
        .raw("hazards", hazards)
        .raw("clusters", clustersJson)
        .finish();
}