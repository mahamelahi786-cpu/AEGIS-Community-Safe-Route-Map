#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/algo/routes.h"

using namespace std;

int main(){
    string err;
    char tempPath[] = "/tmp/aegis_routes_XXXXXX";
    char* directory = mkdtemp(tempPath);

    assert(directory != nullptr);

    string folder = directory;
    string path = folder + "/map.bin";

    {
        FixedFile<MapCell> file;
        assert(file.open(path, err, 5 * 65536 + 3));
        for(int y = 0; y < 3; y++){
            for(int x = 0; x < 5; x++){
                MapCell cell{};

                cell.terrain = 1;
                cell.zoneId = 1;
                cell.streetId = 9;

                assert(file.append(cell));
            }
        }
    }

    Grid grid;

    assert(grid.load(path, err));

    ConfigRec config{};
    config.slot[CFG_RISK_THRESH] = 3;

    RouteResult route;
    RouteComparison comparison;

    route = bfsRoute(grid, 0, 1, 4, 1);

    assert(route.found);
    assert(route.steps == 4);
    assert(route.path.size() == 5);

    cout << "Test 1 passed: Shortest route" << endl;

    assert(route.path.front() == make_pair(0, 1));
    assert(route.path.back() == make_pair(4, 1));

    cout << "Test 2 passed: Correct route endpoints" << endl;

    for(size_t i = 1; i < route.path.size(); i++){

        int dx = abs(route.path[i].first - route.path[i - 1].first);

        int dy = abs(route.path[i].second - route.path[i - 1].second);

        assert(dx + dy == 1);
    }

    cout << "Test 3 passed: Four-direction movement" << endl;

    route = bfsRoute(grid, 2, 1, 2, 1);

    assert(route.found);
    assert(route.steps == 0);
    assert(route.path.size() == 1);

    cout << "Test 4 passed: Same start and destination" << endl;

    assert(!bfsRoute(grid, -1, 0, 4, 1).found);
    assert(!bfsRoute(grid, 0, 1, 5, 1).found);

    cout << "Test 5 passed: Invalid coordinates" << endl;

    assert(grid.setRisk(2, 1, 5));

    route = bfsRoute(grid, 0, 1, 4, 1);

    assert(route.found);
    assert(route.steps == 4);
    assert(route.maxRisk == 5);

    cout << "Test 6 passed: Shortest route ignores risk restriction" << endl;

    route = bfsRoute(grid, 0, 1, 4, 1, 0);

    assert(route.found);
    assert(route.steps == 6);
    assert(route.maxRisk == 0);

    cout << "Test 7 passed: Risk-free alternative route" << endl;

    assert(dfsReachable(grid, 0, 1, 4, 1, 0));

    cout << "Test 8 passed: DFS reachability" << endl;

    comparison = findRoutes(grid, config, 0, 1, 4, 1);

    assert(comparison.shortest.steps == 4);
    assert(comparison.safest.steps == 6);
    assert(comparison.withinThreshold);
    assert(!comparison.fallback);
    assert(comparison.riskLimit == 0);

    cout << "Test 9 passed: Shortest and safest comparison" << endl;

    assert(grid.setRisk(2, 0, 2));
    assert(grid.setRisk(2, 2, 3));

    comparison = findRoutes(grid, config, 0, 1, 4, 1);

    assert(comparison.withinThreshold);
    assert(comparison.riskLimit == 2);
    assert(comparison.safest.maxRisk == 2);
    assert(comparison.safest.steps == 6);

    cout << "Test 10 passed: Minimum feasible risk limit" << endl;

    assert(!dfsReachable(grid, 0, 1, 4, 1, 1));
    assert(dfsReachable(grid, 0, 1, 4, 1, 2));

    cout << "Test 11 passed: DFS risk threshold enforcement" << endl;

    config.slot[CFG_RISK_THRESH] = 1;

    comparison = findRoutes(grid, config, 0, 1, 4, 1);

    assert(comparison.shortest.found);
    assert(comparison.safest.found);
    assert(comparison.fallback);
    assert(!comparison.withinThreshold);
    assert(comparison.riskLimit == -1);
    assert(comparison.safest.path == comparison.shortest.path);

    cout << "Test 12 passed: Shortest route fallback" << endl;

    assert(grid.setRisk(2, 0, 0));
    assert(grid.setRisk(2, 1, 0));
    assert(grid.setRisk(2, 2, 0));

    assert(grid.setRisk(0, 1, 8));
    assert(grid.setRisk(4, 1, 9));

    route = bfsRoute(grid, 0, 1, 4, 1, 0);

    assert(route.found);
    assert(route.steps == 4);
    assert(route.maxRisk == 9);

    assert(dfsReachable(grid, 0, 1, 4, 1, 0));

    cout << "Test 13 passed: Endpoint risk exemption" << endl;

    comparison = findRoutes(grid, config, 0, 1, 4, 1);

    assert(comparison.withinThreshold);
    assert(comparison.riskLimit == 0);
    assert(comparison.safest.maxRisk == 9);

    cout << "Test 14 passed: Endpoint risk included in statistics" << endl;

    assert(grid.addHazard(1, 1, 1, 101));
    assert(grid.addHazard(1, 1, 2, 102));
    assert(grid.addHazard(3, 1, 1, 103));

    assert(grid.setRisk(1, 1, 2));
    assert(grid.setRisk(3, 1, 1));

    route = bfsRoute(grid, 0, 1, 4, 1);

    assert(route.hazardCells == 2);
    assert(route.hazardIds.size() == 3);

    assert(route.hazardIds[0] == 101);
    assert(route.hazardIds[1] == 102);
    assert(route.hazardIds[2] == 103);

    cout << "Test 15 passed: Route hazard statistics" << endl;

    Grid emptyGrid;

    assert(!bfsRoute(emptyGrid, 0, 0, 1, 1).found);
    assert(!dfsReachable(emptyGrid, 0, 0, 1, 1, 3));

    cout << "Test 16 passed: Empty grid protection" << endl;

    string blockedPath = folder + "/blocked.bin";

    {
        FixedFile<MapCell> file;
        assert(file.open(blockedPath, err, 5 * 65536 + 3));
        for(int y = 0; y < 3; y++){
            for(int x = 0; x < 5; x++){
                MapCell cell{};
                cell.terrain = (x == 2) ? 0 : 1;
                cell.zoneId = 1;
                cell.streetId = (x == 2) ? 0 : 9;

                assert(file.append(cell));
            }
        }
    }

    Grid blockedGrid;

    assert(blockedGrid.load(blockedPath, err));

    assert(!bfsRoute(blockedGrid, 2, 1, 4, 1).found);
    assert(!bfsRoute(blockedGrid, 0, 1, 2, 1).found);

    cout << "Test 17 passed: Building endpoint rejection" << endl;

    assert(!bfsRoute(blockedGrid, 0, 1, 4, 1).found);
    assert(!dfsReachable(blockedGrid, 0, 1, 4, 1, 3));

    cout << "Test 18 passed: Disconnected map" << endl;

    comparison = findRoutes(blockedGrid, config, 0, 1, 4, 1);

    assert(!comparison.shortest.found);
    assert(!comparison.safest.found);
    assert(!comparison.fallback);

    cout << "Test 19 passed: No route available" << endl;

    Grid city;

    assert(city.load("data/map.bin", err));

    route = bfsRoute(city, 2, 2, 17, 17);

    assert(route.found);
    assert(route.steps == 30);

    cout << "Test 20 passed: Actual city shortest route" << endl;

    for(const auto& cell : route.path){
        assert(city.isTraversable(cell.first, cell.second));
    }

    cout << "Test 21 passed: Actual route avoids buildings" << endl;

    assert(dfsReachable(city, 2, 2, 17, 17, 0));

    comparison = findRoutes(city, config, 2, 2, 17, 17);

    assert(comparison.shortest.found);
    assert(comparison.safest.found);
    assert(comparison.withinThreshold);
    assert(comparison.riskLimit == 0);
    assert(comparison.safest.steps == 30);

    cout << "Test 22 passed: Actual city safest route" << endl;

    route = bfsRoute(city, 2, 3, 7, 3);

    assert(route.found);
    assert(route.steps == 7);

    cout << "Test 23 passed: Landmark to landmark routing" << endl;

    filesystem::remove_all(folder);

    cout << "\nAll 23 routing tests passed!" << endl;

    return 0;
}