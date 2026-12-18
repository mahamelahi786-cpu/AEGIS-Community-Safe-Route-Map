#pragma once
#include <cstring>
#include <string>
#include <vector>

#include "server/auth/password.h"
#include "server/common/hex.h"
#include "server/common/records.h"
#include "server/ds/hash_table.h"
#include "server/storage/fixed_file.h"

// Login tokens stored in sessions.bin (32 raw bytes each).
// The client sees the token as 64 hex characters.
// The token -> session lookup uses our own HashTable.
class SessionStore {
public:
    // Loads live, not-yet-expired sessions into memory.
    bool open(const std::string& path, std::string& err, int64_t now) {
        if (!file_.open(path, err)) return false;
        live_.clear();
        for (uint32_t i = 0; i < file_.count(); i++) {
            SessionRec s;
            if (!file_.read(i, s)) {
                err = path + ": cannot read a session record";
                return false;
            }
            if (s.status == 1 && s.expiresAt > now) {
                Entry e;
                e.slot = i;
                e.userId = s.userId;
                e.expiresAt = s.expiresAt;
                live_.put(toHex(s.token, 32), e);
            }
        }
        return true;
    }

    // Makes a new session and returns its token as hex.
    bool create(uint32_t userId, int64_t now, int hours, std::string& tokenHex,
                int64_t& expiresAt) {
        SessionRec s;
        std::memset(&s, 0, sizeof s);
        if (!randomBytes(s.token, 32)) return false;
        s.userId = userId;
        s.status = 1;
        s.createdAt = now;
        s.expiresAt = now + (int64_t)hours * 3600;
        uint32_t slot = file_.count();
        if (!file_.append(s)) return false;
        Entry e;
        e.slot = slot;
        e.userId = userId;
        e.expiresAt = s.expiresAt;
        tokenHex = toHex(s.token, 32);
        live_.put(tokenHex, e);
        expiresAt = s.expiresAt;
        return true;
    }

    // Returns the user id for a valid token, or 0 (unknown, logged out, expired).
    uint32_t lookup(const std::string& tokenHex, int64_t now) {
        Entry* e = live_.find(tokenHex);
        if (!e) return 0;
        if (e->expiresAt <= now) {
            end(tokenHex);
            return 0;
        }
        return e->userId;
    }

    // Logout: marks the session as ended on disk and in memory.
    bool end(const std::string& tokenHex) {
        Entry* e = live_.find(tokenHex);
        if (!e) return false;
        uint32_t slot = e->slot;
        SessionRec s;
        if (file_.read(slot, s)) {
            s.status = 0;
            file_.write(slot, s);
        }
        live_.erase(tokenHex);
        return true;
    }

    // Ends every expired session (called by the timer tick). Returns how many.
    int purgeExpired(int64_t now) {
        std::vector<std::string> old;
        live_.forEach([&](const std::string& k, Entry& v) {
            if (v.expiresAt <= now) old.push_back(k);
        });
        for (const std::string& t : old) end(t);
        return (int)old.size();
    }

    size_t liveCount() const { return live_.size(); }

private:
    struct Entry {
        uint32_t slot = 0;
        uint32_t userId = 0;
        int64_t expiresAt = 0;
    };
    FixedFile<SessionRec> file_;
    HashTable<std::string, Entry> live_;
};
