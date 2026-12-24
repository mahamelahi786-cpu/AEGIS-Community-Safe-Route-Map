#include <iostream>
#include <cassert>
#include "server/hazard/hazard_sort.h"
using namespace std;

HazardRec makeHazard(uint32_t id, int severity, int64_t createdAt){
    HazardRec hazard{};
    hazard.id = id;
    hazard.severity = severity;
    hazard.createdAt = createdAt;
    return hazard;
}

int main(){
    vector<HazardRec> hazards;
    string err;

    assert(sortHazards(hazards, "severity", err));
    assert(hazards.empty());
    cout << "Test 1 passed: Empty vector severity sorting" << endl;

    assert(sortHazards(hazards, "newest", err));
    assert(hazards.empty());
    cout << "Test 2 passed: Empty vector newest sorting" << endl;

    hazards.push_back(makeHazard(1, 3, 100));

    assert(sortHazards(hazards, "severity", err));
    assert(hazards.size() == 1);
    assert(hazards[0].id == 1);
    cout << "Test 3 passed: Single hazard" << endl;

    vector<HazardRec> original = {
        makeHazard(1, 3, 100),
        makeHazard(2, 5, 200),
        makeHazard(3, 2, 300),
        makeHazard(4, 5, 400),
        makeHazard(5, 4, 500)
    };

    hazards = original;

    assert(sortHazards(hazards, "severity", err));

    assert(hazards[0].severity == 5);
    assert(hazards[1].severity == 5);
    assert(hazards[2].severity == 4);
    assert(hazards[3].severity == 3);
    assert(hazards[4].severity == 2);
    cout << "Test 4 passed: Descending severity order" << endl;

    assert(hazards[0].id == 2);
    assert(hazards[1].id == 4);
    cout << "Test 5 passed: Stable severity sorting" << endl;

    hazards = original;

    assert(sortHazards(hazards, "newest", err));

    assert(hazards[0].id == 5);
    assert(hazards[1].id == 4);
    assert(hazards[2].id == 3);
    assert(hazards[3].id == 2);
    assert(hazards[4].id == 1);
    cout << "Test 6 passed: Newest hazard first" << endl;

    hazards = {
        makeHazard(1, 3, 200),
        makeHazard(2, 5, 300),
        makeHazard(3, 2, 300),
        makeHazard(4, 4, 100)
    };

    assert(sortHazards(hazards, "newest", err));

    assert(hazards[0].id == 2);
    assert(hazards[1].id == 3);
    cout << "Test 7 passed: Stable sorting for equal timestamps" << endl;

    hazards = {
        makeHazard(1, 4, 100),
        makeHazard(2, 8, 200),
        makeHazard(3, 6, 300)
    };

    assert(sortHazards(hazards, "severity", err));

    assert(hazards[0].severity == 8);
    assert(hazards[1].severity == 6);
    assert(hazards[2].severity == 4);
    cout << "Test 8 passed: Higher severity values supported" << endl;

    hazards = original;

    assert(!sortHazards(hazards, "invalid", err));
    assert(!err.empty());
    cout << "Test 9 passed: Invalid sorting order rejected" << endl;

    assert(hazards.size() == original.size());

    for(size_t i = 0; i < hazards.size(); i++){
        assert(hazards[i].id == original[i].id);
    }

    cout << "Test 10 passed: Invalid order leaves records unchanged" << endl;

    assert(!sortHazards(hazards, "", err));
    assert(!err.empty());
    cout << "Test 11 passed: Empty sorting order rejected" << endl;

    assert(sortHazards(hazards, "severity", err));
    assert(err.empty());
    cout << "Test 12 passed: Error cleared after successful sorting" << endl;

    assert(sortHazards(hazards, "newest", err));
    assert(hazards[0].id == 5);
    assert(hazards[4].id == 1);
    cout << "Test 13 passed: Switching sorting modes" << endl;

    assert(sortHazards(hazards, "newest", err));
    assert(hazards[0].id == 5);
    assert(hazards[4].id == 1);
    cout << "Test 14 passed: Repeated sorting" << endl;

    assert(hazards.size() == original.size());

    for(const auto& hazard : hazards){
        bool found = false;

        for(const auto& oldHazard : original){
            if(hazard.id == oldHazard.id){
                assert(hazard.severity == oldHazard.severity);
                assert(hazard.createdAt == oldHazard.createdAt);

                found = true;
                break;
            }
        }
        assert(found);
    }

    cout << "Test 15 passed: Record values preserved" << endl;
    cout << "\nAll 15 hazard sorting tests passed!" << endl;
    return 0;
}
