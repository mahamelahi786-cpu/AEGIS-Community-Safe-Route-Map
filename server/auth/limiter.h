#pragma once
#include <cstdint>
#include <string>

#include "server/admin/settings.h"
#include "server/common/records.h"

// How many reports a user may still send in the current X/Y window.
struct Quota {
    int left;
    int resetsInMinutes;  // 0 if no report was counted in the window
};

inline Quota reportQuota(const UserRec& u, const Settings& s, int64_t now) {
    int64_t windowSec = (int64_t)s.get(CFG_WINDOW_MIN) * 60;
    int64_t count = u.windowCount;
    if (now - u.windowStart >= windowSec) count = 0;  // window is over
    Quota q;
    int64_t left = (int64_t)s.get(CFG_REPORTS_X) - count;
    q.left = left < 0 ? 0 : (int)left;
    if (count == 0) {
        q.resetsInMinutes = 0;
    } else {
        int64_t remaining = u.windowStart + windowSec - now;
        q.resetsInMinutes = (int)((remaining + 59) / 60);
    }
    return q;
}

// Step 1 of a new report: starts a fresh window if the old one is over, then
// checks the limit. Returns false and a message (for a 429 answer) if no
// reports are left. Changes u in memory only; the caller saves it.
inline bool reportAllowed(UserRec& u, const Settings& s, int64_t now, std::string& msg) {
    int64_t windowSec = (int64_t)s.get(CFG_WINDOW_MIN) * 60;
    if (now - u.windowStart >= windowSec) {
        u.windowStart = now;
        u.windowCount = 0;
    }
    if ((int64_t)u.windowCount >= s.get(CFG_REPORTS_X)) {
        int64_t remaining = u.windowStart + windowSec - now;
        int64_t minutes = (remaining + 59) / 60;
        if (minutes < 1) minutes = 1;
        msg = "0 reports left, resets in " + std::to_string(minutes) + " minutes";
        return false;
    }
    return true;
}

// Step 2: call this only after a NEW report was accepted
// (a duplicate that becomes a confirmation does not use quota).
inline void countReport(UserRec& u) {
    u.windowCount++;
}
