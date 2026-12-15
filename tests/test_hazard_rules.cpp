#include <iostream>
#include <cassert>
#include "server/hazard/hazard_rules.h"

using namespace std;

int main(){

    ConfigRec config{};
    config.slot[CFG_MAX_SEVERITY] = 5;
    config.slot[CFG_MIN_CONFIRMS] = 2;
    config.slot[CFG_EXPIRY_HOURS] = 24;

    for(int i = 1; i <= 8; i++){
        assert(isValidHazardType(i));
    }

    assert(!isValidHazardType(0));
    assert(!isValidHazardType(9));
    assert(!isValidHazardType(-1));

    cout << "Hazard type validation passed!" << endl;

    for(int i = 1; i <= 5; i++){
        assert(isValidHazardStatus(i));
    }

    assert(!isValidHazardStatus(0));
    assert(!isValidHazardStatus(6));

    cout << "Hazard status validation passed!" << endl;

    assert(isValidSeverity(1, config));
    assert(isValidSeverity(5, config));
    assert(!isValidSeverity(0, config));
    assert(!isValidSeverity(6, config));

    config.slot[CFG_MAX_SEVERITY] = 3;

    assert(isValidSeverity(3, config));
    assert(!isValidSeverity(4, config));

    cout << "Configurable severity tests passed!" << endl;

    assert(getHazardName(POTHOLE) == "Pothole");
    assert(getHazardName(ROAD_BLOCKAGE) == "Road blockage");
    assert(getHazardName(ACCIDENT) == "Accident");
    assert(getHazardName(9) == "Unknown hazard");

    cout << "Hazard name tests passed!" << endl;

    assert(getHazardCode(POTHOLE) == "PT");
    assert(getHazardCode(ROAD_BLOCKAGE) == "RB");
    assert(getHazardCode(ACCIDENT) == "AC");
    assert(getHazardCode(9) == "??");
    cout << "Hazard code tests passed!" << endl;

    assert(getHazardStatusName(HAZARD_ACTIVE) == "Active");
    assert(getHazardStatusName(HAZARD_FIXED) == "Fixed");
    assert(getHazardStatusName(HAZARD_EXPIRED) == "Expired");
    assert(getHazardStatusName(HAZARD_UNDONE) == "Undone");
    assert(getHazardStatusName(HAZARD_REMOVED) == "Removed");
    assert(getHazardStatusName(9) == "Unknown");

    cout << "Status name tests passed!" << endl;

    HazardRec hazard{};

    hazard.id = 1;
    hazard.reporterId = 10;
    hazard.status = HAZARD_ACTIVE;
    hazard.confirms = 0;
    hazard.fixedVotes = 0;


    assert(isActiveHazard(hazard));
    hazard.status = HAZARD_FIXED;
    assert(!isActiveHazard(hazard));
    hazard.status = HAZARD_ACTIVE;
    cout << "Active hazard tests passed!" << endl;

    assert(!isTrustedHazard(hazard, config));

    hazard.confirms = 2;

    assert(isTrustedHazard(hazard, config));

    config.slot[CFG_MIN_CONFIRMS] = 3;

    assert(!isTrustedHazard(hazard, config));

    hazard.confirms = 3;

    assert(isTrustedHazard(hazard, config));

    hazard.status = HAZARD_FIXED;

    assert(!isTrustedHazard(hazard, config));

    hazard.status = HAZARD_ACTIVE;

    cout << "Dynamic trust tests passed!" << endl;

    int64_t now = 100000;

    assert(calculateExpiry(now, config) == now + 86400);

    config.slot[CFG_EXPIRY_HOURS] = 2;

    assert(calculateExpiry(now, config) == now + 7200);

    cout << "Configurable expiry tests passed!" << endl;
    hazard.expiresAt = 200000;

    assert(!shouldExpire(hazard, 199999));
    assert(shouldExpire(hazard, 200000));
    assert(shouldExpire(hazard, 200001));

    hazard.status = HAZARD_FIXED;

    assert(!shouldExpire(hazard, 200001));

    hazard.status = HAZARD_ACTIVE;

    cout << "Expiry condition tests passed!" << endl;

    hazard.confirms = 0;
    hazard.fixedVotes = 0;

    assert(canUndoHazard(hazard, 10));
    assert(!canUndoHazard(hazard, 20));

    hazard.confirms = 1;

    assert(!canUndoHazard(hazard, 10));

    hazard.confirms = 0;
    hazard.fixedVotes = 1;

    assert(!canUndoHazard(hazard, 10));

    hazard.fixedVotes = 0;
    hazard.status = HAZARD_EXPIRED;

    assert(!canUndoHazard(hazard, 10));

    cout << "Undo rule tests passed!" << endl;
    cout << "\nAll 11 hazard rule tests passed!" << endl;

    return 0;
}