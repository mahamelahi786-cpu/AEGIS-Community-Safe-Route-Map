#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "server/common/records.h"
#include "server/storage/fixed_file.h"

// Append-only log of every change. Records are never rewritten.
// Event number seq lives at byte 16 + (seq - 1) * 48, so reading it is one seek.
// The header count stays 0; the count comes from the file size.
class EventLog {
public:
    EventLog() : file_(false), lastTime_(0) {}

    // Opens or creates the log. A half-written last record is cut off by FixedFile.
    bool open(const std::string& path, std::string& err) {
        if (!file_.open(path, err)) return false;
        lastTime_ = 0;
        if (file_.count() > 0) {
            EventRec last;
            if (!file_.read(file_.count() - 1, last)) {
                err = path + ": cannot read the last event";
                return false;
            }
            lastTime_ = last.time;
        }
        return true;
    }

    // Seq of the newest event (0 if the log is empty).
    uint32_t lastSeq() const { return file_.count(); }
    int64_t lastTime() const { return lastTime_; }

    // Sets e.seq and e.time, writes the event and flushes.
    // Time never goes backwards: time = max(now, time of the previous event).
    // Returns the new seq, or 0 if the write failed.
    uint32_t append(EventRec& e, int64_t now) {
        e.seq = file_.count() + 1;
        e.time = (now < lastTime_) ? lastTime_ : now;
        if (!file_.append(e)) return 0;
        lastTime_ = e.time;
        if (onAppend) onAppend(e);
        return e.seq;
    }

    // Reads the event with this seq (first event is seq 1).
    bool read(uint32_t seq, EventRec& out) {
        if (seq == 0) return false;
        return file_.read(seq - 1, out);
    }

    // Calls fn for every event from fromSeq to the end, in order.
    // fn returns false to stop early.
    void scan(uint32_t fromSeq, const std::function<bool(const EventRec&)>& fn) {
        if (fromSeq == 0) fromSeq = 1;
        for (uint32_t s = fromSeq; s <= file_.count(); s++) {
            EventRec e;
            if (!file_.read(s - 1, e)) return;
            if (!fn(e)) return;
        }
    }

    // Removes the newest event (used by crash recovery only).
    bool dropLast() {
        if (!file_.dropLast()) return false;
        lastTime_ = 0;
        if (file_.count() > 0) {
            EventRec last;
            if (file_.read(file_.count() - 1, last)) lastTime_ = last.time;
        }
        return true;
    }

    // Called after every successful append (used by the events.idx index).
    std::function<void(const EventRec&)> onAppend;

private:
    FixedFile<EventRec> file_;
    int64_t lastTime_;
};
