#pragma once
#include "server/algo/nearby.h"
#include "server/hazard/hazard_sort.h"
#include "server/hazard/hazard_integration.h"
#include "server/hazard/map_response.h"
#include "server/places/hot_zones.h"
#include "server/places/danger_ranking.h"

//return nearby active hazards with walking distance
inline std::string buildNearbyResponse(const Grid& grid, HazardStore& store, const ConfigRec& config, bool isNight, int x, int y, int steps){
    if(!grid.isTraversable(x, y) || steps < 0){
        return errorJson("BAD_INPUT", "Invalid nearby search");
    }

    auto nearby = findNearbyHazards(grid, x, y, steps);
    std::string hazards = "[";

    for(const auto& item : nearby){
        HazardRec hazard{};

        if(!store.get(item.id, hazard)){
            return errorJson("STORAGE_ERROR", "Cannot read hazard");
        }

        if(!isActiveHazard(hazard) || hazard.x != item.x || hazard.y != item.y){
            return errorJson("MAP_ERROR", "Invalid nearby hazard reference");
        }

        if(grid.getActiveHazard(item.x, item.y, hazard.type) != item.id){
            return errorJson("MAP_ERROR", "Invalid hazard type reference");
        }

        if(hazards.size() > 1){
            hazards += ",";
        }

        hazards += JsonWriter()
            .num("distance", item.distance)
            .raw("hazard", buildHazardJson(hazard, config, isNight))
            .finish();
    }

    hazards += "]";

    return JsonWriter()
        .boolean("ok", true)
        .num("x", x)
        .num("y", y)
        .num("steps", steps)
        .num("count", nearby.size())
        .raw("hazards", hazards)
        .finish();
}

//return highest risk zones
inline std::string buildHotZonesResponse(const Grid& grid, const PlaceStore& places, AreaTree& tree, int limit){
    std::vector<HotZone> zones;
    std::string err;

    if(!findHotZones(grid, places, tree, limit, zones, err)){
        return errorJson("HOTZONES_FAILED", err);
    }

    std::string results = "[";

    for(const auto& zone : zones){
        if(results.size() > 1){
            results += ",";
        }

        results += JsonWriter()
            .num("id", zone.id)
            .str("name", zone.name)
            .num("totalRisk", zone.totalRisk)
            .finish();
    }

    results += "]";

    return JsonWriter()
        .boolean("ok", true)
        .num("count", zones.size())
        .raw("zones", results)
        .finish();
}

//return streets ranked by danger
inline std::string buildDangerResponse(const Grid& grid, const PlaceStore& places, AreaTree& tree, int limit){
    std::vector<DangerStreet> streets;
    std::string err;
    if(!findDangerStreets(grid, places, tree, limit, streets, err)){
        return errorJson("DANGER_FAILED", err);
    }

    std::string results = "[";

    for(const auto& street : streets){
        if(results.size() > 1){
            results += ",";
        }

        results += JsonWriter()
            .num("id", street.id)
            .str("name", street.name)
            .num("totalRisk", street.totalRisk)
            .finish();
    }

    results += "]";

    return JsonWriter()
        .boolean("ok", true)
        .num("count", streets.size())
        .raw("streets", results)
        .finish();
}

//return active hazards in selected sorting order
inline std::string buildHazardsResponse(HazardStore& store, const ConfigRec& config, bool isNight, const std::string& order){

    if(order != "severity" && order != "newest"){
        return errorJson("BAD_INPUT", "Invalid hazard sorting order");
    }

    std::vector<HazardRec> active;
    std::string err;

    if(!collectActiveHazards(store, active, err)){
        return errorJson("STORAGE_ERROR", err);
    }

    if(!sortHazards(active, order, err)){
        return errorJson("SORT_FAILED", err);
    }

    std::string hazards = "[";

    for(const auto& hazard : active){
        if(hazards.size() > 1){
            hazards += ",";
        }
        hazards += buildHazardJson(hazard, config, isNight);
    }

    hazards += "]";
    return JsonWriter()
        .boolean("ok", true)
        .str("sort", order)
        .num("count", active.size())
        .raw("hazards", hazards)
        .finish();
}
