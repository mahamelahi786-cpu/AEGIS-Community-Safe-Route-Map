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


    {
        HazardStore store;
        assert(store.open(string(directory) + "/recent_hazards.bin", err));

        RecycleManager manager;
        vector<HazardRec> recent;
        HazardRec result{};

        assert(manager.getRecent(store, recent, err));
        assert(recent.empty());
        assert(err.empty());

        cout << "Test 18: Empty recycle listing passed" << endl;

        for(uint32_t i = 1; i <= 7; i++){
            uint8_t status;

            if(i % 2 == 0){
                status = HAZARD_UNDONE;
            }
            else{
                status = HAZARD_REMOVED;
            }

            HazardRec hazard = makeHazard(i, status, i);

            assert(store.append(hazard));
            assert(manager.recordRemoval(hazard));
        }

        assert(manager.size() == 7);
        assert(manager.getRecent(store, recent, err));
        assert(recent.size() == 5);

        cout << "Test 19: Latest five hazards listing passed" << endl;

        for(int i = 0; i < 5; i++){
            assert(recent[i].id == static_cast<uint32_t>(7 - i));
        }

        cout << "Test 20: Recycle listing LIFO ordering passed" << endl;

        assert(manager.size() == 7);
        assert(manager.getNextRestore(store, result, err));
        assert(result.id == 7);

        assert(manager.getRecent(store, recent, err));
        assert(recent.size() == 5);
        assert(recent[0].id == 7);
        assert(manager.size() == 7);

        cout << "Test 21: Listing without modifying original stack passed" << endl;

        HazardRec hazard{};

        assert(store.get(7, hazard));

        hazard.status = HAZARD_ACTIVE;
        hazard.resolvedAt = 0;
        hazard.expiresAt = 10000;
        hazard.lastSeq = 8;

        assert(store.update(hazard));

        assert(manager.getRecent(store, recent, err));
        assert(recent.size() == 5);

        for(int i = 0; i < 5; i++){
            assert(recent[i].id == static_cast<uint32_t>(6 - i));
        }

        assert(manager.size() == 7);

        cout << "Test 22: Listing skips stale entries without modifying stack passed" << endl;

        HazardRec missing = makeHazard(99, HAZARD_REMOVED, 9);

        assert(manager.recordRemoval(missing));
        assert(!manager.getRecent(store, recent, err));
        assert(!err.empty());
        assert(recent.empty());
        assert(manager.size() == 8);

        cout << "Test 23: Recycle listing storage error detection passed" << endl;
    }

    filesystem::remove_all(directory);

    cout << "\nAll 23 recycle manager tests passed!" << endl;

    return 0;
}