#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/risk.h"
using namespace std;

// configuration for testing
ConfigRec makeConfig(){

    ConfigRec config{

    };
    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_NIGHT_MULT] = 20;
    config.slot[CFG_NIGHT_START] = 20;
    config.slot[CFG_NIGHT_END] = 6;
    config.slot[CFG_UTC_OFFSET] = 5;
    config.slot[CFG_MAX_SEVERITY] = 5;
    return config;
}

// create sample hazard
HazardRec makeHazard(uint32_t id, int x, int y, int type, int severity, int confirms){
    HazardRec hazard{

    };
    hazard.id = id;
    hazard.reporterId = 1;
    hazard.x = x;
    hazard.y = y;
    hazard.type = type;
    hazard.severity = severity;
    hazard.confirms = confirms;
    hazard.status = HAZARD_ACTIVE;
    hazard.createdAt = 100000;
    hazard.expiresAt = 186400;
    hazard.lastSeq = id;
    return hazard;
}

int main(){

    ConfigRec config = makeConfig();
    HazardRec hazard = makeHazard(1, 2, 3, POTHOLE, 4, 0);
    assert(calculateHazardRisk(hazard, config, false) == 2);
    cout << "Test 1 passed: Pending day risk" << endl;
    assert(calculateHazardRisk(hazard, config, true) == 4);
    cout << "Test 2 passed: Pending night risk" << endl;
    hazard.confirms = 2;
    assert(calculateHazardRisk(hazard, config, false) == 4);
    cout << "Test 3 passed: Trusted day risk" << endl;
    assert(calculateHazardRisk(hazard, config, true) == 8);
    cout << "Test 4 passed: Trusted night risk" << endl;
    hazard.status = HAZARD_FIXED;
    assert(calculateHazardRisk(hazard, config, false) == 0);
    assert(calculateHazardRisk(hazard, config, true) == 0);
    cout << "Test 5 passed: Inactive hazard risk" << endl;
    hazard.status = HAZARD_ACTIVE;
    hazard.severity = 1;
    hazard.confirms = 0;
    assert(calculateHazardRisk(hazard, config, false) == 1);
    cout << "Test 6 passed: Minimum risk" << endl;
    hazard.severity = 3;

    assert(calculateHazardRisk(hazard, config, false) == 2);
    cout << "Test 7 passed: Integer rounding" << endl;
    hazard.severity = 4;
    hazard.confirms = 2;

    config.slot[CFG_NIGHT_MULT] = 30;
    assert(calculateHazardRisk(hazard, config, true) == 12);
    config.slot[CFG_MIN_CONFIRMS] = 3;
    assert(calculateHazardRisk(hazard, config, true) == 6);
    config = makeConfig();
    cout << "Test 8 passed: Dynamic configuration" << endl;
    assert(isNightTime(0, config));            
    assert(!isNightTime(3600, config));        
    assert(!isNightTime(14 * 3600, config));   
    assert(isNightTime(15 * 3600, config));   
    assert(isNightTime(19 * 3600, config));   
    cout << "Test 9 passed: Day/night boundaries" << endl;
    char tempPath[] = "/tmp/aegis_risk_XXXXXX";
    char* directory = mkdtemp(tempPath);
    assert(directory != nullptr);
    string path = string(directory) + "/hazards.bin";

    {
        HazardStore store;
        Grid grid;
        string err;

        assert(store.open(path, err));
        assert(grid.load("data/map.bin", err));

        int risk = -1;
        assert(calculateCellRisk(grid, store, config, 2, 3, false, risk));
        assert(risk == 0);

        cout << "Test 10 passed: Empty cell risk" << endl;

        assert(calculateCellRisk(grid, store, config, 0, 0, false, risk));
        assert(risk == 0);
        assert(!calculateCellRisk(grid, store, config, -1, 0, false, risk));
        cout << "Test 11 passed: Building and invalid coordinates" << endl;
        HazardRec h1 = makeHazard(1, 2, 3, POTHOLE, 3, 2);
        HazardRec h2 = makeHazard(2, 2, 3, ROAD_BLOCKAGE, 5, 2);
        HazardRec h3 = makeHazard(3, 7, 4, ACCIDENT, 4, 0);

        assert(store.append(h1));
        assert(store.append(h2));
        assert(store.append(h3));

        assert(store.rebuildGrid(grid, err));

        assert(calculateCellRisk(grid, store, config, 2, 3, false, risk));
        assert(risk == 5);

        cout << "Test 12 passed: Maximum cell risk" << endl;
        assert(recalculateGridRisk(grid, store, config, 3600, err));

        assert(grid.getRisk(2, 3) == 5);
        assert(grid.getRisk(7, 4) == 2);
        assert(grid.getRisk(0, 0) == 0);

        cout << "Test 13 passed: Day grid risk" << endl;
        assert(recalculateGridRisk(grid, store, config, 0, err));

        assert(grid.getRisk(2, 3) == 10);
        assert(grid.getRisk(7, 4) == 4);
        cout << "Test 14 passed: Night grid risk" << endl;
        h2.status = HAZARD_FIXED;
        h2.resolvedAt = 110000;
        h2.lastSeq = 4;

        assert(store.update(h2));
        assert(grid.removeHazard(2, 3, ROAD_BLOCKAGE, 2));
        assert(recalculateGridRisk(grid, store, config, 3600, err));
        assert(grid.getRisk(2, 3) == 3);
        cout << "Test 15 passed: Risk after hazard resolution" << endl;
        assert(grid.addHazard(2, 4, FLOODING, 999));
        assert(!recalculateGridRisk(grid, store, config, 0, err));

        assert(grid.getRisk(2, 3) == 3);
        assert(grid.getRisk(7, 4) == 2);

        assert(grid.removeHazard(2, 4, FLOODING, 999));

        cout << "Test 16 passed: Failed update preserves grid" << endl;

        Grid emptyGrid;

        assert(!recalculateGridRisk(emptyGrid, store, config, 0, err));
        cout << "Test 17 passed: Unloaded grid" << endl;
    }

    filesystem::remove_all(directory);
    cout << "\nAll 17 risk tests passed!" << endl;

    return 0;
}