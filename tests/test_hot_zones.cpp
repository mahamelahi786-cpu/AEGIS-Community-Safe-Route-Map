
#include <iostream>
#include <cassert>
#include "server/places/hot_zones.h"

using namespace std;

int main(){

    Grid grid;
    PlaceStore places;
    AreaTree tree;
    string err;

    assert(grid.load("data/map.bin", err));
    assert(places.load("data/places.bin", err));
    assert(places.buildAreaTree(tree, err));

    vector<HotZone> zones;

    assert(findHotZones(grid, places, tree, 5, zones, err));
    assert(zones.size() == 5);
    cout << "Test 1 passed: Default top 5 zones" << endl;

    for(const auto& zone : zones){
        assert(zone.totalRisk == 0);
    }

    cout << "Test 2 passed: Initially zero risk" << endl;

    for(size_t i = 1; i < zones.size(); i++){
        assert(zones[i - 1].name < zones[i].name);
    }

    cout << "Test 3 passed: Alphabetical tie breaking" << endl;

    assert(findHotZones(grid, places, tree, 20, zones, err));
    assert(zones.size() == 8);
    cout << "Test 4 passed: Limit greater than zone count" << endl;

    for(const auto& zone : zones){
        const PlaceRec* place = places.getPlace(zone.id);
        assert(place != nullptr);
        assert(place->kind == 2);
    }

    cout << "Test 5 passed: Only zones included" << endl;

    assert(grid.setRisk(2, 3, 3));
    assert(grid.setRisk(2, 4, 6));

    int firstZone = grid.getZoneId(2, 3);

    assert(findHotZones(grid, places, tree, 5, zones, err));
    assert(zones[0].id == firstZone);
    assert(zones[0].totalRisk == 9);
    cout << "Test 6 passed: Combined road and landmark risk" << endl;

    assert(grid.setRisk(7, 3, 12));

    int secondZone = grid.getZoneId(7, 3);

    assert(firstZone != secondZone);

    assert(findHotZones(grid, places, tree, 5, zones, err));
    assert(zones[0].id == secondZone);
    assert(zones[0].totalRisk == 12);
    assert(zones[1].id == firstZone);
    assert(zones[1].totalRisk == 9);
    cout << "Test 7 passed: Highest risk zone first" << endl;

    for(size_t i = 1; i < zones.size(); i++){
        assert(zones[i - 1].totalRisk >= zones[i].totalRisk);
    }

    cout << "Test 8 passed: Descending risk order" << endl;

    assert(grid.setRisk(7, 3, 2));

    assert(findHotZones(grid, places, tree, 5, zones, err));
    assert(zones[0].id == firstZone);
    assert(zones[0].totalRisk == 9);
    cout << "Test 9 passed: Dynamic ranking update" << endl;

    assert(findHotZones(grid, places, tree, 1, zones, err));
    assert(zones.size() == 1);
    assert(zones[0].id == firstZone);
    cout << "Test 10 passed: Top 1 zone" << endl;

    assert(findHotZones(grid, places, tree, 0, zones, err));
    assert(zones.empty());
    cout << "Test 11 passed: Zero limit" << endl;

    assert(!findHotZones(grid, places, tree, -1, zones, err));
    assert(!err.empty());
    cout << "Test 12 passed: Negative limit rejected" << endl;

    Grid emptyGrid;

    assert(!findHotZones(emptyGrid, places, tree, 5, zones, err));
    assert(!err.empty());
    cout << "Test 13 passed: Empty grid rejected" << endl;

    PlaceStore emptyPlaces;

    assert(!findHotZones(grid, emptyPlaces, tree, 5, zones, err));
    assert(!err.empty());
    cout << "Test 14 passed: Empty places rejected" << endl;

    AreaTree incompleteTree;

    assert(!findHotZones(grid, places, incompleteTree, 5, zones, err));
    assert(!err.empty());
    cout << "Test 15 passed: Incomplete tree rejected" << endl;

    assert(grid.setRisk(2, 3, 0));
    assert(grid.setRisk(2, 4, 0));
    assert(grid.setRisk(7, 3, 0));

    assert(findHotZones(grid, places, tree, 8, zones, err));
    assert(zones.size() == 8);
    assert(err.empty());

    for(const auto& zone : zones){
        assert(zone.totalRisk == 0);
    }

    cout << "Test 16 passed: All risks cleared" << endl;

    cout << "\nAll 16 hot zone tests passed!" << endl;

    return 0;
}
