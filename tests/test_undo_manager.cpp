#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/undo_manager.h"

using namespace std;

HazardRec makeHazard(uint32_t id, uint32_t userId){
    HazardRec hazard{};
    hazard.id = id;
    hazard.reporterId = userId;
    hazard.x = 2;
    hazard.y = 3;
    hazard.type = POTHOLE;
    hazard.severity = 3;
    hazard.status = HAZARD_ACTIVE;
    hazard.createdAt = 100;
    hazard.expiresAt = 5000;
    hazard.lastSeq = id;

    return hazard;
}

int main(){
    char temp[] = "/tmp/aegis_undo_XXXXXX";

    char* directory = mkdtemp(temp);
    assert(directory != nullptr);

    string path = string(directory) + "/hazards.bin";
    string err;

    {
        HazardStore store;
        assert(store.open(path, err));

        UndoManager manager;
        HazardRec result{};

        assert(manager.size(1) == 0);
        assert(!manager.getNextUndo(store, 1, 1000, result, err));
        assert(err.empty());

        cout << "Test 1: Empty undo stack passed" << endl;

        HazardRec h1 = makeHazard(1, 1);
        HazardRec h2 = makeHazard(2, 2);
        HazardRec h3 = makeHazard(3, 1);
        HazardRec h4 = makeHazard(4, 2);
        HazardRec h5 = makeHazard(5, 1);

        h1.x = 2;
        h2.x = 7;
        h3.x = 12;
        h4.x = 17;
        h5.y = 4;

        assert(store.append(h1));
        assert(store.append(h2));
        assert(store.append(h3));
        assert(store.append(h4));
        assert(store.append(h5));

        assert(manager.recordReport(h1));
        assert(manager.recordReport(h2));
        assert(manager.recordReport(h3));
        assert(manager.recordReport(h4));
        assert(manager.recordReport(h5));

        assert(manager.size(1) == 3);
        assert(manager.size(2) == 2);

        cout << "Test 2: Report recording passed" << endl;

        assert(manager.getNextUndo(store, 1, 1000, result, err));
        assert(result.id == 5);

        cout << "Test 3: LIFO ordering passed" << endl;

        assert(manager.getNextUndo(store, 2, 1000, result, err));
        assert(result.id == 4);

        cout << "Test 4: Independent user stacks passed" << endl;

        assert(manager.size(2) == 2);

        assert(manager.getNextUndo(store, 2, 1000, result, err));
        assert(result.id == 4);

        cout << "Test 5: Entry retained until processing passed" << endl;

        assert(!manager.removeProcessed(2, 2));
        assert(!manager.removeProcessed(1, 4));
        assert(manager.size(2) == 2);

        cout << "Test 6: Incorrect removal rejection passed" << endl;

        h4.status = HAZARD_UNDONE;
        h4.resolvedAt = 1000;
        h4.lastSeq = 6;

        assert(store.update(h4));
        assert(manager.removeProcessed(2, 4));
        assert(manager.size(2) == 1);

        assert(manager.getNextUndo(store, 2, 1000, result, err));
        assert(result.id == 2);

        cout << "Test 7: Successful undo removal passed" << endl;

        h5.confirms = 1;
        h5.lastSeq = 7;

        assert(store.update(h5));

        assert(manager.getNextUndo(store, 1, 1000, result, err));
        assert(result.id == 3);
        assert(manager.size(1) == 2);

        cout << "Test 8: Confirmed hazard skipped passed" << endl;

        h3.fixedVotes = 1;
        h3.lastSeq = 8;

        assert(store.update(h3));

        assert(manager.getNextUndo(store, 1, 1000, result, err));
        assert(result.id == 1);
        assert(manager.size(1) == 1);

        cout << "Test 9: Fixed-voted hazard skipped passed" << endl;

        h1.expiresAt = 1500;
        h1.lastSeq = 9;

        assert(store.update(h1));

        assert(!manager.getNextUndo(store, 1, 1500, result, err));
        assert(manager.size(1) == 0);
        assert(err.empty());

        cout << "Test 10: Expired hazard skipped passed" << endl;

        assert(!manager.getNextUndo(store, 0, 1000, result, err));
        assert(!manager.getNextUndo(store, 99, 1000, result, err));
        assert(manager.size(0) == 0);
        assert(manager.size(99) == 0);

        cout << "Test 11: Invalid user protection passed" << endl;

        HazardRec invalid{};

        assert(!manager.recordReport(invalid));
        assert(!manager.recordReport(h4));

        cout << "Test 12: Invalid report rejection passed" << endl;

        manager.clear();

        assert(manager.size(1) == 0);
        assert(manager.size(2) == 0);

        cout << "Test 13: Clear stacks passed" << endl;

        assert(manager.rebuild(store, err));

        assert(manager.size(1) == 1);
        assert(manager.size(2) == 1);

        assert(manager.getNextUndo(store, 2, 1000, result, err));
        assert(result.id == 2);

        cout << "Test 14: Binary rebuild passed" << endl;

        assert(!manager.getNextUndo(store, 1, 1500, result, err));
        assert(manager.size(1) == 0);

        cout << "Test 15: Expiry protection after rebuild passed" << endl;

        HazardRec missing = makeHazard(99, 1);

        assert(manager.recordReport(missing));

        assert(!manager.getNextUndo(store, 1, 1000, result, err));
        assert(!err.empty());
        assert(manager.size(1) == 1);

        cout << "Test 16: Storage error detection passed" << endl;
    }

    {
        HazardStore store;
        assert(store.open(path, err));

        UndoManager manager;
        HazardRec result{};

        assert(manager.rebuild(store, err));

        assert(manager.getNextUndo(store, 2, 2000, result, err));
        assert(result.id == 2);

        assert(!manager.getNextUndo(store, 1, 2000, result, err));
        assert(err.empty());

        cout << "Test 17: Rebuild after reopening binary file passed" << endl;
    }

    filesystem::remove_all(directory);

    cout << "\nAll 17 undo manager tests passed!" << endl;

    return 0;
}