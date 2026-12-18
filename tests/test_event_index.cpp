#include "check.h"
#include <filesystem>
#include "server/common/event_types.h"
#include "server/storage/event_index.h"

static void addEvents(EventLog& log, int n, int64_t t0) {
    for (int i = 0; i < n; i++) {
        EventRec e;
        std::memset(&e, 0, sizeof e);
        e.evType = EV_REPORT;
        e.targetId = (uint32_t)(i + 1);
        log.append(e, t0 + i * 10);
    }
}

int main() {
    const std::string dir = "/tmp/aegis_test_idx";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;

    // 20 events: seq 1..20, times 1000..1190. Entries at seq 8 (1070) and 16 (1150).
    {
        EventLog log;
        EventIndex idx;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(idx.open(dir + "/events.idx", log, err));
        log.onAppend = [&](const EventRec& e) { idx.onEvent(e); };
        addEvents(log, 20, 1000);
        CHECK(idx.count() == 2);
        CHECK(idx.startSeq(1069) == 0);
        CHECK(idx.startSeq(1070) == 8);
        CHECK(idx.startSeq(1149) == 8);
        CHECK(idx.startSeq(5000) == 16);
    }

    // Restart: same answers.
    {
        EventLog log;
        EventIndex idx;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(idx.open(dir + "/events.idx", log, err));
        CHECK(idx.count() == 2 && idx.startSeq(1100) == 8);
    }

    // Index file lost: it is rebuilt from the log.
    {
        std::filesystem::remove(dir + "/events.idx");
        EventLog log;
        EventIndex idx;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(idx.open(dir + "/events.idx", log, err));
        CHECK(idx.count() == 2 && idx.startSeq(5000) == 16);
    }

    // Log is shorter than the index (crash): entries past the end are removed.
    {
        EventLog log;
        CHECK(log.open(dir + "/events.log", err));
        for (int i = 0; i < 5; i++) CHECK(log.dropLast());
        CHECK(log.lastSeq() == 15);
        EventIndex idx;
        CHECK(idx.open(dir + "/events.idx", log, err));
        CHECK(idx.count() == 1 && idx.startSeq(5000) == 8);
    }

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
