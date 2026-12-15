#pragma once
#include <cstdint>
#include <functional>

#include "server/common/records.h"

// Recovery replays events.log. For each event type, the owner of that rule
// registers a function here that re-applies the event to the records
// (only if the record's lastSeq is older than the event's seq).
class RedoRegistry {
public:
    typedef std::function<bool(const EventRec&)> RedoFn;

    void set(uint8_t evType, RedoFn fn) {
        if (evType < SLOTS) fns_[evType] = fn;
    }

    bool has(uint8_t evType) const {
        return evType < SLOTS && (bool)fns_[evType];
    }

    // Returns false if nothing is registered for this type or the function fails.
    bool apply(const EventRec& e) const {
        if (!has(e.evType)) return false;
        return fns_[e.evType](e);
    }

private:
    static const int SLOTS = 16;
    RedoFn fns_[SLOTS];
};
