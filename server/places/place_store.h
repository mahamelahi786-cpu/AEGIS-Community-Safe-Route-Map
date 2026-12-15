#pragma once
#include <vector>
#include <string>
#include <filesystem>
#include <cstring>
#include "server/common/records.h"
#include "server/storage/fixed_file.h"
#include "server/ds/tree.h"
#include "server/ds/bst.h"
#include "server/ds/grid.h"
#include <cctype>
#include <algorithm>
#include <random>

class PlaceStore{

private:
    std::vector<PlaceRec> places;

    std::string to_Lower_case(std::string text) const{
        for(char& ch : text){
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return text;
    }

public:
    PlaceStore(){

    }

    int size() const{
        return places.size();
    }

    bool empty() const{
        return places.empty();
    }

    bool load(const std::string& path, std::string& err){
        if(!std::filesystem::exists(path)){
            err = "Places file does not exist";
            return false;
        }
        FixedFile<PlaceRec> file;
        if(!file.open(path, err)){
            return false;
        }
        if(file.count() == 0){
            err = "Places file is empty";
            return false;
        }
        std::vector<PlaceRec> newPlaces;

        for(uint32_t i = 0; i < file.count(); i++){
            PlaceRec place{};
            if(!file.read(i, place)){
                err = "Failed to read place record";
                return false;
            }
            if(place.kind < 1 || place.kind > 4){
                err = "Invalid place kind";
                return false;
            }
            if(place.name[0] == '\0' || std::memchr(place.name, '\0', sizeof(place.name)) == nullptr){
                err = "Invalid place name";
                return false;
            }
            newPlaces.push_back(place);
        }
        PlaceStore temp;
        temp.places.swap(newPlaces);
        if(!temp.validateDuplicates(err)){
            return false;
        }
        if(!temp.validateHierarchy(err)){
            return false;
        }
        places.swap(temp.places);
        err.clear();
        return true;
    }

    const PlaceRec* getPlace(int id) const{
        for(const PlaceRec& place : places){
            if(place.id == id){
                return &place;
            }
        }

        return nullptr;
    }

    int countByKind(int kind) const{
        int count = 0;
        for(const PlaceRec& place : places){
            if(place.kind == kind){
                count++;
            }
        }
        return count;
    }

    bool validateHierarchy(std::string& err) const{
        int cityCount = 0;
        for(const PlaceRec& place : places){
            if(place.kind == 1){
                cityCount++;
                if(place.id != 0 || place.parentId != 0){
                    err = "Invalid city root";
                    return false;
                }
                continue;
            }
            const PlaceRec* parent = getPlace(place.parentId);
            if(parent == nullptr){
                err = "Parent place does not exist";
                return false;
            }
            if(parent->kind != place.kind - 1){
                err = "Invalid parent kind";
                return false;
            }
        }
        if(cityCount != 1){
            err = "Exactly one city root is required";
            return false;
        }

        err.clear();
        return true;
    }

    bool validateDuplicates(std::string& err) const{
        for(size_t i = 0; i < places.size(); i++){
            for(size_t j = i + 1; j < places.size(); j++){
                if(places[i].id == places[j].id){
                    err = "Duplicate place ID";
                    return false;
                }
                if(to_Lower_case(places[i].name) == to_Lower_case(places[j].name)){
                    err = "Duplicate place name";
                    return false;
                }
            }
        }
        err.clear();
        return true;
    }

    bool validateGrid(const Grid& grid, std::string& err) const{
        if(grid.empty()){
            err = "Grid is empty";
            return false;
        }
        for(const PlaceRec& place : places){
            if(place.kind == 3 || place.kind == 4){
                if(!grid.isTraversable(place.x, place.y)){
                    err = "Place is not on a traversable cell";
                    return false;
                }
                if(place.kind == 3){
                    if(grid.getStreetId(place.x, place.y) != place.id){
                        err = "Street ID does not match grid";
                        return false;
                    }
                    if(grid.getZoneId(place.x, place.y) != place.parentId){
                        err = "Street zone does not match grid";
                        return false;
                    }
                }
                if(place.kind == 4){
                    const MapCell* cell = grid.getCell(place.x, place.y);
                    if(cell->terrain != 2){
                        err = "Landmark terrain does not match grid";
                        return false;
                    }
                    if(cell->streetId != place.parentId){
                        err = "Landmark parent street does not match grid";
                        return false;
                    }
                }
            }
        }

        for(int y = 0; y < grid.getHeight(); y++){
            for(int x = 0; x < grid.getWidth(); x++){
                const MapCell* cell = grid.getCell(x, y);
                const PlaceRec* zone = getPlace(cell->zoneId);
                if(zone == nullptr || zone->kind != 2){
                    err = "Invalid grid zone";
                    return false;
                }
                if(cell->terrain == 0){
                    if(cell->streetId != 0){
                        err = "Building has a street ID";
                        return false;
                    }
                    continue;
                }
                const PlaceRec* street = getPlace(cell->streetId);
                if(street == nullptr || street->kind != 3){
                    err = "Invalid grid street";
                    return false;
                }
                if(street->parentId != cell->zoneId){
                    err = "Grid street belongs to wrong zone";
                    return false;
                }
                if(cell->terrain == 2){
                    int landmarkCount = 0;
                    for(const PlaceRec& place : places){
                        if(place.kind == 4 && place.x == x && place.y == y){
                            landmarkCount++;
                        }
                    }
                    if(landmarkCount != 1){
                        err = "Landmark cell must have exactly one place record";
                        return false;
                    }
                }
            }
        }
        err.clear();
        return true;
    }

    bool buildAreaTree(AreaTree& tree, std::string& err) const{
        if(places.empty()){
            err = "No places loaded";
            return false;
        }
        if(tree.preOrder().size() != 1){
            err = "AreaTree must contain only the root";
            return false;
        }
        for(int kind = 2; kind <= 4; kind++){
            for(const PlaceRec& place : places){
                if(place.kind != kind){
                    continue;
                }
                std::string type;
                if(kind == 2){
                    type = "zone";
                }
                else if(kind == 3){
                    type = "street";
                }
                else{
                    type = "landmark";
                }
                if(!tree.addChild(place.parentId, place.id, place.name, type)){
                    err = "Failed to insert place into AreaTree";
                    return false;
                }
            }
        }

        err.clear();
        return true;
    }

    bool buildBST(BST& bst, std::string& err) const{
        if(places.empty()){
            err = "No places loaded";
            return false;
        }
        if(!bst.empty()){
            err = "BST must be empty";
            return false;
        }
        std::vector<PlaceRec> searchablePlaces;
        for(const PlaceRec& place : places){
            if(place.kind == 3 || place.kind == 4){
                searchablePlaces.push_back(place);
            }
        }
        std::mt19937 generator(42);
        //shuffle is zaroori bcz if we enter alphabetical order in our tree it would become skewed
        std::shuffle(searchablePlaces.begin(), searchablePlaces.end(), generator);
        for(const PlaceRec& place : searchablePlaces){
            if(!bst.insert(place.name, place.id)){
                err = "Failed to insert place into BST";
                return false;
            }
        }

        err.clear();
        return true;
    }
};