
#include <iostream>
#include <cassert>
#include "server/algo/nearby.h"

using namespace std;

int main(){

    Grid emptyGrid;

    assert(findNearbyHazards(emptyGrid, 2, 3, 3).empty());
    cout << "Test 1 passed: Empty grid" << endl;

    Grid grid;
    string err;

    assert(grid.load("data/map.bin", err));

    assert(findNearbyHazards(grid, 2, 3, 3).empty());
    cout << "Test 2 passed: No hazards" << endl;

    assert(grid.addHazard(2, 3, POTHOLE, 1));

    auto result = findNearbyHazards(grid, 2, 3, 3);

    assert(result.size() == 1);
    assert(result[0].id == 1);
    assert(result[0].distance == 0);
    cout << "Test 3 passed: Starting cell hazard" << endl;

    assert(grid.addHazard(2, 4, FLOODING, 2));

    result = findNearbyHazards(grid, 2, 3, 3);

    assert(result.size() == 2);
    assert(result[1].id == 2);
    assert(result[1].distance == 1);
    cout << "Test 4 passed: Adjacent hazard" << endl;

    assert(grid.addHazard(2, 6, ACCIDENT, 3));

    result = findNearbyHazards(grid, 2, 3, 3);

    assert(result.size() == 3);
    assert(result[2].id == 3);
    assert(result[2].distance == 3);
    cout << "Test 5 passed: Hazard exactly at limit" << endl;

    result = findNearbyHazards(grid, 2, 3, 2);

    assert(result.size() == 2);
    cout << "Test 6 passed: Hazard beyond limit excluded" << endl;

    assert(grid.addHazard(2, 3, ACCIDENT, 4));

    result = findNearbyHazards(grid, 2, 3, 0);

    assert(result.size() == 2);
    assert(result[0].distance == 0);
    assert(result[1].distance == 0);
    assert(result[0].id != result[1].id);
    cout << "Test 7 passed: Multiple hazards on same cell" << endl;

    assert(findNearbyHazards(grid, 0, 0, 3).empty());
    cout << "Test 8 passed: Building as starting point" << endl;

    assert(findNearbyHazards(grid, -1, 3, 3).empty());
    assert(findNearbyHazards(grid, 20, 3, 3).empty());
    assert(findNearbyHazards(grid, 2, 20, 3).empty());
    cout << "Test 9 passed: Invalid coordinates" << endl;

    assert(findNearbyHazards(grid, 2, 3, -1).empty());
    cout << "Test 10 passed: Negative step limit" << endl;

    result = findNearbyHazards(grid, 2, 4, 0);

    assert(result.size() == 1);
    assert(result[0].id == 2);
    assert(result[0].distance == 0);
    cout << "Test 11 passed: Zero step limit" << endl;

    Grid walkingGrid;

    assert(walkingGrid.load("data/map.bin", err));
    assert(walkingGrid.addHazard(7, 3, POTHOLE, 5));

    result = findNearbyHazards(walkingGrid, 2, 3, 5);

    assert(result.empty());

    result = findNearbyHazards(walkingGrid, 2, 3, 7);

    assert(result.size() == 1);
    assert(result[0].distance == 7);
    cout << "Test 12 passed: Actual walking distance" << endl;

    result = findNearbyHazards(grid, 2, 3, 10);

    assert(result.size() == 4);

    for(size_t i = 1; i < result.size(); i++){
        assert(result[i - 1].distance <= result[i].distance);
    }

    cout << "Test 13 passed: Nearest-first ordering" << endl;

    result = findNearbyHazards(walkingGrid, 2, 3, 30);

    assert(result.size() == 1);
    assert(result[0].id == 5);
    cout << "Test 14 passed: No duplicate results" << endl;

    assert(grid.removeHazard(2, 3, POTHOLE, 1));

    result = findNearbyHazards(grid, 2, 3, 0);

    assert(result.size() == 1);
    assert(result[0].id == 4);
    cout << "Test 15 passed: Removed hazard excluded" << endl;

    cout << "\nAll 15 nearby hazard tests passed!" << endl;

    return 0;
}
