
#pragma once

#include <vector>
#include <string>
#include "server/places/place_store.h"

struct PlaceSuggestion{
    int id;
    std::string name;
    int kind;
    int x;
    int y;
    int parentId;
};

//get matching places using BST
inline bool searchPlaces(BST& bst, const PlaceStore& places, const std::string& prefix, std::vector<PlaceSuggestion>& suggestions, std::string& err){

    if(places.empty()){
        err = "Places are not loaded";
        return false;
    }

    std::vector<PlaceSuggestion> result;

    if(prefix.empty()){
        suggestions.clear();
        err.clear();
        return true;
    }

    std::vector<std::string> names = bst.prefixSearch(prefix, 10);

    for(const std::string& name : names){

        int id = bst.search(name);
        const PlaceRec* place = places.getPlace(id);

        if(place == nullptr || (place->kind != 3 && place->kind != 4)){
            err = "Invalid search result";
            return false;
        }

        PlaceSuggestion suggestion;

        suggestion.id = place->id;
        suggestion.name = place->name;
        suggestion.kind = place->kind;
        suggestion.x = place->x;
        suggestion.y = place->y;
        suggestion.parentId = place->parentId;

        result.push_back(suggestion);
    }

    suggestions.swap(result);
    err.clear();

    return true;
}
