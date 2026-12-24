
#pragma once

#include <vector>
#include <string>
#include "server/ds/heap.h"
#include "server/places/area_risk.h"

struct HotZone{
    int id;
    std::string name;
    int totalRisk;
};

struct HotZoneCompare{

    bool operator()(const HotZone& a, const HotZone& b) const{

        if(a.totalRisk != b.totalRisk){
            return a.totalRisk < b.totalRisk;
        }
        return a.name > b.name;
    }
};

//find zones with highest total risk
inline bool findHotZones(const Grid& grid, const PlaceStore& places, AreaTree& tree, int limit, std::vector<HotZone>& zones, std::string& err){

    if(limit < 0){
        err = "Invalid hot zone limit";
        return false;
    }

    std::map<int, AreaRisk> risks;

    if(!calculateAreaRisks(grid, places, tree, risks, err)){
        return false;
    }

    Heap<HotZone, HotZoneCompare> heap;

    auto order = tree.preOrder();

    //add only zones to max heap
    for(int id : order){

        const PlaceRec* place = places.getPlace(id);

        if(place == nullptr || place->kind != 2){
            continue;
        }

        HotZone zone;

        zone.id = id;
        zone.name = place->name;
        zone.totalRisk = risks.at(id).totalRisk;

        heap.push(zone);
    }

    std::vector<HotZone> result;

    //extract highest risk zones
    while(!heap.empty() && static_cast<int>(result.size()) < limit){

        result.push_back(heap.top());

        heap.pop();
    }

    zones.swap(result);
    err.clear();
    return true;
}
