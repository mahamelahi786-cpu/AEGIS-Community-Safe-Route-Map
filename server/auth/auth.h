#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

#include "server/admin/settings.h"
#include "server/auth/limiter.h"
#include "server/auth/password.h"
#include "server/auth/sessions.h"
#include "server/auth/users.h"
#include "server/common/event_types.h"
#include "server/common/json.h"
#include "server/storage/banned_names.h"
#include "server/net/http_server.h"
#include "server/storage/event_log.h"

// Signup, login, logout, /me and the token check used by every other route.
// Everything runs on the single worker thread, so there are no locks here.
class Auth {
public:
    Auth(UserStore& users, SessionStore& sessions, EventLog& log, const Settings& settings)
        : users_(users), sessions_(sessions), log_(log), st_(settings) {}

    void setBanned(BannedNames* b) { banned_ = b; }

    // POST /signup {"username","password"}
    Response signup(const Request& req, int64_t now) {
        std::string name, pass;
        Response bad;
        if (!readCredentials(req, name, pass, bad)) return bad;
        name = lower(name);
        if (!validUsername(name))
            return reply(400, errorJson("BAD_USERNAME",
                "Username must be 3 to 20 characters: a-z, 0-9, _"));
        if (pass.size() < 8 || pass.size() > 64)
            return reply(400, errorJson("BAD_PASSWORD", "Password must be 8 to 64 characters"));
        if (banned_ && banned_->isBanned(name))
            return reply(400, errorJson("BANNED", "This username is not allowed. Try another."));
        if (users_.findByName(name) != 0)
            return reply(409, errorJson("TAKEN", "This username is already taken"));
        uint32_t id = 0;
        if (!createUser(name, pass, 0, now, id))
            return reply(500, errorJson("STORAGE_ERROR", "Could not save the account"));
        return reply(201, JsonWriter().boolean("ok", true).str("username", name).finish());
    }

    // POST /login {"username","password"}
    Response login(const Request& req, int64_t now) {
        std::string name, pass;
        Response bad;
        if (!readCredentials(req, name, pass, bad)) return bad;
        name = lower(name);

        if (attempts_.size() > 5000) attempts_.clear();  // keep memory bounded
        Attempt& a = attempts_[name];
        if (a.lockedUntil > now) {
            int minutes = (int)((a.lockedUntil - now + 59) / 60);
            return reply(429, errorJson("RATE_LIMIT",
                "Too many wrong passwords. Try again in " + std::to_string(minutes) + " minutes"));
        }

        // Unknown users get the same amount of work, so timing does not leak.
        UserRec u;
        uint8_t hash[32];
        bool ok = false;
        uint32_t id = name.size() <= 20 ? users_.findByName(name) : 0;
        if (id != 0 && users_.get(id, u)) {
            if (hashPassword(pass, u.salt, hash)) ok = sameBytes(hash, u.hash, 32);
        } else {
            uint8_t dummySalt[16] = {0};
            hashPassword(pass, dummySalt, hash);
        }

        if (!ok) {
            if (a.fails == 0 || now - a.windowStart > 15 * 60) {
                a.windowStart = now;
                a.fails = 0;
            }
            a.fails++;
            if (a.fails >= 5) {  // 5 wrong in 15 minutes: wait 5 minutes
                a.lockedUntil = now + 5 * 60;
                a.fails = 0;
            }
            return reply(401, errorJson("BAD_LOGIN", "Wrong username or password"));
        }

        attempts_.erase(name);
        std::string token;
        int64_t expiresAt = 0;
        if (!sessions_.create(u.id, now, st_.get(CFG_SESSION_HOURS), token, expiresAt))
            return reply(500, errorJson("STORAGE_ERROR", "Could not start a session"));
        return reply(200, JsonWriter()
                              .boolean("ok", true)
                              .str("token", token)
                              .num("expiresAt", expiresAt)
                              .str("username", name)
                              .str("role", u.role == 1 ? "admin" : "user")
                              .finish());
    }

    // POST /logout
    Response logout(const Request& req) {
        std::string token;
        if (bearerToken(req, token)) sessions_.end(token);
        return reply(200, okJson());
    }

    // GET /me
    Response me(const Request& req, int64_t now) {
        UserRec u;
        Response err;
        if (!authenticate(req, now, u, err)) return err;
        Quota q = reportQuota(u, st_, now);
        return reply(200, JsonWriter()
                              .boolean("ok", true)
                              .str("username", UserStore::nameOf(u))
                              .str("role", u.role == 1 ? "admin" : "user")
                              .num("reputation", u.reputation)
                              .num("reportsLeft", q.left)
                              .num("resetsInMinutes", q.resetsInMinutes)
                              .finish());
    }

