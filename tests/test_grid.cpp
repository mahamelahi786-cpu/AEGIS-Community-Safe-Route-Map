#include <iostream>
#include <cassert>
#include "server/ds/grid.h"
using namespace std;

int main(){

    Grid grid;
    assert(grid.getWidth() == 0);
    assert(grid.getHeight() == 0);
    assert(grid.size() == 0);
    assert(grid.empty());
    assert(!grid.inBounds(0, 0));

    cout << "Empty grid test passed!" << endl;
    string err;

    if(!grid.load("data/map.bin", err)){
        cerr << err << endl;
        return 1;
    }
    assert(grid.getWidth() == 20);
    assert(grid.getHeight() == 20);
    assert(grid.size() == 400);
    assert(!grid.empty());
    assert(grid.inBounds(0, 0));
    assert(grid.inBounds(19, 19));
    assert(!grid.inBounds(20, 20));
    assert(!grid.inBounds(-1, 5));
    cout << "Map loading test passed!" << endl;
    cout << "Width: " << grid.getWidth() << endl;
    cout << "Height: " << grid.getHeight() << endl;
    cout << "Total cells: " << grid.size() << endl;
    
    assert(grid.getCell(0, 0)->terrain == 0);
    assert(grid.getCell(2, 0)->terrain == 1);
    assert(grid.getCell(2, 3)->terrain == 2);
    assert(grid.getCell(-1, 0) == nullptr);
    assert(grid.getCell(20, 20) == nullptr);

    cout << "Cell access tests passed!" << endl;
    assert(!grid.isTraversable(0, 0));
    assert(grid.isTraversable(2, 0));
    assert(grid.isTraversable(2, 3));
    assert(!grid.isTraversable(-1, 0));
    cout << "Traversability tests passed!" << endl;
    
    assert(grid.getZoneId(2, 3) == 1);
    assert(grid.getStreetId(2, 3) == 9);
    assert(grid.getStreetId(0, 0) == 0);
    assert(grid.getZoneId(-1, 0) == -1);
    assert(grid.getStreetId(-1, 0) == -1);
    cout << "Zone and street tests passed!" << endl;
   
    assert(grid.getNeighbours(2, 2).size() == 4);
    assert(grid.getNeighbours(2, 0).size() == 1);
    assert(grid.getNeighbours(2, 1).size() == 2);
    assert(grid.getNeighbours(0, 0).empty());
    assert(grid.getNeighbours(-1, 0).empty());

    cout << "Neighbour tests passed!" << endl;

    assert(grid.getActiveHazard(2, 3, 1) == 0);

    assert(grid.addHazard(2, 3, 1, 15));
    assert(grid.getActiveHazard(2, 3, 1) == 15);

    assert(!grid.addHazard(2, 3, 1, 20));

    assert(grid.addHazard(2, 3, 3, 23));
    assert(grid.getActiveHazard(2, 3, 3) == 23);

    assert(!grid.addHazard(0, 0, 1, 10));
    assert(!grid.addHazard(-1, 0, 1, 10));
    assert(!grid.addHazard(2, 3, 9, 10));
    assert(!grid.addHazard(2, 3, 0, 10));
    assert(!grid.addHazard(2, 3, 1, 0));

    assert(!grid.removeHazard(2, 3, 1, 99));

    assert(grid.removeHazard(2, 3, 1, 15));
    assert(grid.getActiveHazard(2, 3, 1) == 0);
    assert(grid.getActiveHazard(2, 3, 3) == 23);

    cout << "Hazard overlay tests passed!" << endl;
    assert(grid.getRisk(2, 3) == 0);
    assert(grid.setRisk(2, 3, 5));
    assert(grid.getRisk(2, 3) == 5);
    assert(!grid.setRisk(2, 3, -1));
    assert(!grid.setRisk(0, 0, 5));
    assert(grid.getRisk(-1, 0) == -1);
    cout << "Risk tests passed!" << endl;

    int buildings = 0;
    int roads = 0;
    int landmarks = 0;

    for(int y = 0; y < grid.getHeight(); y++){

        for(int x = 0; x < grid.getWidth(); x++){

            const MapCell* cell = grid.getCell(x, y);

            assert(cell != nullptr);

            if(cell->terrain == 0){
                buildings++;
            }
            else if(cell->terrain == 1){
                roads++;
            }
            else if(cell->terrain == 2){
                landmarks++;
            }
        }
    }

    assert(buildings == 256);
    assert(roads == 132);
    assert(landmarks == 12);
    cout << "Full map validation passed!" << endl;
    cout << "Buildings: " << buildings << endl;
    cout << "Roads: " << roads << endl;
    cout << "Landmarks: " << landmarks << endl;
    assert(!grid.load("data/nonexistent_map.bin", err));
    assert(grid.getWidth() == 20);
    assert(grid.getHeight() == 20);
    assert(grid.size() == 400);
    assert(grid.getActiveHazard(2, 3, 3) == 23);
    assert(grid.getRisk(2, 3) == 5);
    cout << "Failed reload preservation test passed!" << endl;
    assert(grid.load("data/map.bin", err));
    assert(grid.getActiveHazard(2, 3, 3) == 0);
    assert(grid.getRisk(2, 3) == 0);
    cout << "Overlay reset test passed!" << endl;
    return 0;
}