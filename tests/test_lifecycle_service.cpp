#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/lifecycle_service.h"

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

    char tempPath[] = "/tmp/aegis_lifecycle_XXXXXX";
    char* directory = mkdtemp(tempPath);

    assert(directory != nullptr);

    string folder = directory;

    {
        HazardStore store;
        EventLog log;
        UndoManager undoManager;
        ExpiryManager expiryManager;
        RecycleManager recycleManager;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));

        EventRec event{};
        HazardRec hazard{};

        int expiredCount = 0;

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 3, POTHOLE, 4, now, event, err));

        assert(saveReportWithManagers(event, log, store, grid, config, version, undoManager, expiryManager, err));

        assert(store.count() == 1);
        assert(undoManager.size(1) == 1);
        assert(expiryManager.size() == 1);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 1);
        assert(grid.getRisk(2, 3) == 2);

        cout << "Test 1 passed: Report manager synchronization" << endl;

        assert(store.get(1, hazard));

        int64_t originalExpiry = hazard.expiresAt;

        assert(prepareConfirmEvent(store, log, config, 1, 2, now + 60, event, err));

        assert(saveVoteWithManagers(event, log, store, grid, config, version, expiryManager, err));

        assert(store.get(1, hazard));
        assert(hazard.confirms == 1);
        assert(hazard.expiresAt == originalExpiry + 60);
        assert(expiryManager.size() == 2);

        cout << "Test 2 passed: Confirmation expiry scheduling" << endl;

        uint32_t oldSeq = log.lastSeq();

        assert(!processUndo(undoManager, recycleManager, store, log, grid, config, version, 1, now + 120, err));

        assert(log.lastSeq() == oldSeq);
        assert(undoManager.size(1) == 1);
        assert(!err.empty());
        cout << "Test 3 passed: Confirmed hazard cannot be undone" << endl;

        assert(processExpiredHazards(expiryManager, store, log, grid, config, version, originalExpiry, expiredCount, err));

        assert(expiredCount == 0);
        assert(expiryManager.size() == 1);
        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_ACTIVE);

        cout << "Test 4 passed: Stale expiry entry skipped" << endl;

        int64_t actualExpiry = hazard.expiresAt;
        int64_t oldVersion = version.getVersion();

        assert(processExpiredHazards(expiryManager, store, log, grid, config, version, actualExpiry, expiredCount, err));

        assert(expiredCount == 1);
        assert(expiryManager.empty());
        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);
        assert(hazard.resolvedAt == actualExpiry);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(grid.getRisk(2, 3) == 0);
        assert(version.getVersion() == oldVersion + 1);
        assert(recycleManager.empty());

        cout << "Test 5 passed: Actual expiry processing" << endl;

        now = actualExpiry + 60;

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 3, POTHOLE, 4, now, event, err));

        assert(saveReportWithManagers(event, log, store, grid, config, version, undoManager, expiryManager, err));

        assert(prepareReportEvent(grid, store, log, config, 1, 2, 4, POTHOLE, 4, now + 10, event, err));

        assert(saveReportWithManagers(event, log, store, grid, config, version, undoManager, expiryManager, err));

        assert(store.count() == 3);
        assert(undoManager.size(1) == 3);

        cout << "Test 6 passed: Multiple reports recorded" << endl;

        assert(processUndo(undoManager, recycleManager, store, log, grid, config, version, 1, now + 20, err));

        assert(store.get(3, hazard));
        assert(hazard.status == HAZARD_UNDONE);
        assert(grid.getActiveHazard(2, 4, POTHOLE) == 0);
        assert(undoManager.size(1) == 2);
        assert(recycleManager.size() == 1);

        assert(store.get(2, hazard));
        assert(hazard.status == HAZARD_ACTIVE);

        cout << "Test 7 passed: LIFO undo operation" << endl;

        oldSeq = log.lastSeq();
        oldVersion = version.getVersion();

        assert(!processAdminRemoval(recycleManager, store, log, grid, config, version, 2, false, 2, now + 30, err));

        assert(log.lastSeq() == oldSeq);
        assert(version.getVersion() == oldVersion);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 2);

        cout << "Test 8 passed: Unauthorized removal rejected" << endl;

        assert(processAdminRemoval(recycleManager, store, log, grid, config, version, 99, true, 2, now + 40, err));

        assert(store.get(2, hazard));
        assert(hazard.status == HAZARD_REMOVED);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(recycleManager.size() == 2);

        cout << "Test 9 passed: Admin removal" << endl;

        oldSeq = log.lastSeq();

        assert(!processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 2, false, now + 50, err));

        assert(log.lastSeq() == oldSeq);
        assert(recycleManager.size() == 2);

        cout << "Test 10 passed: Unauthorized restoration rejected" << endl;

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 60, err));

        assert(store.get(2, hazard));
        assert(hazard.status == HAZARD_ACTIVE);
        assert(hazard.resolvedAt == 0);
        assert(hazard.expiresAt == now + 60 + 86400);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 2);
        assert(recycleManager.size() == 1);
        assert(undoManager.size(1) == 1);
        assert(store.count() == 3);

        cout << "Test 11 passed: Removed hazard restored" << endl;

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 70, err));

        assert(store.get(3, hazard));
        assert(hazard.status == HAZARD_ACTIVE);
        assert(grid.getActiveHazard(2, 4, POTHOLE) == 3);
        assert(recycleManager.empty());
        assert(undoManager.size(1) == 2);

        cout << "Test 12 passed: Undone hazard restored" << endl;

        assert(undoManager.getNextUndo(store, 1, now + 80, hazard, err));

        assert(hazard.id == 3);

        cout << "Test 13 passed: Restored undo ordering" << endl;

        for(int i = 0; i < 5; i++){
            int64_t time = now + 100 + i * 20;
            assert(processUndo(undoManager, recycleManager, store, log, grid, config, version, 1, time, err));

            assert(store.get(3, hazard));
            assert(hazard.status == HAZARD_UNDONE);
            assert(undoManager.size(1) == 1);
            assert(recycleManager.size() == 1);

            assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, time + 10, err));

            assert(store.get(3, hazard));
            assert(hazard.status == HAZARD_ACTIVE);
            assert(undoManager.size(1) == 2);
            assert(recycleManager.empty());
        }

        assert(store.count() == 3);

        cout << "Test 14 passed: Repeated undo and restore without duplicates" << endl;

        assert(processAdminRemoval(recycleManager, store, log, grid, config, version, 99, true, 2, now + 300, err));

        assert(prepareReportEvent(grid, store, log, config, 2, 2, 3, POTHOLE, 5, now + 310, event, err));

        assert(saveReportWithManagers(event, log, store, grid, config, version, undoManager, expiryManager, err));

        assert(store.count() == 4);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 4);

        oldSeq = log.lastSeq();
        oldVersion = version.getVersion();

        assert(!processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 320, err));

        assert(log.lastSeq() == oldSeq);
        assert(version.getVersion() == oldVersion);
        assert(recycleManager.size() == 1);
        assert(store.get(2, hazard));
        assert(hazard.status == HAZARD_REMOVED);

        cout << "Test 15 passed: Duplicate restoration rejected" << endl;

        assert(processUndo(undoManager, recycleManager, store, log, grid, config, version,  2, now + 330, err));

        assert(store.get(4, hazard));
        assert(hazard.status == HAZARD_UNDONE);
        assert(recycleManager.size() == 2);

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 340, err));

        assert(store.get(4, hazard));
        assert(hazard.status == HAZARD_ACTIVE);
        assert(recycleManager.size() == 1);

        cout << "Test 16 passed: Recycle stack LIFO ordering" << endl;

        assert(prepareConfirmEvent(store, log, config, 4, 3, now + 350, event, err));

        assert(saveVoteWithManagers(event, log, store, grid, config, version, expiryManager, err));

        assert(processAdminRemoval(recycleManager, store, log, grid, config, version, 99, true, 4, now + 360, err));

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 370, err));

        assert(store.get(4, hazard));
        assert(hazard.confirms == 1);
        assert(hazard.status == HAZARD_ACTIVE);
        assert(undoManager.size(2) == 1);

        assert(!undoManager.getNextUndo(store, 2, now + 371, hazard, err));
        assert(!err.empty());
        assert(undoManager.size(2) == 1);

        cout << "Test 17 passed: Restored confirmation history preserved" << endl;

        assert(prepareReportEvent(grid, store, log, config, 3, 2, 3, ACCIDENT, 2, now + 380, event, err));

        assert(saveReportWithManagers(event, log, store, grid, config, version, undoManager, expiryManager, err));

        assert(store.count() == 5);
        assert(grid.getActiveHazard(2, 3, ACCIDENT) == 5);

        int expectedRisk = grid.getRisk(2, 3);

        assert(processAdminRemoval(recycleManager, store, log, grid, config, version, 99, true, 5, now + 390, err));

        assert(grid.getActiveHazard(2, 3, ACCIDENT) == 0);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 4);
        assert(grid.getRisk(2, 3) == expectedRisk);

        cout << "Test 18 passed: Other active hazards preserved" << endl;

        assert(prepareFixedVoteEvent(store, log, config,  4, 2, now + 400, event, err));

        assert(saveVoteWithManagers(event, log, store, grid, config, version, expiryManager, err));

        assert(prepareFixedVoteEvent(store, log, config, 4, 3, now + 410, event, err));

        assert(saveVoteWithManagers(event, log, store, grid, config, version, expiryManager, err));

        assert(store.get(4, hazard));
        assert(hazard.status == HAZARD_FIXED);
        assert(grid.getActiveHazard(2, 3, POTHOLE) == 0);
        assert(grid.getRisk(2, 3) == 0);

        cout << "Test 19 passed: Fixed vote synchronization" << endl;

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 420, err));

        assert(store.get(5, hazard));
        assert(hazard.status == HAZARD_ACTIVE);

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 430, err));

        assert(store.get(2, hazard));
        assert(hazard.status == HAZARD_ACTIVE);
        assert(recycleManager.empty());

        cout << "Test 20 passed: Restoration after duplicate conflict resolved" << endl;

        oldSeq = log.lastSeq();

        assert(!processRestore(recycleManager, undoManager, expiryManager, store, log, grid, config, version, 99, true, now + 440, err));

        assert(log.lastSeq() == oldSeq);

        cout << "Test 21 passed: Empty recycle stack protection" << endl;

        assert(processAdminRemoval(recycleManager, store, log, grid, config, version, 99, true, 5, now + 450, err));

        assert(recycleManager.size() == 1);

        assert(log.read(log.lastSeq(), event));
        assert(event.evType == EV_REMOVED);
        assert(event.targetId == 5);
        assert(event.actorId == 99);

        assert(store.get(5, hazard));
        assert(hazard.lastSeq == event.seq);

        cout << "Test 22 passed: Lifecycle event log consistency" << endl;

        assert(store.count() == 5);

        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);

        assert(store.get(4, hazard));
        assert(hazard.status == HAZARD_FIXED);

        assert(version.getVersion() == 36000LL * 1000 + log.lastSeq());

        cout << "Test 23 passed: History and map version consistency" << endl;
    }

    {
        HazardStore store;
        EventLog log;
        Grid newGrid;

        UndoManager undoManager;
        ExpiryManager expiryManager;
        RecycleManager recycleManager;

        assert(store.open(folder + "/hazards.bin", err));
        assert(log.open(folder + "/events.log", err));

        assert(newGrid.load("data/map.bin", err));
        assert(store.rebuildGrid(newGrid, err));

        assert(recalculateGridRisk(newGrid, store, config, now + 450, err));

        assert(undoManager.rebuild(store, log, err));
        assert(expiryManager.rebuild(store, err));
        assert(recycleManager.rebuild(store, err));

        assert(store.count() == 5);

        assert(newGrid.getActiveHazard(2, 3, POTHOLE) == 2);
        assert(newGrid.getActiveHazard(2, 4, POTHOLE) == 3);
        assert(newGrid.getActiveHazard(2, 3, ACCIDENT) == 0);

        assert(undoManager.size(1) == 2);
        assert(undoManager.size(2) == 0);
        assert(undoManager.size(3) == 0);

        assert(expiryManager.size() == 2);
        assert(recycleManager.size() == 1);

        HazardRec hazard{};

        assert(undoManager.getNextUndo(store, 1,
            now + 460, hazard, err));

        assert(hazard.id == 2);

        assert(recycleManager.getNextRestore(store, hazard, err));
        assert(hazard.id == 5);

        assert(store.get(1, hazard));
        assert(hazard.status == HAZARD_EXPIRED);

        assert(store.get(4, hazard));
        assert(hazard.status == HAZARD_FIXED);

        cout << "Test 24 passed: Complete lifecycle reconstruction after restart" << endl;
    }

    {
        HazardStore store;
        EventLog log;
        Grid newGrid;

        UndoManager undoManager;
        ExpiryManager expiryManager;
        RecycleManager recycleManager;

        assert(store.open(folder + "/ordering_hazards.bin", err));
        assert(log.open(folder + "/ordering_events.log", err));
        assert(newGrid.load("data/map.bin", err));

        int64_t time = 36000;
        MapVersion newVersion(time);

        EventRec event{};
        HazardRec hazard{};

        assert(prepareReportEvent(newGrid, store, log, config, 1, 2, 3, POTHOLE, 4, time, event, err));
        assert(saveReportWithManagers(event, log, store, newGrid, config, newVersion, undoManager, expiryManager, err));

        assert(prepareReportEvent(newGrid, store, log, config, 1, 2, 4, POTHOLE, 3, time + 10, event, err));
        assert(saveReportWithManagers(event, log, store, newGrid, config, newVersion, undoManager, expiryManager, err));

        assert(prepareConfirmEvent(store, log, config, 1, 2, time + 20, event, err));
        assert(saveVoteWithManagers(event, log, store, newGrid, config, newVersion, expiryManager, err));

        assert(undoManager.getNextUndo(store, 1, time + 30, hazard, err));
        assert(hazard.id == 2);

        UndoManager rebuiltManager;

        assert(rebuiltManager.rebuild(store, log, err));
        assert(rebuiltManager.size(1) == 2);
        assert(rebuiltManager.getNextUndo(store, 1, time + 30, hazard, err));
        assert(hazard.id == 2);

        cout << "Test 25 passed: Confirmation does not change reconstructed undo order" << endl;

        assert(store.get(1, hazard));
        assert(hazard.lastSeq == 3);
        assert(hazard.confirms == 1);

        cout << "Test 26 passed: Reconstruction preserves persistent event sequence" << endl;

        assert(processAdminRemoval(recycleManager, store, log, newGrid, config, newVersion, 99, true, 1, time + 40, err));

        assert(processRestore(recycleManager, undoManager, expiryManager, store, log, newGrid, config, newVersion, 99, true, time + 50, err));

        assert(undoManager.size(1) == 2);
        assert(!undoManager.getNextUndo(store, 1, time + 60, hazard, err));
        assert(!err.empty());

        assert(rebuiltManager.rebuild(store, log, err));
        assert(rebuiltManager.size(1) == 2);
        assert(!rebuiltManager.getNextUndo(store, 1, time + 60, hazard, err));
        assert(!err.empty());

        cout << "Test 27 passed: Restored confirmed hazard blocks undo consistently" << endl;

        assert(processAdminRemoval(recycleManager, store, log, newGrid, config, newVersion, 99, true, 1, time + 70, err));

        assert(undoManager.getNextUndo(store, 1, time + 80, hazard, err));
        assert(hazard.id == 2);

        assert(rebuiltManager.rebuild(store, log, err));
        assert(rebuiltManager.size(1) == 1);
        assert(rebuiltManager.getNextUndo(store, 1, time + 80, hazard, err));
        assert(hazard.id == 2);

        cout << "Test 28 passed: Runtime and reconstructed undo order remain consistent" << endl;
    }

    filesystem::remove_all(folder);

    cout << "\nAll 28 lifecycle service tests passed!" << endl;

    return 0;
}