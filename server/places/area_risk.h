
#pragma once

#include <map>
#include <string>
#include "server/places/place_store.h"

struct AreaRisk{
    int ownRisk = 0;
    int totalRisk = 0;
};

//calculate area risks using postorder traversal
inline bool calculateAreaRisks(const Grid& grid, const PlaceStore& places, AreaTree& tree, std::map<int, AreaRisk>& risks, std::string& err){

    if(grid.empty() || places.empty()){
        err = "Grid or places are not loaded";
        return false;
    }

    std::vector<int> order = tree.postOrder();

    if(static_cast<int>(order.size()) != places.size()){
        err = "AreaTree does not match places";
        return false;
    }

    std::map<int, AreaRisk> result;

    for(int id : order){
        if(places.getPlace(id) == nullptr){
            err = "Invalid area ID";
            return false;
        }

        result[id] = AreaRisk{};
    }

    //add normal road cell risks to their streets
    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){

            const MapCell* cell = grid.getCell(x, y);

            if(cell->terrain != 1){
                continue;
            }

            auto found = result.find(cell->streetId);
            const PlaceRec* street = places.getPlace(cell->streetId);

            if(found == result.end() || street == nullptr || street->kind != 3){
                err = "Invalid street reference";
                return false;
            }

            found->second.ownRisk += grid.getRisk(x, y);
        }
    }

    //calculate individual landmark risks
    for(int id : order){
        const PlaceRec* place = places.getPlace(id);

        if(place->kind == 4){
            if(!grid.isTraversable(place->x, place->y)){
                err = "Invalid landmark location";
                return false;
            }

            result[id].ownRisk = grid.getRisk(place->x, place->y);
        }

        result[id].totalRisk = result[id].ownRisk;
    }

    //children risks are added to their parents
    for(int id : order){
        if(id == 0){
            continue;
        }

        const PlaceRec* place = places.getPlace(id);
        auto parent = result.find(place->parentId);

        if(parent == result.end()){
            err = "Invalid parent area";
            return false;
        }

        parent->second.totalRisk += result[id].totalRisk;
    }

    risks.swap(result);
    err.clear();

    return true;
}
