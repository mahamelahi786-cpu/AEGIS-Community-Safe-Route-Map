#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/hazard_service.h"

using namespace std;

int main(){
    Grid grid;
    string err;
    assert(grid.load("data/map.bin", err));
    ConfigRec config{

    };
    config.slot[CFG_MAX_SEVERITY] = 5;
    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_EXPIRY_HOURS] = 24;
    config.slot[CFG_NIGHT_MULT] = 20;
    config.slot[CFG_NIGHT_START] = 20;
    config.slot[CFG_NIGHT_END] = 6;
    config.slot[CFG_UTC_OFFSET] = 5;
    int64_t now = 36000;
    MapVersion version(now);
    char tempPath[] = "/tmp/aegis_service_XXXXXX";
    char* directory = mkdtemp(tempPath);

    assert(directory != nullptr);

    string folder = directory;

    {
        HazardStore store;
        EventLog log;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));

        EventRec event{};
        HazardRec hazard{};
        assert(validateHazardReport(grid, config, 1, 2, 3, POTHOLE, 4, err));
        cout << "Test 1 passed: Valid report" << endl;

        assert(!validateHazardReport(grid, config, 0, 2, 3, POTHOLE, 4, err));
        cout << "Test 2 passed: Invalid user" << endl;
        assert(!validateHazardReport(grid, config, 1, -1, 3, POTHOLE, 4, err));
        assert(!validateHazardReport(grid, config, 1, 20, 3, POTHOLE, 4, err));
        cout << "Test 3 passed: Invalid coordinates" << endl;
      
        assert(!validateHazardReport(grid, config, 1, 0, 0, POTHOLE, 4, err));
        cout << "Test 4 passed: Building rejection" << endl;

        assert(!validateHazardReport(grid, config, 1, 2, 3, 9, 4, err));
        cout << "Test 5 passed: Invalid hazard type" << endl;

        assert(!validateHazardReport(grid, config, 1, 2, 3, POTHOLE, 0, err));
        assert(!validateHazardReport(grid, config, 1, 2, 3, POTHOLE, 6, err));

        cout << "Test 6 passed: Invalid severity" << endl;
        assert(prepareReportEvent(grid, store, log, config, 1, 2, 3, POTHOLE, 4, now, event, err));

        assert(event.evType == EV_REPORT);
        assert(event.targetId == 1);
        assert(event.valueB == now + 86400);

        assert(store.count() == 0);
        assert(log.lastSeq() == 0);

        cout << "Test 7 passed: Report preparation" << endl;
        int64_t oldVersion = version.getVersion();

        assert(saveReportEvent(event, log, store, grid, config, version, err));

        assert(store.count() == 1);
        assert(log.lastSeq() == 1);
        assert(store.get(1, hazard));

        assert(hazard.status == HAZARD_ACTIVE);
        assert(hazard.confirms == 0);
        assert(hazard.reporterId == 1);

        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        assert(grid.getRisk(2, 3) == 2);
        assert(version.getVersion() == oldVersion + 1);

        cout << "Test 8 passed: Report persistence" << endl;
        assert(findDuplicateHazard(grid, 2, 3, POTHOLE) == 1);

        assert(!prepareReportEvent(grid, store, log, config, 2, 2, 3, POTHOLE, 4, now, event, err));
        assert(store.count() == 1);
        assert(log.lastSeq() == 1);

        cout << "Test 9 passed: Duplicate report detection" << endl;
    
        assert(findDuplicateHazard(grid, 2, 3, ACCIDENT) == 0);

        cout << "Test 10 passed: Different hazard type" << endl;

        assert(findDuplicateHazard(grid, 2, 4, POTHOLE) == 0);

        cout << "Test 11 passed: Different hazard location" << endl;
        assert(!prepareConfirmEvent(store, log, config, 1, 1, now + 60, event, err));

        cout << "Test 12 passed: Self confirmation rejection" << endl;
        assert(prepareConfirmEvent(store, log, config, 1, 2, now + 60, event, err));
        assert(saveVoteEvent(event, log, store, grid, config, version, err));
        assert(store.get(1, hazard));
        assert(hazard.confirms == 1);
        assert(!isTrustedHazard(hazard, config));
        assert(hazard.expiresAt == now + 60 + 86400);
        assert(grid.getRisk(2, 3) == 2);
        cout << "Test 13 passed: First confirmation" << endl;

        assert(!prepareConfirmEvent(store, log, config, 1, 2, now + 120, event, err));
        assert(log.lastSeq() == 2);
        cout << "Test 14 passed: Duplicate confirmation rejection" << endl;
        
        assert(prepareConfirmEvent(store, log, config, 1, 3, now + 120, event, err));

        assert(saveVoteEvent(event, log, store, grid, config, version, err));

        assert(store.get(1, hazard));
        assert(hazard.confirms == 2);
        assert(isTrustedHazard(hazard, config));
        assert(grid.getRisk(2, 3) == 4);

        cout << "Test 15 passed: Trusted hazard" << endl;
        assert(!prepareConfirmEvent(store, log, config, 1, 4, hazard.expiresAt, event, err));

        cout << "Test 16 passed: Expired confirmation rejection" << endl;
        assert(prepareFixedVoteEvent(store, log, config, 1, 1, now + 180, event, err));
        assert(saveVoteEvent(event, log, store, grid, config, version, err));
        assert(store.get(1, hazard));
        assert(hazard.fixedVotes == 1);
        assert(isActiveHazard(hazard));

        cout << "Test 17 passed: First Fixed vote" << endl;
        
        assert(!prepareFixedVoteEvent(store, log, config, 1, 1,now + 200, event, err));

        cout << "Test 18 passed: Duplicate Fixed vote rejection" << endl;
        assert(prepareFixedVoteEvent(store, log, config, 1, 2, now + 240, event, err));

        assert(saveVoteEvent(event, log, store, grid, config, version, err));

        assert(store.get(1, hazard));
        assert(hazard.fixedVotes == 2);
        assert(hazard.status == HAZARD_FIXED);
        assert(hazard.resolvedAt == now + 240);

        assert(grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(grid.getRisk(2, 3) == 0);

        cout << "Test 19 passed: Hazard resolution" << endl;

        assert(!prepareConfirmEvent(store, log, config, 1, 4, now + 300, event, err));
        assert(!prepareFixedVoteEvent(store, log, config, 1, 4, now + 300, event, err));

        cout << "Test 20 passed: Inactive hazard vote rejection" << endl;

        assert(prepareReportEvent(grid, store, log, config, 4, 2, 3, POTHOLE, 3, now + 360, event, err));
        assert(event.targetId == 2);
        assert(saveReportEvent(event, log, store, grid, config, version, err));
        assert(store.count() == 2);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 2);

        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_FIXED);

        cout << "Test 21 passed: Report again with new ID" << endl;

        assert(log.lastSeq() == 6);

        assert(log.read(1, event));
        assert(event.evType == EV_REPORT);

        assert(log.read(3, event));
        assert(event.evType == EV_CONFIRM);

        assert(log.read(5, event));
        assert(event.evType == EV_FIXED_VOTE);
        assert(event.valueC == 1);

        assert(log.read(6, event));
        assert(event.targetId == 2);

        cout << "Test 22 passed: Event log consistency" << endl;

        assert(version.getVersion() == now * 1000 + 6);

        cout << "Test 23 passed: Map version consistency" << endl;
    }

    {
        HazardStore store;
        EventLog log;
        Grid newGrid;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));

        assert(newGrid.load("data/map.bin", err));
        assert(store.rebuildGrid(newGrid, err));

        assert(recalculateGridRisk(newGrid, store, config, now + 360, err));

        assert(store.count() == 2);
        assert(log.lastSeq() == 6);

        assert(newGrid.getActiveHazard(2, 3, POTHOLE) == 2);
        assert(newGrid.getRisk(2, 3) == 2);

        HazardRec oldHazard{};

        assert(store.get(1, oldHazard));
        assert(oldHazard.status == HAZARD_FIXED);

        cout << "Test 24 passed: Persistence after restart" << endl;
    }

    filesystem::remove_all(folder);

    cout << "\nAll 24 hazard service tests passed!" << endl;

    return 0;
}