#pragma once
#include <vector>
#include <string>
#include "server/common/records.h"
#include "server/ds/merge_sort.h"

struct HazardSeverityCompare{

    bool operator()(const HazardRec& a, const HazardRec& b) const{
        return a.severity > b.severity;
    }
};

struct HazardNewestCompare{

    bool operator()(const HazardRec& a, const HazardRec& b) const{
        return a.createdAt > b.createdAt;
    }
};

//sort hazards according to selected order
inline bool sortHazards(std::vector<HazardRec>& hazards, const std::string& order, std::string& err){

    if(order == "severity"){
        MergeSort<HazardRec, HazardSeverityCompare>::sort(hazards);

    }else if(order == "newest"){
        MergeSort<HazardRec, HazardNewestCompare>::sort(hazards);

    }else{
        err = "Invalid hazard sorting order";
        return false;
    }

    err.clear();
    return true;
}
