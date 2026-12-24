#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/insight_response.h"
using namespace std;
HazardRec makeInsightHazard(uint32_t id, int x, int y, int type, int severity, int64_t createdAt){
    HazardRec hazard{};

    hazard.id = id;
    hazard.reporterId = 1;
    hazard.x = x;
    hazard.y = y;
    hazard.type = type;
    hazard.severity = severity;
    hazard.createdAt = createdAt;
    hazard.expiresAt = createdAt + 3600;
    hazard.status = 1;

    return hazard;
}

int main(){
    Grid grid;
    PlaceStore places;
    AreaTree tree;
    HazardStore store;
    string err;

    assert(grid.load("data/map.bin", err));
    assert(places.load("data/places.bin", err));
    assert(places.buildAreaTree(tree, err));

    char tempPath[] = "/tmp/aegis-insight-XXXXXX";

    assert(mkdtemp(tempPath) != nullptr);

    string directory = tempPath;

    assert(store.open(directory + "/hazards.bin", err));

    ConfigRec config{};

    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_NIGHT_MULT] = 15;
    config.slot[CFG_MAX_SEVERITY] = 5;

    string response;

    response = buildNearbyResponse(grid, store, config, false, 2, 3, 3);

    assert(response.find("\"ok\":true") != string::npos);
    assert(response.find("\"count\":0") != string::npos);
    assert(response.find("\"hazards\":[]") != string::npos);
    cout << "Test 1 passed: Empty nearby response" << endl;

    response = buildHotZonesResponse(grid, places, tree, 5);

    assert(response.find("\"ok\":true") != string::npos);
    assert(response.find("\"count\":5") != string::npos);
    cout << "Test 2 passed: Top 5 zones response" << endl;

    response = buildDangerResponse(grid, places, tree, 24);

    assert(response.find("\"ok\":true") != string::npos);
    assert(response.find("\"count\":24") != string::npos);
    cout << "Test 3 passed: All streets response" << endl;

    response = buildHazardsResponse(store, config, false, "severity");

    assert(response.find("\"ok\":true") != string::npos);
    assert(response.find("\"hazards\":[]") != string::npos);
    cout << "Test 4 passed: Empty hazard list" << endl;

    HazardRec first = makeInsightHazard(1, 2, 3, POTHOLE, 5, 100);
    HazardRec second = makeInsightHazard(2, 2, 4, FLOODING, 3, 200);
    HazardRec third = makeInsightHazard(3, 7, 3, ACCIDENT, 4, 300);

    assert(store.append(first));
    assert(store.append(second));
    assert(store.append(third));

    assert(grid.addHazard(2, 3, POTHOLE, 1));
    assert(grid.addHazard(2, 4, FLOODING, 2));
    assert(grid.addHazard(7, 3, ACCIDENT, 3));

    response = buildNearbyResponse(grid, store, config, false, 2, 3, 1);

    assert(response.find("\"count\":2") != string::npos);
    assert(response.find("\"distance\":0") != string::npos);
    assert(response.find("\"distance\":1") != string::npos);
    assert(response.find("\"id\":3") == string::npos);
    cout << "Test 5 passed: Nearby distance and range filtering" << endl;

    response = buildNearbyResponse(grid, store, config, false, 2, 3, 0);

    assert(response.find("\"count\":1") != string::npos);
    assert(response.find("\"id\":1") != string::npos);
    cout << "Test 6 passed: Zero step nearby response" << endl;

    response = buildNearbyResponse(grid, store, config, false, 0, 0, 3);

    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 7 passed: Building coordinate rejected" << endl;

    response = buildNearbyResponse(grid, store, config, false, 2, 3, -1);

    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 8 passed: Negative steps rejected" << endl;

    response = buildHazardsResponse(store, config, false, "severity");

    assert(response.find("\"count\":3") != string::npos);
    assert(response.find("\"id\":1") < response.find("\"id\":3"));
    assert(response.find("\"id\":3") < response.find("\"id\":2"));
    cout << "Test 9 passed: Severity sorted JSON" << endl;

    response = buildHazardsResponse(store, config, false, "newest");

    assert(response.find("\"count\":3") != string::npos);
    assert(response.find("\"id\":3") < response.find("\"id\":2"));
    assert(response.find("\"id\":2") < response.find("\"id\":1"));
    cout << "Test 10 passed: Newest sorted JSON" << endl;

    response = buildHazardsResponse(store, config, false, "invalid");

    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 11 passed: Invalid sorting order rejected" << endl;

    assert(grid.setRisk(2, 3, 3));
    assert(grid.setRisk(2, 4, 2));

    response = buildHotZonesResponse(grid, places, tree, 1);

    assert(response.find("\"count\":1") != string::npos);
    assert(response.find("\"totalRisk\":5") != string::npos);
    cout << "Test 12 passed: Dynamic hot zone risk" << endl;

    response = buildDangerResponse(grid, places, tree, 1);

    assert(response.find("\"count\":1") != string::npos);
    assert(response.find("\"totalRisk\":5") != string::npos);
    cout << "Test 13 passed: Dynamic danger ranking risk" << endl;

    first.status = 2;
    first.resolvedAt = 400;

    assert(store.update(first));
    assert(grid.removeHazard(2, 3, POTHOLE, 1));
    assert(grid.setRisk(2, 3, 0));

    response = buildHazardsResponse(store, config, false, "severity");

    assert(response.find("\"count\":2") != string::npos);
    assert(response.find("\"id\":1") == string::npos);
    cout << "Test 14 passed: Resolved hazard excluded" << endl;

    response = buildNearbyResponse(grid, store, config, false, 2, 3, 1);

    assert(response.find("\"count\":1") != string::npos);
    assert(response.find("\"id\":2") != string::npos);
    assert(response.find("\"id\":1") == string::npos);
    cout << "Test 15 passed: Resolved hazard excluded from nearby" << endl;

    response = buildHotZonesResponse(grid, places, tree, 1);

    assert(response.find("\"totalRisk\":2") != string::npos);
    cout << "Test 16 passed: Zone ranking updated after resolution" << endl;

    response = buildDangerResponse(grid, places, tree, 1);

    assert(response.find("\"totalRisk\":2") != string::npos);
    cout << "Test 17 passed: Street ranking updated after resolution" << endl;

    response = buildHotZonesResponse(grid, places, tree, -1);
    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 18 passed: Invalid hot zones limit rejected" << endl;

    response = buildDangerResponse(grid, places, tree, -1);

    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 19 passed: Invalid danger limit rejected" << endl;
    assert(grid.addHazard(2, 5, POTHOLE, 999));
    response = buildNearbyResponse(grid, store, config, false, 2, 3, 3);

    assert(response.find("\"ok\":false") != string::npos);
    cout << "Test 20 passed: Invalid storage reference rejected" << endl;
    filesystem::remove_all(directory);
    cout << "\nAll 20 insight response tests passed!" << endl;
    return 0;
}
