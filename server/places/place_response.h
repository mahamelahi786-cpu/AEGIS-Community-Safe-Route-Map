
#pragma once

#include "server/places/area_risk.h"
#include "server/places/place_search.h"
#include "server/common/json.h"

//convert matching places into JSON
inline std::string buildSearchResponse(BST& bst, const PlaceStore& places, const std::string& prefix){

    std::vector<PlaceSuggestion> suggestions;
    std::string err;

    if(!searchPlaces(bst, places, prefix, suggestions, err)){
        return errorJson("SEARCH_FAILED", err);
    }

    std::string results = "[";

    for(const PlaceSuggestion& place : suggestions){

        if(results.size() > 1){
            results += ",";
        }

        results += JsonWriter()
            .num("id", place.id)
            .str("name", place.name)
            .num("kind", place.kind)
            .num("x", place.x)
            .num("y", place.y)
            .num("parentId", place.parentId)
            .finish();
    }

    results += "]";

    return JsonWriter()
        .boolean("ok", true)
        .raw("results", results)
        .finish();
}

//return area hierarchy with current risk totals
inline std::string buildAreasResponse(const Grid& grid, const PlaceStore& places, AreaTree& tree, const std::string& view){

    std::map<int, AreaRisk> risks;
    std::string err;

    if(!calculateAreaRisks(grid, places, tree, risks, err)){
        return errorJson("AREA_FAILED", err);
    }

    std::vector<int> order;

    if(view == "levels"){
        order = tree.levelOrder();
    }
    else if(view == "outline"){
        order = tree.preOrder();
    }
    else{
        return errorJson("BAD_INPUT", "Invalid area view");
    }

    std::string areas = "[";

    for(int id : order){

        const PlaceRec* place = places.getPlace(id);

        if(place == nullptr){
            return errorJson("AREA_FAILED", "Invalid area record");
        }

        if(areas.size() > 1){
            areas += ",";
        }

        areas += JsonWriter()
            .num("id", place->id)
            .num("parentId", place->parentId)
            .str("name", place->name)
            .num("kind", place->kind)
            .num("depth", place->kind - 1)
            .num("x", place->x)
            .num("y", place->y)
            .num("ownRisk", risks.at(id).ownRisk)
            .num("totalRisk", risks.at(id).totalRisk)
            .finish();
    }

    areas += "]";

    return JsonWriter()
        .boolean("ok", true)
        .str("view", view)
        .raw("areas", areas)
        .finish();
}
