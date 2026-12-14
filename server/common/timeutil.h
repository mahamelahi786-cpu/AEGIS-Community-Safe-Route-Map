#pragma once
#include <cstdint>
#include <ctime>

// Current time in UTC seconds.
inline int64_t nowSeconds() {
    return (int64_t)time(nullptr);
}

// Local hour (0-23) for a given UTC offset in hours.
inline int localHour(int64_t now, int offsetHours) {
    int64_t t = now + (int64_t)offsetHours * 3600;
    int64_t h = (t / 3600) % 24;
    if (h < 0) h += 24;
    return (int)h;
}

// True if the hour is night. If start > end (for example 20 and 6),
// the night wraps around midnight.
inline bool isNightHour(int hour, int start, int end) {
    if (start > end) return hour >= start || hour < end;
    return hour >= start && hour < end;
}
