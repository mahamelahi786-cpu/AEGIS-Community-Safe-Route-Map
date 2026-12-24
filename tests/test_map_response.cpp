#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/map_response.h"

using namespace std;

int main(){

    MapVersion version(100000);
    assert(version.getVersion() == 100000000);
    cout << "Test 1 passed: Initial map version" << endl;
    version.increment();
    assert(version.getVersion() == 100000001);
    cout << "Test 2 passed: Version increment" << endl;
    assert(version.isUnchanged(100000001));
    assert(!version.isUnchanged(100000000));
    cout << "Test 3 passed: Version comparison" << endl;
    
    Grid emptyGrid;

    assert(buildStaticMapResponse(emptyGrid).find("MAP_NOT_LOADED") != string::npos);

    cout << "Test 4 passed: Unloaded map" << endl;

    Grid grid;
    string err;

    assert(grid.load("data/map.bin", err));
    string staticJson = buildStaticMapResponse(grid);

    assert(staticJson.find("\"width\":20") != string::npos);
    assert(staticJson.find("\"height\":20") != string::npos);

    cout << "Test 5 passed: Static map dimensions" << endl;
    assert(staticJson.find("\"terrain\":[") != string::npos);
    assert(staticJson.find("\"zone\":[") != string::npos);
    assert(staticJson.find("\"street\":[") != string::npos);

    cout << "Test 6 passed: Static map arrays" << endl;

    ConfigRec config{

    };

    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_NIGHT_MULT] = 20;
    config.slot[CFG_NIGHT_START] = 20;
    config.slot[CFG_NIGHT_END] = 6;
    config.slot[CFG_UTC_OFFSET] = 5;
    config.slot[CFG_REFRESH_SEC] = 2;
    config.slot[CFG_MAX_SEVERITY] = 5;
    config.slot[CFG_LOCK_MODE] = 0;

    char tempPath[] = "/tmp/aegis_map_XXXXXX";
    char* directory = mkdtemp(tempPath);
    assert(directory != nullptr);
    string path = string(directory) + "/hazards.bin";

    {
        HazardStore store;
        assert(store.open(path, err));
    
        string response = buildDynamicMapResponse(grid, store, config, version, -1, false);

        assert(response.find("\"hazards\":[]") != string::npos);
        assert(response.find("\"clusters\":[]") != string::npos);
        assert(response.find("\"risk\":[") != string::npos);
        assert(response.find("\"isNight\":false") != string::npos);

        assert(response.find("\"maxSeverity\":5,") != string::npos);
        cout << "Test 7 passed: Empty dynamic map" << endl;

        response = buildDynamicMapResponse(grid, store, config, version, version.getVersion(), false);
        assert(response == "{\"unchanged\":true}");
        cout << "Test 8 passed: Unchanged response" << endl;

        HazardRec hazard{

        };
        hazard.id = 1;
        hazard.reporterId = 10;
        hazard.x = 2;
        hazard.y = 3;
        hazard.type = POTHOLE;
        hazard.severity = 4;
        hazard.confirms = 2;
        hazard.status = HAZARD_ACTIVE;
        hazard.createdAt = 100000;
        hazard.expiresAt = 186400;
        hazard.lastSeq = 1;
        string hazardJson = buildHazardJson(
            hazard, config, false
        );

        assert(hazardJson.find("\"id\":1,") != string::npos);
        assert(hazardJson.find("\"name\":\"Pothole\"") != string::npos);
        assert(hazardJson.find("\"trusted\":true") != string::npos);
        assert(hazardJson.find("\"risk\":4,") != string::npos);

        cout << "Test 9 passed: Individual hazard JSON" << endl;

        assert(store.append(hazard));
        assert(store.rebuildGrid(grid, err));
        assert(recalculateGridRisk(grid, store, config, 3600, err));

        version.increment();
        response = buildDynamicMapResponse(grid, store, config, version, -1, false);

        assert(response.find("\"hazards\":[{") != string::npos);
        assert(response.find("\"name\":\"Pothole\"") != string::npos);
        assert(response.find("\"version\":100000002") != string::npos);

        assert(response.find("\"clusters\":[{") != string::npos);
        assert(response.find("\"totalRisk\":4") != string::npos);
        cout << "Test 10 passed: Active hazard response" << endl;
        assert(recalculateGridRisk(grid, store, config, 0, err));

        version.increment();

        response = buildDynamicMapResponse(
            grid, store, config, version, -1, true
        );

        assert(response.find("\"isNight\":true") != string::npos);
        assert(response.find("\"risk\":8,") != string::npos);

        assert(response.find("\"totalRisk\":8") != string::npos);
        cout << "Test 11 passed: Night risk response" << endl;

        config.slot[CFG_REFRESH_SEC] = 3;
        config.slot[CFG_MAX_SEVERITY] = 8;
        config.slot[CFG_LOCK_MODE] = 1;

        version.increment();

        response = buildDynamicMapResponse(
            grid, store, config, version, -1, true
        );

        assert(response.find("\"refreshSeconds\":3") != string::npos);
        assert(response.find("\"maxSeverity\":8,") != string::npos);
        assert(response.find("\"lockMode\":true") != string::npos);

        cout << "Test 12 passed: Dynamic settings" << endl;

        response = buildDynamicMapResponse(grid, store, config, version, -1, true);

    string expectedCluster = "\"clusters\":[{\"id\":1,\"size\":1,\"totalRisk\":8," "\"minX\":2,\"minY\":3,\"maxX\":2,\"maxY\":3," "\"cells\":[{\"x\":2,\"y\":3}]}]";

    assert(response.find(expectedCluster) != string::npos);
    cout << "Test 13 passed: Actual DFS cluster JSON integration" << endl;

        hazard.status = HAZARD_FIXED;
        hazard.resolvedAt = 110000;
        hazard.lastSeq = 2;

        assert(store.update(hazard));
        assert(store.rebuildGrid(grid, err));
        assert(recalculateGridRisk(grid, store, config, 3600, err));

        version.increment();

        response = buildDynamicMapResponse(
            grid, store, config, version, -1, false
        );

        assert(response.find("\"hazards\":[]") != string::npos);
        assert(grid.getRisk(2, 3) == 0);

        assert(response.find("\"clusters\":[]") != string::npos);
        cout << "Test 14 passed: Resolved hazard removed" << endl;
        assert(grid.addHazard(2, 4, FLOODING, 999));
        response = buildDynamicMapResponse(grid, store, config, version, -1, false);
        assert(response.find("STORAGE_ERROR") != string::npos);

        cout << "Test 15 passed: Invalid hazard reference" << endl;
    }

    filesystem::remove_all(directory);
    cout << "\nAll 15 map response tests passed!" << endl;

    return 0;
}