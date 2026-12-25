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

    ConfigRec config{};
    config.slot[CFG_MAX_SEVERITY] = 5;
    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_EXPIRY_HOURS] = 24;
    config.slot[CFG_NIGHT_MULT] = 20;
    config.slot[CFG_NIGHT_START] = 20;
    config.slot[CFG_NIGHT_END] = 6;
    config.slot[CFG_UTC_OFFSET] = 5;

    int64_t now = 36000;
    MapVersion version(now);

    char path[] = "/tmp/aegis-history-integration-XXXXXX";
    char* directory = mkdtemp(path);

    assert(directory != nullptr);

    string folder = directory;

    {
        HazardStore store;
        EventLog log;
        HazardHistory history;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));
        assert(history.rebuild(log, err));

        EventRec event{};
        HazardRec hazard{};

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 3, POTHOLE, 4, now, event, err));
        assert(saveReportEvent(event, log, store, grid, config, version, err));

        assert(history.sync(log, err));
        assert(history.getHazardHistory(1)->size() == 1);
        assert(history.getUserHistory(1)->size() == 1);

        cout << "Test 1 passed: Report synchronized with persistent DLL\n";

        assert(prepareConfirmEvent(store, log, config, 1, 2, now + 60, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));

        assert(history.sync(log, err));
        assert(history.hasVoted(1, 2, EV_CONFIRM));
        assert(history.getHazardHistory(1)->size() == 2);

        cout << "Test 2 passed: Confirmation through persistent DLL\n";

        uint32_t previousSeq = log.lastSeq();

        assert(!prepareConfirmEvent(store, log, config, 1, 2, now + 120, event, err, &history));
        assert(err == "You have already confirmed this hazard");
        assert(log.lastSeq() == previousSeq);
        assert(history.getHazardHistory(1)->size() == 2);

        cout << "Test 3 passed: Duplicate confirmation rejected\n";

        assert(prepareConfirmEvent(store, log, config, 1, 3, now + 120, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));

        assert(history.getLastProcessedSeq() < log.lastSeq());

        assert(!prepareConfirmEvent(store, log, config, 1, 3, now + 180, event, err, &history));
        assert(history.getLastProcessedSeq() == log.lastSeq());
        assert(history.hasVoted(1, 3, EV_CONFIRM));

        cout << "Test 4 passed: Automatic synchronization before vote checking\n";

        assert(store.get(1, hazard));
        assert(hazard.confirms == 2);
        assert(isTrustedHazard(hazard, config));

        cout << "Test 5 passed: Trusted hazard functionality preserved\n";

        assert(prepareFixedVoteEvent(store, log, config, 1, 2, now + 240, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));

        assert(history.sync(log, err));
        assert(history.hasVoted(1, 2, EV_CONFIRM));
        assert(history.hasVoted(1, 2, EV_FIXED_VOTE));

        cout << "Test 6 passed: Independent confirmation and Fixed votes\n";

        previousSeq = log.lastSeq();

        assert(!prepareFixedVoteEvent(store, log, config, 1, 2, now + 300, event, err, &history));
        assert(err == "You have already voted Fixed");
        assert(log.lastSeq() == previousSeq);
        assert(history.getHazardHistory(1)->size() == 4);

        cout << "Test 7 passed: Duplicate Fixed vote rejected\n";

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 4, FLOODING, 3, now + 360, event, err));
        assert(saveReportEvent(event, log, store, grid, config, version, err));

        assert(history.sync(log, err));
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getHazardHistory(2)->size() == 1);

        cout << "Test 8 passed: Multiple reports in user history\n";

        assert(prepareConfirmEvent(store, log, config, 2, 2, now + 420, event, err, &history));
        assert(saveVoteEvent(event, log, store, grid, config, version, err, &history));

        assert(history.sync(log, err));
        assert(history.hasVoted(2, 2, EV_CONFIRM));
        assert(history.getHazardHistory(1)->size() == 4);
        assert(history.getHazardHistory(2)->size() == 2);

        cout << "Test 9 passed: Independent hazard histories\n";

        assert(history.getUserHistory(2)->size() == 3);
        assert(history.getUserHistory(3)->size() == 1);
        cout << "Test 10 passed: Votes included in user activity history\n";
    }

    {
        HazardStore store;
        EventLog log;
        HazardHistory history;
        Grid newGrid;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));

        assert(newGrid.load("data/map.bin", err));
        assert(store.rebuildGrid(newGrid, err));
        assert(recalculateGridRisk(newGrid, store, config, now + 480, err));

        assert(history.rebuild(log, err));

        assert(history.getHazardHistory(1)->size() == 4);
        assert(history.getHazardHistory(2)->size() == 2);
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 3);
        assert(history.getUserHistory(3)->size() == 1);

        cout << "Test 11 passed: Persistent histories reconstructed after restart\n";

        EventRec event{};

        assert(!prepareConfirmEvent(store, log, config, 1, 2, now + 480, event, err, &history));
        assert(err == "You have already confirmed this hazard");

        cout << "Test 12 passed: Duplicate confirmation rejected after restart\n";

        assert(!prepareFixedVoteEvent(store, log, config, 1, 2, now + 480, event, err, &history));
        assert(err == "You have already voted Fixed");

        cout << "Test 13 passed: Duplicate Fixed vote rejected after restart\n";

        MapVersion newVersion(now + 480);

        assert(prepareFixedVoteEvent(store, log, config, 1, 3, now + 540, event, err, &history));
        assert(saveVoteEvent(event, log, store, newGrid, config, newVersion, err, &history));

        assert(history.sync(log, err));

        HazardRec hazard{};
        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_FIXED);
        assert(history.getHazardHistory(1)->size() == 5);
        assert(newGrid.getActiveHazard(2, 3, POTHOLE) == 0);

        cout << "Test 14 passed: New Fixed vote resolves hazard after restart\n";

        assert(newGrid.getActiveHazard(2, 4, FLOODING) == 2);
        assert(history.getHazardHistory(2)->size() == 2);
        assert(history.getUserHistory(1)->size() == 2);
        assert(history.getUserHistory(2)->size() == 3);
        assert(history.getUserHistory(3)->size() == 2);

        cout << "Test 15 passed: Other hazards and user activity history preserved\n";
    }

    filesystem::remove_all(folder);

    cout << "\nAll 15 history integration tests passed!\n";

    return 0;
}
