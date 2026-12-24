
#include <iostream>
#include <cassert>
#include "server/places/danger_ranking.h"

using namespace std;

int main(){

    Grid grid;
    PlaceStore places;
    AreaTree tree;
    string err;

    assert(grid.load("data/map.bin", err));
    assert(places.load("data/places.bin", err));
    assert(places.buildAreaTree(tree, err));

    vector<DangerStreet> streets;

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets.size() == 24);
    cout << "Test 1 passed: All streets included" << endl;

    for(const auto& street : streets){
        assert(street.totalRisk == 0);
    }

    cout << "Test 2 passed: Initially zero risk" << endl;

    for(size_t i = 1; i < streets.size(); i++){
        assert(streets[i - 1].name < streets[i].name);
    }

    cout << "Test 3 passed: Alphabetical ordering for equal risks" << endl;

    for(const auto& street : streets){
        const PlaceRec* place = places.getPlace(street.id);
        assert(place != nullptr);
        assert(place->kind == 3);
    }

    cout << "Test 4 passed: Only streets included" << endl;

    assert(grid.setRisk(2, 3, 3));
    assert(grid.setRisk(2, 4, 6));

    int firstStreet = grid.getStreetId(2, 3);

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets[0].id == firstStreet);
    assert(streets[0].totalRisk == 9);
    cout << "Test 5 passed: Road and landmark risk combined" << endl;

    assert(grid.setRisk(7, 3, 12));

    int secondStreet = grid.getStreetId(7, 3);

    assert(firstStreet != secondStreet);

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets[0].id == secondStreet);
    assert(streets[0].totalRisk == 12);
    assert(streets[1].id == firstStreet);
    assert(streets[1].totalRisk == 9);
    cout << "Test 6 passed: Highest risk street first" << endl;

    for(size_t i = 1; i < streets.size(); i++){
        assert(streets[i - 1].totalRisk >= streets[i].totalRisk);
    }

    cout << "Test 7 passed: Descending risk order" << endl;

    assert(grid.setRisk(7, 3, 9));

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets[0].totalRisk == 9);
    assert(streets[1].totalRisk == 9);
    assert(streets[0].name < streets[1].name);
    cout << "Test 8 passed: Nonzero risk alphabetical tie" << endl;

    assert(grid.setRisk(7, 3, 2));

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets[0].id == firstStreet);
    assert(streets[0].totalRisk == 9);
    cout << "Test 9 passed: Dynamic ranking update" << endl;

    assert(findDangerStreets(grid, places, tree, 5, streets, err));
    assert(streets.size() == 5);
    assert(streets[0].id == firstStreet);
    cout << "Test 10 passed: Top 5 streets" << endl;

    assert(findDangerStreets(grid, places, tree, 1, streets, err));
    assert(streets.size() == 1);
    assert(streets[0].id == firstStreet);
    cout << "Test 11 passed: Top 1 street" << endl;

    assert(findDangerStreets(grid, places, tree, 100, streets, err));
    assert(streets.size() == 24);
    cout << "Test 12 passed: Limit greater than street count" << endl;

    assert(findDangerStreets(grid, places, tree, 0, streets, err));
    assert(streets.empty());
    cout << "Test 13 passed: Zero limit" << endl;

    assert(!findDangerStreets(grid, places, tree, -1, streets, err));
    assert(!err.empty());
    cout << "Test 14 passed: Negative limit rejected" << endl;

    Grid emptyGrid;

    assert(!findDangerStreets(emptyGrid, places, tree, 24, streets, err));
    assert(!err.empty());
    cout << "Test 15 passed: Empty grid rejected" << endl;

    PlaceStore emptyPlaces;

    assert(!findDangerStreets(grid, emptyPlaces, tree, 24, streets, err));
    assert(!err.empty());
    cout << "Test 16 passed: Empty places rejected" << endl;

    AreaTree incompleteTree;

    assert(!findDangerStreets(grid, places, incompleteTree, 24, streets, err));
    assert(!err.empty());
    cout << "Test 17 passed: Incomplete tree rejected" << endl;

    assert(grid.setRisk(2, 3, 0));
    assert(grid.setRisk(2, 4, 0));
    assert(grid.setRisk(7, 3, 0));

    assert(findDangerStreets(grid, places, tree, 24, streets, err));
    assert(streets.size() == 24);
    assert(err.empty());

    for(const auto& street : streets){
        assert(street.totalRisk == 0);
    }

    for(size_t i = 1; i < streets.size(); i++){
        assert(streets[i - 1].name < streets[i].name);
    }

    cout << "Test 18 passed: All risks cleared and ranking reset" << endl;
    cout << "\nAll 18 danger ranking tests passed!" << endl;

    return 0;
}
