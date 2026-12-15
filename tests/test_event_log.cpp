#include "check.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>
#include "server/common/event_types.h"
#include "server/storage/event_log.h"
#include "server/storage/redo_registry.h"

static EventRec makeEvent(uint8_t type, uint32_t target) {
    EventRec e;
    std::memset(&e, 0, sizeof e);
    e.evType = type;
    e.targetId = target;
    return e;
}

int main() {
    const std::string path = "/tmp/aegis_test_events2.log";
    std::remove(path.c_str());
    std::string err;

    // New log: empty, seq starts at 1.
    {
        EventLog log;
        CHECK(log.open(path, err));
        CHECK(log.lastSeq() == 0);
        EventRec e = makeEvent(EV_REPORT, 10);
        CHECK(log.append(e, 1000) == 1);
        CHECK(e.seq == 1 && e.time == 1000);
        e = makeEvent(EV_CONFIRM, 10);
        CHECK(log.append(e, 1005) == 2);

        // Clock goes backwards: event time must not go backwards.
        e = makeEvent(EV_FIXED_VOTE, 10);
        CHECK(log.append(e, 900) == 3);
        CHECK(e.time == 1005);
        CHECK(log.lastSeq() == 3);
        CHECK(log.lastTime() == 1005);

        // Read by seq.
        EventRec r;
        CHECK(log.read(1, r) && r.evType == EV_REPORT && r.targetId == 10);
        CHECK(log.read(3, r) && r.evType == EV_FIXED_VOTE);
        CHECK(!log.read(0, r));
        CHECK(!log.read(4, r));
    }

    // Reopen: seq and last time continue from the file.
    {
        EventLog log;
        CHECK(log.open(path, err));
        CHECK(log.lastSeq() == 3);
        CHECK(log.lastTime() == 1005);
        EventRec e = makeEvent(EV_EXPIRED, 10);
        CHECK(log.append(e, 800) == 4);
        CHECK(e.time == 1005);

        // Scan from seq 2, then stop early.
        std::vector<uint32_t> seen;
        log.scan(2, [&](const EventRec& ev) { seen.push_back(ev.seq); return true; });
        CHECK(seen.size() == 3 && seen[0] == 2 && seen[2] == 4);
        int calls = 0;
        log.scan(1, [&](const EventRec&) { calls++; return calls < 2; });
        CHECK(calls == 2);
    }

    // Header count stays 0 and size matches the formula.
    {
        CHECK(std::filesystem::file_size(path) == 16 + 4 * 48);
        std::ifstream in(path, std::ios::binary);
        FileHeader h;
        in.read(reinterpret_cast<char*>(&h), sizeof h);
        CHECK(std::memcmp(h.magic, "AEGS", 4) == 0);
        CHECK(h.recordCount == 0);
        CHECK(h.recordSize == 48);
    }

    // Cut 10 bytes (a half-written event): open repairs it.
    {
        std::filesystem::resize_file(path, 16 + 4 * 48 - 10);
        EventLog log;
        CHECK(log.open(path, err));
        CHECK(log.lastSeq() == 3);
        CHECK(std::filesystem::file_size(path) == 16 + 3 * 48);
        CHECK(log.dropLast());
        CHECK(log.lastSeq() == 2);
        CHECK(log.lastTime() == 1005);
        EventRec e = makeEvent(EV_UNDO, 10);
        CHECK(log.append(e, 2000) == 3);
    }

    // Redo registry.
    {
        RedoRegistry reg;
        int applied = 0;
        reg.set(EV_REPORT, [&](const EventRec&) { applied++; return true; });
        CHECK(reg.has(EV_REPORT));
        CHECK(!reg.has(EV_CONFIRM));
        EventRec e = makeEvent(EV_REPORT, 1);
        CHECK(reg.apply(e) && applied == 1);
        e.evType = EV_CONFIRM;
        CHECK(!reg.apply(e));
        e.evType = 200;
        CHECK(!reg.apply(e));
    }

    std::remove(path.c_str());
    TEST_DONE();
}
