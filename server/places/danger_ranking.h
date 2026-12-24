
#pragma once

#include <vector>
#include <string>
#include "server/ds/merge_sort.h"
#include "server/places/area_risk.h"

struct DangerStreet{
    int id;
    std::string name;
    int totalRisk;
};

struct DangerStreetCompare{
    bool operator()(const DangerStreet& a, const DangerStreet& b) const{

        if(a.totalRisk != b.totalRisk){
            return a.totalRisk > b.totalRisk;
        }
        return a.name < b.name;
    }
};

//rank streets from highest to lowest risk
inline bool findDangerStreets(const Grid& grid, const PlaceStore& places, AreaTree& tree, int limit, std::vector<DangerStreet>& streets, std::string& err){
    if(limit < 0){
        err = "Invalid danger ranking limit";
        return false;
    }

    std::map<int, AreaRisk> risks;

    if(!calculateAreaRisks(grid, places, tree, risks, err)){
        return false;
    }

    std::vector<DangerStreet> result;

    auto order = tree.preOrder();

    //collect only streets
    for(int id : order){
        const PlaceRec* place = places.getPlace(id);
        if(place == nullptr || place->kind != 3){
            continue;
        }

        DangerStreet street;

        street.id = id;
        street.name = place->name;
        street.totalRisk = risks.at(id).totalRisk;

        result.push_back(street);
    }

    //sort streets using our merge sort
    MergeSort<DangerStreet, DangerStreetCompare>::sort(result);

    if(result.size() > static_cast<size_t>(limit)){
        result.resize(limit);
    }

    streets.swap(result);
    err.clear();
    return true;
}
