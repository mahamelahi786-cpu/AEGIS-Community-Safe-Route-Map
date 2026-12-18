#include <iostream>
#include <cassert>
#include <string>
#include "server/algo/route_response.h"

using namespace std;

int main(){

    Grid grid;
    string err;

    assert(grid.load("data/map.bin", err));

    ConfigRec config{};
    config.slot[CFG_RISK_THRESH] = 3;

    string response;

    response = buildRouteResponse(grid, config, 2, 3, 2, 4);

    assert(response.find("\"ok\":true") != string::npos);
    assert(response.find("\"shortest\":{") != string::npos);
    assert(response.find("\"safest\":{") != string::npos);

    cout << "Test 1 passed: Successful route response" << endl;

    assert(response.find("\"steps\":1") != string::npos);
    assert(response.find("\"maxRisk\":0") != string::npos);

    cout << "Test 2 passed: Route statistics" << endl;

    assert(response.find("\"path\":[{\"x\":2,\"y\":3},{\"x\":2,\"y\":4}]") != string::npos);

    cout << "Test 3 passed: Path coordinates" << endl;

    assert(response.find("\"withinThreshold\":true") != string::npos);
    assert(response.find("\"fallback\":false") != string::npos);
    assert(response.find("\"riskLimit\":0") != string::npos);
    assert(response.find("\"threshold\":3") != string::npos);

    cout << "Test 4 passed: Risk threshold information" << endl;

    assert(response.find("\"hazardIds\":[]") != string::npos);
    assert(response.find("\"hazardCells\":0") != string::npos);

    cout << "Test 5 passed: Empty hazard information" << endl;

    response = buildRouteResponse(grid, config, -1, 3, 2, 4);

    assert(response.find("\"ok\":false") != string::npos);
    assert(response.find("\"code\":\"INVALID_ENDPOINTS\"")   != string::npos);

    cout << "Test 6 passed: Invalid coordinates" << endl;

    response = buildRouteResponse(grid, config, 0, 0, 2, 4);

    assert(response.find("\"code\":\"INVALID_ENDPOINTS\"")   != string::npos);
    cout << "Test 7 passed: Building endpoint rejection" << endl;
    assert(grid.addHazard(2, 3, 1, 101));
    assert(grid.setRisk(2, 3, 2));

    response = buildRouteResponse(grid, config, 2, 3, 2, 4);

    assert(response.find("\"hazardIds\":[101]") != string::npos);
    assert(response.find("\"hazardCells\":1") != string::npos);
    assert(response.find("\"maxRisk\":2") != string::npos);

    cout << "Test 8 passed: Active hazard information" << endl;

    response = buildRouteResponse(grid, config, 2, 3, 2, 3);

    assert(response.find("\"steps\":0") != string::npos);
    assert(response.find("\"path\":[{\"x\":2,\"y\":3}]")   != string::npos);

    cout << "Test 9 passed: Same start and destination" << endl;

    assert(grid.setRisk(2, 3, 8));

    response = buildRouteResponse(grid, config, 2, 3, 2, 4);

    assert(response.find("\"fallback\":false") != string::npos);

    assert(response.find("Start or destination exceeds the configured risk threshold.") != string::npos);

    cout << "Test 9A passed: Risky endpoint warning" << endl;
        for(int y = 0; y < grid.getHeight(); y++){
            for(int x = 0; x < grid.getWidth(); x++){
                if(grid.isTraversable(x, y)){
                    assert(grid.setRisk(x, y, 5));
                }
            }
        }
    response = buildRouteResponse(grid, config, 2, 2, 7, 2);

    assert(response.find("\"fallback\":true") != string::npos);
    assert(response.find("\"withinThreshold\":false") != string::npos);
    assert(response.find("\"riskLimit\":-1") != string::npos);

    cout << "Test 10 passed: Fallback response" << endl;

    assert(response.find("Showing the shortest route instead.")   != string::npos);

    cout << "Test 11 passed: Fallback warning message" << endl;
    cout << "\nAll 12 route response tests passed!" << endl;
    cout << "\nSample JSON response:\n" << response << endl;

    return 0;
}