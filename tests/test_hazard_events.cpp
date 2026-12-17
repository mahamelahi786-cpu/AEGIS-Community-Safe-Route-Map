#include <iostream>
#include <cassert>
#include "server/hazard/hazard_events.h"
using namespace std;

EventRec makeReport(){

    EventRec event{

    };

    event.seq = 1;
    event.evType = EV_REPORT;
    event.targetId = 1;
    event.actorId = 10;

    event.x = 2;
    event.y = 3;
    event.hazType = POTHOLE;
    event.severity = 3;

    event.time = 100000;
    event.valueB = 186400;

    return event;
}

int main(){

    HazardRec hazard{};
    EventRec report = makeReport();

    assert(applyHazardEvent(report, hazard));

    assert(hazard.id == 1);
    assert(hazard.reporterId == 10);
    assert(hazard.x == 2);
    assert(hazard.y == 3);
    assert(hazard.type == POTHOLE);
    assert(hazard.severity == 3);
    assert(hazard.status == HAZARD_ACTIVE);
    assert(hazard.createdAt == 100000);
    assert(hazard.expiresAt == 186400);
    assert(hazard.lastSeq == 1);
    assert(hazard.confirms == 0);
    assert(hazard.fixedVotes == 0);

    cout << "Report event test passed!" << endl;

    HazardRec invalidHazard{

    };
    EventRec invalid = report;
    invalid.hazType = 9;
    assert(!applyHazardEvent(invalid, invalidHazard));
    assert(invalidHazard.id == 0);
    cout << "Invalid report test passed!" << endl;

    EventRec confirm{

    };

    confirm.seq = 2;
    confirm.evType = EV_CONFIRM;
    confirm.targetId = 1;
    confirm.actorId = 20;
    confirm.time = 103600;

    confirm.valueA = 1;
    confirm.valueB = 190000;

    assert(applyHazardEvent(confirm, hazard));

    assert(hazard.confirms == 1);
    assert(hazard.expiresAt == 190000);
    assert(hazard.lastSeq == 2);
    assert(hazard.status == HAZARD_ACTIVE);

    cout << "Confirmation event test passed!" << endl;

    assert(applyHazardEvent(confirm, hazard));

    assert(hazard.confirms == 1);
    assert(hazard.lastSeq == 2);

    cout << "Confirmation replay test passed!" << endl;

    EventRec selfConfirm = confirm;

    selfConfirm.seq = 3;
    selfConfirm.actorId = 10;
    selfConfirm.valueA = 2;

    assert(!applyHazardEvent(selfConfirm, hazard));
    assert(hazard.confirms == 1);

    cout << "Self confirmation rejection passed!" << endl;
    EventRec wrongCount = confirm;

    wrongCount.seq = 3;
    wrongCount.valueA = 5;

    assert(!applyHazardEvent(wrongCount, hazard));
    assert(hazard.confirms == 1);

    cout << "Invalid confirmation count test passed!" << endl;

    assert(applyHazardEvent(report, hazard));

    assert(hazard.confirms == 1);
    assert(hazard.lastSeq == 2);
    assert(hazard.expiresAt == 190000);

    cout << "Report replay protection passed!" << endl;

    EventRec fixed{

    };

    fixed.seq = 3;
    fixed.evType = EV_FIXED_VOTE;
    fixed.targetId = 1;
    fixed.actorId = 10;
    fixed.time = 110000;

    fixed.valueA = 1;
    fixed.valueC = 0;

    assert(applyHazardEvent(fixed, hazard));

    assert(hazard.fixedVotes == 1);
    assert(hazard.status == HAZARD_ACTIVE);

    cout << "First fixed vote test passed!" << endl;

    fixed.seq = 4;
    fixed.actorId = 30;
    fixed.time = 120000;

    fixed.valueA = 2;
    fixed.valueC = 1;

    assert(applyHazardEvent(fixed, hazard));

    assert(hazard.fixedVotes == 2);
    assert(hazard.status == HAZARD_FIXED);
    assert(hazard.resolvedAt == 120000);
    assert(hazard.lastSeq == 4);

    cout << "Fixed hazard resolution test passed!" << endl;

    assert(applyHazardEvent(fixed, hazard));
    assert(hazard.fixedVotes == 2);
    cout << "Fixed vote replay test passed!" << endl;
    confirm.seq = 5;
    confirm.valueA = 2;

    assert(!applyHazardEvent(confirm, hazard));
    assert(hazard.status == HAZARD_FIXED);

    cout << "Inactive hazard confirmation rejection passed!" << endl;

    HazardRec expiring{

    };

    assert(applyHazardEvent(report, expiring));

    EventRec expiry{};

    expiry.seq = 2;
    expiry.evType = EV_EXPIRED;
    expiry.targetId = 1;
    expiry.time = 186399;

    assert(!applyHazardEvent(expiry, expiring));
    assert(expiring.status == HAZARD_ACTIVE);

    expiry.time = 186400;

    assert(applyHazardEvent(expiry, expiring));

    assert(expiring.status == HAZARD_EXPIRED);
    assert(expiring.resolvedAt == 186400);

    cout << "Expiry event tests passed!" << endl;

    HazardRec undoHazard{};

    assert(applyHazardEvent(report, undoHazard));

    EventRec undo{};

    undo.seq = 2;
    undo.evType = EV_UNDO;
    undo.targetId = 1;
    undo.actorId = 10;
    undo.time = 105000;

    assert(applyHazardEvent(undo, undoHazard));

    assert(undoHazard.status == HAZARD_UNDONE);
    assert(undoHazard.resolvedAt == 105000);

    cout << "Undo event test passed!" << endl;
    HazardRec protectedHazard{};
    assert(applyHazardEvent(report, protectedHazard));
    undo.actorId = 20;
    assert(!applyHazardEvent(undo, protectedHazard));
    assert(protectedHazard.status == HAZARD_ACTIVE);
    cout << "Unauthorized undo rejection passed!" << endl;
    protectedHazard.confirms = 1;
    undo.actorId = 10;
    assert(!applyHazardEvent(undo, protectedHazard));
    protectedHazard.confirms = 0;
    protectedHazard.fixedVotes = 1;

    assert(!applyHazardEvent(undo, protectedHazard));

    cout << "Confirmed and voted hazard undo protection passed!" << endl;

    HazardRec removed{

    };

    assert(applyHazardEvent(report, removed));

    EventRec removal{

    };

    removal.seq = 2;
    removal.evType = EV_REMOVED;
    removal.targetId = 1;
    removal.actorId = 99;
    removal.time = 110000;

    assert(applyHazardEvent(removal, removed));

    assert(removed.status == HAZARD_REMOVED);
    assert(removed.resolvedAt == 110000);

    cout << "Removal event test passed!" << endl;

    EventRec restore{

    };

    restore.seq = 3;
    restore.evType = EV_RESTORE;
    restore.targetId = 1;
    restore.actorId = 99;
    restore.time = 120000;
    restore.valueB = 206400;

    assert(applyHazardEvent(restore, removed));

    assert(removed.id == 1);
    assert(removed.reporterId == 10);
    assert(removed.status == HAZARD_ACTIVE);
    assert(removed.createdAt == 100000);
    assert(removed.expiresAt == 206400);
    assert(removed.resolvedAt == 0);
    assert(removed.lastSeq == 3);

    cout << "Restore event test passed!" << endl;

    assert(applyHazardEvent(restore, removed));

    restore.seq = 4;

    assert(!applyHazardEvent(restore, removed));

    cout << "Restore replay and validation tests passed!" << endl;

    EventRec restoreUndone{

    };

    restoreUndone.seq = undoHazard.lastSeq + 1;
    restoreUndone.evType = EV_RESTORE;
    restoreUndone.targetId = undoHazard.id;
    restoreUndone.actorId = 99;
    restoreUndone.time = undoHazard.resolvedAt + 100;
    restoreUndone.valueB = restoreUndone.time + 86400;
    assert(undoHazard.status == HAZARD_UNDONE);
    assert(applyHazardEvent(restoreUndone, undoHazard));
    assert(undoHazard.status == HAZARD_ACTIVE);
    assert(undoHazard.expiresAt == restoreUndone.valueB);
    assert(undoHazard.resolvedAt == 0);
    assert(undoHazard.lastSeq == restoreUndone.seq);
    cout << "Undone hazard restoration test passed!" << endl;
    EventRec wrongTarget = removal;

    wrongTarget.seq = 5;
    wrongTarget.targetId = 999;

    assert(!applyHazardEvent(wrongTarget, removed));

    cout << "Wrong target ID test passed!" << endl;
    EventRec unknown{};

    unknown.evType = 255;

    assert(!applyHazardEvent(unknown, removed));

    cout << "Unknown event type test passed!" << endl;

    HazardRec emptyHazard{};

    confirm.targetId = 0;
    fixed.targetId = 0;

    assert(!applyHazardEvent(confirm, emptyHazard));
    assert(!applyHazardEvent(fixed, emptyHazard));

    cout << "Empty hazard protection test passed!" << endl;
    cout << "\nAll 22 hazard event tests passed!" << endl;

    return 0;
}