    // Token check for every protected route. On failure, err holds the 401 answer.
    bool authenticate(const Request& req, int64_t now, UserRec& user, Response& err) {
        std::string token;
        if (!bearerToken(req, token)) {
            err = reply(401, errorJson("UNAUTHORIZED", "Please sign in first"));
            return false;
        }
        uint32_t id = sessions_.lookup(token, now);
        if (id == 0 || !users_.get(id, user)) {
            err = reply(401, errorJson("UNAUTHORIZED", "Your session expired. Please sign in again."));
            return false;
        }
        return true;
    }

    // Same as authenticate, but the user must be an admin (403 otherwise).
    bool authenticateAdmin(const Request& req, int64_t now, UserRec& user, Response& err) {
        if (!authenticate(req, now, user, err)) return false;
        if (user.role != 1) {
            err = reply(403, errorJson("FORBIDDEN", "Admins only"));
            return false;
        }
        return true;
    }

    // Creates the admin account on first start (from the private env file).
    bool ensureAdmin(const std::string& name, const std::string& pass, int64_t now,
                     std::string& err) {
        std::string n = lower(name);
        if (!validUsername(n)) { err = "admin username is not valid"; return false; }
        if (pass.size() < 8 || pass.size() > 64) { err = "admin password must be 8 to 64 characters"; return false; }
        if (users_.findByName(n) != 0) return true;  // already exists
        uint32_t id = 0;
        if (!createUser(n, pass, 1, now, id)) { err = "could not create the admin account"; return false; }
        return true;
    }

    // Called by the timer: ends expired sessions, forgets old login attempts.
    void tick(int64_t now) {
        sessions_.purgeExpired(now);
        for (auto it = attempts_.begin(); it != attempts_.end();) {
            if (it->second.lockedUntil <= now && now - it->second.windowStart > 15 * 60)
                it = attempts_.erase(it);
            else
                ++it;
        }
    }

private:
    struct Attempt {
        int fails = 0;
        int64_t windowStart = 0;
        int64_t lockedUntil = 0;
    };

    static Response reply(int status, const std::string& body) {
        Response r;
        r.status = status;
        r.body = body;
        return r;
    }

    static std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        return s;
    }

    static bool validUsername(const std::string& s) {
        if (s.size() < 3 || s.size() > 20) return false;
        for (char c : s)
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
        return true;
    }

    static bool bearerToken(const Request& req, std::string& token) {
        auto it = req.headers.find("authorization");
        if (it == req.headers.end()) return false;
        const std::string& v = it->second;
        if (v.size() <= 7 || v.compare(0, 7, "Bearer ") != 0) return false;
        token = v.substr(7);
        return true;
    }

    static bool readCredentials(const Request& req, std::string& name, std::string& pass,
                                Response& bad) {
        FlatJson j;
        if (!j.parse(req.body)) {
            bad = reply(400, errorJson("BAD_JSON", "Request body must be a flat JSON object"));
            return false;
        }
        if (!j.getString("username", name) || !j.getString("password", pass)) {
            bad = reply(400, errorJson("BAD_INPUT", "username and password are required"));
            return false;
        }
        return true;
    }

    // Order from the guide: user record first (lastSeq = the coming event's seq),
    // then the SIGNUP event. Start-up recovery removes a user whose event is missing.
    bool createUser(const std::string& name, const std::string& pass, uint8_t role,
                    int64_t now, uint32_t& idOut) {
        UserRec u;
        std::memset(&u, 0, sizeof u);
        UserStore::setName(u, name);
        if (!randomBytes(u.salt, sizeof u.salt)) return false;
        if (!hashPassword(pass, u.salt, u.hash)) return false;
        u.createdAt = now;
        u.role = role;
        u.lastSeq = log_.lastSeq() + 1;
        if (!users_.add(u)) return false;

        EventRec e;
        std::memset(&e, 0, sizeof e);
        e.evType = EV_SIGNUP;
        e.actorId = u.id;
        e.targetId = u.id;
        e.valueA = role;
        if (log_.append(e, now) == 0) {
            users_.dropLast();
            return false;
        }
        idOut = u.id;
        return true;
    }

    UserStore& users_;
    SessionStore& sessions_;
    EventLog& log_;
    const Settings& st_;
    BannedNames* banned_ = nullptr;
    std::unordered_map<std::string, Attempt> attempts_;
};
