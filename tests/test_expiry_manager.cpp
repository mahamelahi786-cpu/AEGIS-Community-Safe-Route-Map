#include <iostream>
#include <cassert>
#include <filesystem>
#include <cstdlib>
#include "server/hazard/expiry_manager.h"

using namespace std;

HazardRec makeHazard(uint32_t id, int64_t expiry){
    HazardRec hazard{};

    hazard.id = id;
    hazard.reporterId = 1;
    hazard.x = 2;
    hazard.y = 3;
    hazard.type = POTHOLE;
    hazard.severity = 3;
    hazard.status = HAZARD_ACTIVE;
    hazard.createdAt = 100;
    hazard.expiresAt = expiry;
    hazard.lastSeq = id;
    return hazard;
}

int main(){
    char temp[] = "/tmp/aegis_expiry_XXXXXX";
    char* directory = mkdtemp(temp);
    assert(directory != nullptr);

    string path = string(directory) + "/hazards.bin";
    string err;

    {
        HazardStore store;
        assert(store.open(path, err));

        ExpiryManager manager;
        HazardRec result{};

        assert(manager.empty());
        assert(manager.size() == 0);

        cout << "Test 1: Empty heap passed" << endl;

        HazardRec h1 = makeHazard(1, 3000);
        HazardRec h2 = makeHazard(2, 1000);
        HazardRec h3 = makeHazard(3, 2000);

        assert(store.append(h1));
        assert(store.append(h2));
        assert(store.append(h3));

        assert(manager.schedule(h1));
        assert(manager.schedule(h2));
        assert(manager.schedule(h3));
        assert(manager.size() == 3);

        cout << "Test 2: Scheduling passed" << endl;

        assert(!manager.getNextDue(store, 999, result, err));
        assert(err.empty());

        cout << "Test 3: Future expiry protection passed" << endl;

        assert(manager.getNextDue(store, 1000, result, err));
        assert(result.id == 2);

        cout << "Test 4: Earliest expiry passed" << endl;

        assert(manager.size() == 3);
        assert(manager.getNextDue(store, 1000, result, err));
        assert(result.id == 2);

        cout << "Test 5: Due entry retained until processing passed" << endl;

        h2.status = HAZARD_EXPIRED;
        h2.resolvedAt = 1000;
        h2.lastSeq = 4;

        assert(store.update(h2));
        assert(manager.removeProcessed(result));
        assert(manager.size() == 2);

        cout << "Test 6: Processed entry removal passed" << endl;

        h3.expiresAt = 5000;
        h3.lastSeq = 5;

        assert(store.update(h3));
        assert(manager.schedule(h3));

        assert(!manager.getNextDue(store, 2000, result, err));
        assert(err.empty());
        assert(manager.size() == 2);

        cout << "Test 7: Lazy deletion of outdated expiry passed" << endl;

        h1.status = HAZARD_FIXED;
        h1.resolvedAt = 2500;
        h1.lastSeq = 6;

        assert(store.update(h1));

        assert(!manager.getNextDue(store, 3000, result, err));
        assert(err.empty());
        assert(manager.size() == 1);

        cout << "Test 8: Inactive hazard deletion passed" << endl;

        assert(!manager.schedule(h1));
        assert(!manager.schedule(h2));

        HazardRec invalid{};
        assert(!manager.schedule(invalid));

        cout << "Test 9: Invalid scheduling rejection passed" << endl;

        manager.clear();
        assert(manager.empty());

        cout << "Test 10: Clear heap passed" << endl;

        assert(manager.rebuild(store, err));
        assert(manager.size() == 1);
        assert(err.empty());

        cout << "Test 11: Rebuild active hazards passed" << endl;

        HazardRec h4 = makeHazard(4, 5000);
        h4.type = FLOODING;

        assert(store.append(h4));
        assert(manager.schedule(h4));

        assert(manager.getNextDue(store, 5000, result, err));
        assert(result.id == 3);

        cout << "Test 12: Equal expiry tie-breaking passed" << endl;

        assert(!manager.removeProcessed(h4));
        assert(manager.size() == 2);

        cout << "Test 13: Wrong entry removal rejection passed" << endl;

        assert(manager.getNextDue(store, 6000, result, err));
        assert(result.id == 3);

        cout << "Test 14: Overdue hazard retrieval passed" << endl;
    }

    {
        HazardStore store;
        assert(store.open(path, err));

        ExpiryManager manager;
        HazardRec result{};

        assert(manager.rebuild(store, err));
        assert(manager.size() == 2);

        assert(manager.getNextDue(store, 6000, result, err));
        assert(result.id == 3);

        cout << "Test 15: Rebuild after reopening binary file passed" << endl;

        manager.clear();

        HazardRec missing = makeHazard(99, 1000);
        assert(manager.schedule(missing));

        assert(!manager.getNextDue(store, 1000, result, err));
        assert(!err.empty());
        assert(manager.size() == 1);

        cout << "Test 16: Storage error detection passed" << endl;
    }

    filesystem::remove_all(directory);

    cout << "\nAll 16 expiry manager tests passed!" << endl;

    return 0;
}