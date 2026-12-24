
#include <iostream>
#include <cassert>
#include <map>
#include "server/places/area_risk.h"

using namespace std;

int main(){

    Grid grid;
    PlaceStore places;
    AreaTree tree;
    string err;
    map<int, AreaRisk> risks;

    assert(grid.load("data/map.bin", err));
    assert(places.load("data/places.bin", err));
    assert(places.validateGrid(grid, err));
    assert(places.buildAreaTree(tree, err));

    cout << "Test 1 passed: Area risk setup\n";

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.size() == 45);

    for(const auto& entry : risks){
        assert(entry.second.ownRisk == 0);
        assert(entry.second.totalRisk == 0);
    }

    cout << "Test 2 passed: Initially zero risks\n";

    const PlaceRec* landmark = places.getPlace(33);

    assert(landmark != nullptr);
    assert(landmark->kind == 4);

    int streetId = landmark->parentId;

    const PlaceRec* street = places.getPlace(streetId);

    assert(street != nullptr);

    int zoneId = street->parentId;

    grid.setRisk(landmark->x, landmark->y, 3);

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(33).ownRisk == 3);
    assert(risks.at(33).totalRisk == 3);

    cout << "Test 3 passed: Individual landmark risk\n";

    assert(risks.at(streetId).ownRisk == 0);
    assert(risks.at(streetId).totalRisk == 3);
    assert(risks.at(zoneId).totalRisk == 3);
    assert(risks.at(0).totalRisk == 3);

    cout << "Test 4 passed: Landmark risk not counted twice\n";

    int roadX = -1;
    int roadY = -1;

    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){

            const MapCell* cell = grid.getCell(x, y);

            if(cell->terrain == 1 && cell->streetId == streetId){
                roadX = x;
                roadY = y;
                break;
            }
        }

        if(roadX != -1){
            break;
        }
    }

    assert(roadX != -1);
    grid.setRisk(roadX, roadY, 6);

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(streetId).ownRisk == 6);
    assert(risks.at(streetId).totalRisk == 9);

    cout << "Test 5 passed: Combined street and landmark risk\n";

    assert(risks.at(zoneId).ownRisk == 0);
    assert(risks.at(zoneId).totalRisk == 9);
    assert(risks.at(0).ownRisk == 0);
    assert(risks.at(0).totalRisk == 9);

    cout << "Test 6 passed: Zone and city aggregation\n";

    int otherX = -1;
    int otherY = -1;
    int otherZone = -1;

    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){

            const MapCell* cell = grid.getCell(x, y);

            if(cell->terrain == 1 && cell->zoneId != zoneId){
                otherX = x;
                otherY = y;
                otherZone = cell->zoneId;
                break;
            }
        }

        if(otherX != -1){
            break;
        }
    }

    assert(otherX != -1);
    grid.setRisk(otherX, otherY, 5);

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(zoneId).totalRisk == 9);
    assert(risks.at(otherZone).totalRisk == 5);
    assert(risks.at(0).totalRisk == 14);

    cout << "Test 7 passed: Multiple zone aggregation\n";

    grid.setRisk(roadX, roadY, 2);

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(streetId).ownRisk == 2);
    assert(risks.at(streetId).totalRisk == 5);
    assert(risks.at(0).totalRisk == 10);

    cout << "Test 8 passed: Dynamic risk update\n";

    grid.setRisk(landmark->x, landmark->y, 0);

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(33).totalRisk == 0);
    assert(risks.at(streetId).totalRisk == 2);
    assert(risks.at(0).totalRisk == 7);

    cout << "Test 9 passed: Landmark risk removal\n";

    grid.setRisk(roadX, roadY, 0);
    grid.setRisk(otherX, otherY, 0);

    assert(calculateAreaRisks(grid, places, tree, risks, err));

    for(const auto& entry : risks){
        assert(entry.second.totalRisk == 0);
    }

    cout << "Test 10 passed: All risks cleared\n";

    Grid emptyGrid;

    assert(!calculateAreaRisks(emptyGrid, places, tree, risks, err));
    assert(risks.size() == 45);

    cout << "Test 11 passed: Empty grid rejected\n";

    PlaceStore emptyPlaces;

    assert(!calculateAreaRisks(grid, emptyPlaces, tree, risks, err));

    cout << "Test 12 passed: Empty places rejected\n";

    AreaTree incompleteTree;

    assert(!calculateAreaRisks(grid, places, incompleteTree, risks, err));
    assert(risks.size() == 45);

    cout << "Test 13 passed: Incomplete tree rejected\n";

    assert(calculateAreaRisks(grid, places, tree, risks, err));

    int totalGridRisk = 0;

    for(int y = 0; y < grid.getHeight(); y++){
        for(int x = 0; x < grid.getWidth(); x++){

            if(grid.isTraversable(x, y)){
                grid.setRisk(x, y, 2);
                totalGridRisk += 2;
            }
        }
    }

    assert(calculateAreaRisks(grid, places, tree, risks, err));
    assert(risks.at(0).totalRisk == totalGridRisk);

    cout << "Test 14 passed: Every traversable cell counted exactly once\n";

    cout << "\nAll 14 area risk tests passed!\n";

    return 0;
}
