#pragma once
#include <cstring>
#include <string>

#include "server/ds/skiplist.h"
#include "server/storage/event_log.h"
#include "server/storage/fixed_file.h"

// events.idx holds one entry (time, seq) for every 8th event.
// At start it is loaded into a skip list; replay uses a floor search on it
// to find where to start reading events.log.
class EventIndex {
public:
    static const uint32_t EVERY = 8;

    // Repairs the file against the log, then loads it into the skip list:
    //  - entries that point past the end of the log are removed
    //  - missing entries are added (read from the log)
    bool open(const std::string& path, EventLog& log, std::string& err) {
        if (!file_.open(path, err)) return false;
        while (file_.count() > 0) {
            IdxRec r;
            if (!file_.read(file_.count() - 1, r)) {
                err = path + ": cannot read the last index entry";
                return false;
            }
            if (r.seq <= log.lastSeq()) break;
            if (!file_.dropLast()) {
                err = path + ": cannot repair the index";
                return false;
            }
        }
        uint32_t expected = log.lastSeq() / EVERY;
        while (file_.count() < expected) {
            uint32_t seq = (file_.count() + 1) * EVERY;
            EventRec e;
            if (!log.read(seq, e)) {
                err = path + ": cannot read an event to rebuild the index";
                return false;
            }
            if (!addEntry(e)) {
                err = path + ": cannot add an index entry";
                return false;
            }
        }
        for (uint32_t i = 0; i < file_.count(); i++) {
            IdxRec r;
            if (!file_.read(i, r)) {
                err = path + ": cannot read an index entry";
                return false;
            }
            skip_.insert(r.time, r.seq);
        }
        return true;
    }

    // Called after every appended event (see EventLog::onAppend).
    bool onEvent(const EventRec& e) {
        if (e.seq % EVERY != 0) return true;
        if (!addEntry(e)) return false;
        skip_.insert(e.time, e.seq);
        return true;
    }

    // Seq of the last indexed event at or before time t, or 0 if there is none
    // (then replay starts reading from the beginning of the log).
    uint32_t startSeq(int64_t t) const {
        int64_t ft;
        uint32_t fs;
        if (!skip_.floor(t, ft, fs)) return 0;
        return fs;
    }

    uint32_t count() const { return file_.count(); }

private:
    bool addEntry(const EventRec& e) {
        IdxRec r;
        std::memset(&r, 0, sizeof r);
        r.time = e.time;
        r.seq = e.seq;
        return file_.append(r);
    }

    FixedFile<IdxRec> file_;
    SkipList skip_;
};
