#include "check.h"
#include <filesystem>
#include "server/common/event_types.h"
#include "server/storage/recovery.h"

static EventRec ev(uint8_t type, uint32_t target) {
    EventRec e;
    std::memset(&e, 0, sizeof e);
    e.evType = type;
    e.targetId = target;
    return e;
}

int main() {
    const std::string dir = "/tmp/aegis_test_recovery";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;

    EventLog log;
    UserStore users;
    CHECK(log.open(dir + "/events.log", err));
    CHECK(users.open(dir + "/users.bin", err));

    // Events 1 and 2 are SIGNUPs, event 3 a REPORT.
    EventRec e = ev(EV_SIGNUP, 1);
    CHECK(log.append(e, 100) == 1);
    e = ev(EV_SIGNUP, 2);
    CHECK(log.append(e, 101) == 2);
    e = ev(EV_REPORT, 7);
    CHECK(log.append(e, 102) == 3);

    // Users a and b have their events; "ghost" was saved but its SIGNUP event (seq 4) was not.
    auto addUser = [&](const char* name, uint32_t lastSeq) {
        UserRec u;
        std::memset(&u, 0, sizeof u);
        UserStore::setName(u, name);
        u.lastSeq = lastSeq;
        CHECK(users.add(u));
    };
    addUser("a", 1);
    addUser("b", 2);
    addUser("ghost", 4);
    CHECK(users.count() == 3);

    RedoRegistry reg;
    int reportCalls = 0;
    reg.set(EV_REPORT, [&](const EventRec&) { reportCalls++; return true; });

    RecoveryReport rep;
    CHECK(recoverStartup(log, users, reg, rep, err));
    CHECK(rep.usersRemoved == 1);
    CHECK(users.count() == 2);
    CHECK(users.findByName("ghost") == 0);
    CHECK(users.findByName("b") == 2);
    CHECK(rep.eventsSeen == 3);
    CHECK(reportCalls == 1 && rep.redoApplied == 1 && rep.skipped == 2);

    // Running it again changes nothing about the users.
    CHECK(recoverStartup(log, users, reg, rep, err));
    CHECK(rep.usersRemoved == 0 && users.count() == 2);

    // A failing redo function is counted, not fatal.
    e = ev(EV_CONFIRM, 7);
    CHECK(log.append(e, 103) == 4);
    reg.set(EV_CONFIRM, [](const EventRec&) { return false; });
    CHECK(recoverStartup(log, users, reg, rep, err));
    CHECK(rep.eventsSeen == 4 && rep.redoFailed == 1);

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
