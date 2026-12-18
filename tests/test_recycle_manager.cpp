#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/recycle_manager.h"

using namespace std;

HazardRec makeHazard(uint32_t id, uint8_t status, uint32_t seq){
    HazardRec hazard{};

    hazard.id = id;
    hazard.reporterId = 1;
    hazard.x = 2;
    hazard.y = id;
    hazard.type = POTHOLE;
    hazard.severity = 3;
    hazard.status = status;
    hazard.createdAt = 100;
    hazard.expiresAt = 5000;
    hazard.lastSeq = seq;

    if(status != HAZARD_ACTIVE){
        hazard.resolvedAt = 1000;
    }

    return hazard;
}

int main(){
    char temp[] = "/tmp/aegis_recycle_XXXXXX";

    char* directory = mkdtemp(temp);
    assert(directory != nullptr);

    string path = string(directory) + "/hazards.bin";
    string err;

    {
        HazardStore store;
        assert(store.open(path, err));

        RecycleManager manager;
        HazardRec result{};

        assert(manager.empty());
        assert(manager.size() == 0);
        assert(!manager.getNextRestore(store, result, err));
        assert(err.empty());

        cout << "Test 1: Empty recycle stack passed" << endl;

        HazardRec h1 = makeHazard(1, HAZARD_REMOVED, 30);
        HazardRec h2 = makeHazard(2, HAZARD_UNDONE, 10);
        HazardRec h3 = makeHazard(3, HAZARD_REMOVED, 20);
        HazardRec h4 = makeHazard(4, HAZARD_ACTIVE, 40);
        HazardRec h5 = makeHazard(5, HAZARD_FIXED, 50);
        HazardRec h6 = makeHazard(6, HAZARD_EXPIRED, 60);

        assert(store.append(h1));
        assert(store.append(h2));
        assert(store.append(h3));
        assert(store.append(h4));
        assert(store.append(h5));
        assert(store.append(h6));

        assert(manager.canRestore(h1));
        assert(manager.canRestore(h2));
        assert(manager.canRestore(h3));

        cout << "Test 2: Restore eligibility passed" << endl;

        assert(!manager.canRestore(h4));
        assert(!manager.canRestore(h5));
        assert(!manager.canRestore(h6));

        HazardRec invalid{};
        assert(!manager.canRestore(invalid));

        cout << "Test 3: Invalid status rejection passed" << endl;

        assert(manager.recordRemoval(h2));
        assert(manager.recordRemoval(h3));
        assert(manager.recordRemoval(h1));
        assert(manager.size() == 3);

        cout << "Test 4: Recording removals passed" << endl;

        assert(!manager.recordRemoval(h4));
        assert(!manager.recordRemoval(h5));
        assert(!manager.recordRemoval(h6));
        assert(!manager.recordRemoval(invalid));
        assert(manager.size() == 3);

        cout << "Test 5: Invalid insertion rejection passed" << endl;

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 1);

        cout << "Test 6: LIFO ordering passed" << endl;

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 1);
        assert(manager.size() == 3);

        cout << "Test 7: Entry retained until processing passed" << endl;

        assert(!manager.removeProcessed(2));
        assert(!manager.removeProcessed(3));
        assert(manager.size() == 3);

        cout << "Test 8: Incorrect removal rejection passed" << endl;

        h1.status = HAZARD_ACTIVE;
        h1.resolvedAt = 0;
        h1.expiresAt = 9000;
        h1.lastSeq = 61;

        assert(store.update(h1));
        assert(manager.removeProcessed(1));
        assert(manager.size() == 2);

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 3);

        cout << "Test 9: Successful restore removal passed" << endl;

        h3.status = HAZARD_ACTIVE;
        h3.resolvedAt = 0;
        h3.expiresAt = 9000;
        h3.lastSeq = 62;

        assert(store.update(h3));

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 2);
        assert(manager.size() == 1);

        cout << "Test 10: Stale entry skipping passed" << endl;

        manager.clear();
        assert(manager.empty());
        assert(manager.size() == 0);

        cout << "Test 11: Clear stack passed" << endl;

        h1.status = HAZARD_REMOVED;
        h1.resolvedAt = 2000;
        h1.lastSeq = 63;

        h3.status = HAZARD_REMOVED;
        h3.resolvedAt = 3000;
        h3.lastSeq = 64;

        assert(store.update(h1));
        assert(store.update(h3));

        assert(manager.rebuild(store, err));
        assert(manager.size() == 3);
        assert(err.empty());

        cout << "Test 12: Binary reconstruction passed" << endl;

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 3);

        cout << "Test 13: Removal sequence ordering passed" << endl;

        h3.status = HAZARD_ACTIVE;
        h3.resolvedAt = 0;
        h3.expiresAt = 10000;
        h3.lastSeq = 65;

        assert(store.update(h3));
        assert(manager.removeProcessed(3));

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 1);

        cout << "Test 14: Rebuilt stack ordering passed" << endl;

        manager.clear();

        HazardRec missing = makeHazard(99, HAZARD_REMOVED, 66);

        assert(manager.recordRemoval(missing));

        assert(!manager.getNextRestore(store, result, err));
        assert(!err.empty());
        assert(manager.size() == 1);

        cout << "Test 15: Storage error detection passed" << endl;
    }

    {
        HazardStore store;
        assert(store.open(path, err));

        RecycleManager manager;
        HazardRec result{};

        assert(manager.rebuild(store, err));
        assert(manager.size() == 2);

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 1);

        cout << "Test 16: Rebuild after reopening binary file passed" << endl;

        assert(!manager.removeProcessed(2));

        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 1);

        cout << "Test 17: Restart LIFO protection passed" << endl;
    }

    filesystem::remove_all(directory);

    cout << "\nAll 17 recycle manager tests passed!" << endl;

    return 0;
}