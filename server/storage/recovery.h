#pragma once
#include <string>

#include "server/auth/users.h"
#include "server/storage/event_log.h"
#include "server/storage/redo_registry.h"

struct RecoveryReport {
    int usersRemoved = 0;      // users whose SIGNUP event was never written
    uint32_t eventsSeen = 0;
    uint32_t redoApplied = 0;
    uint32_t redoFailed = 0;
    uint32_t skipped = 0;      // events with no redo function registered
};

// Start-up steps from section 6.2 of the guide.
// Half-written last records are already cut by FixedFile::open.
// events.idx is repaired by EventIndex::open, expired sessions are not loaded
// by SessionStore::open. Hazard and user records are redone through the
// registry: the owner of each rule registers a function that applies the event
// only if the record's lastSeq is older than the event's seq.
inline bool recoverStartup(EventLog& log, UserStore& users, const RedoRegistry& redo,
                           RecoveryReport& rep, std::string& err) {
    rep = RecoveryReport();

    // A user record whose lastSeq is bigger than the last event never got its
    // SIGNUP event (the crash came in between): it is always the last record.
    while (users.count() > 0) {
        UserRec u;
        if (!users.get(users.count(), u)) {
            err = "cannot read the last user record";
            return false;
        }
        if (u.lastSeq <= log.lastSeq()) break;
        if (!users.dropLast()) {
            err = "cannot remove a user without a SIGNUP event";
            return false;
        }
        rep.usersRemoved++;
    }

    // Redo: replay events.log from the start.
    log.scan(1, [&](const EventRec& e) {
        rep.eventsSeen++;
        if (redo.has(e.evType)) {
            if (redo.apply(e)) rep.redoApplied++;
            else rep.redoFailed++;
        } else {
            rep.skipped++;
        }
        return true;
    });
    return true;
}
