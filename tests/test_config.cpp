#include "check.h"
#include <filesystem>
#include "server/admin/config.h"

static Request makeReq(const std::string& method, const std::string& body = "") {
    Request r;
    r.method = method;
    r.body = body;
    return r;
}

static Request withToken(Request r, const std::string& token) {
    r.headers["authorization"] = "Bearer " + token;
    return r;
}

static std::string cred(const std::string& u, const std::string& p) {
    return "{\"username\":\"" + u + "\",\"password\":\"" + p + "\"}";
}

static std::string tokenOf(const Response& r) {
    FlatJson j;
    std::string t;
    if (j.parse(r.body)) j.getString("token", t);
    return t;
}

static bool has(const Response& r, const std::string& text) {
    return r.body.find(text) != std::string::npos;
}

int main() {
    const std::string dir = "/tmp/aegis_test_config";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;

    // ---- ConfigFile: create defaults, save, reload, refuse bad values ----
    {
        ConfigFile cf(dir + "/config.bin");
        Settings s;
        CHECK(cf.load(s, err));
        CHECK(std::filesystem::exists(dir + "/config.bin"));
        CHECK(s.get(CFG_REPORTS_X) == 5 && s.get(CFG_UTC_OFFSET) == 5);
        CHECK(std::filesystem::file_size(dir + "/config.bin") == 16 + 64);

        s.v[CFG_REPORTS_X] = 9;
        s.v[CFG_UTC_OFFSET] = -3;
        CHECK(cf.save(s, err));
        CHECK(!std::filesystem::exists(dir + "/config.tmp"));
        Settings back;
        CHECK(cf.load(back, err));
        CHECK(back.get(CFG_REPORTS_X) == 9 && back.get(CFG_UTC_OFFSET) == -3);

        // A file with an out-of-range value is refused, not deleted.
        Settings bad;
        bad.v[CFG_REPORTS_X] = 0;
        CHECK(cf.save(bad, err));
        Settings tryLoad;
        CHECK(!cf.load(tryLoad, err));
        CHECK(err.find("reportsX") != std::string::npos);
        CHECK(std::filesystem::exists(dir + "/config.bin"));

        Settings good;
        CHECK(cf.save(good, err));
        CHECK(cf.load(tryLoad, err));
        std::string why;
        CHECK(settingsValid(good, why));
    }

    // ---- Admin routes ----
    {
        EventLog log;
        UserStore users;
        SessionStore sessions;
        Settings st;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(users.open(dir + "/users.bin", err));
        CHECK(sessions.open(dir + "/sessions.bin", err, 1000));
        ConfigFile cf(dir + "/config.bin");
        CHECK(cf.load(st, err));
        Auth auth(users, sessions, log, st);
        AdminConfig ac(auth, cf, st, log);
        int hookCalls = 0;
        ac.onChanged = [&] { hookCalls++; };

        std::string aerr;
        CHECK(auth.ensureAdmin("admin", "adminpass99", 1000, aerr));
        CHECK(auth.signup(makeReq("POST", cred("normal1", "password123")), 1000).status == 201);
        std::string adminTok = tokenOf(auth.login(makeReq("POST", cred("admin", "adminpass99")), 2000));
        std::string userTok = tokenOf(auth.login(makeReq("POST", cred("normal1", "password123")), 2000));
        uint32_t adminId = users.findByName("admin");

        // GET: admin sees values and ranges; others are refused.
        Response r = ac.get(withToken(makeReq("GET"), adminTok), 2001);
        CHECK(r.status == 200 && has(r, "\"reportsX\":5") && has(r, "\"ranges\""));
        CHECK(ac.get(withToken(makeReq("GET"), userTok), 2001).status == 403);
        CHECK(ac.get(makeReq("GET"), 2001).status == 401);

        // PUT a valid subset: live change, saved, one event, hook called.
        uint32_t before = log.lastSeq();
        r = ac.put(withToken(makeReq("PUT", "{\"reportsX\":1,\"nightMultiplier\":30}"), adminTok), 2002);
        CHECK(r.status == 200);
        CHECK(st.get(CFG_REPORTS_X) == 1 && st.get(CFG_NIGHT_MULT) == 30);
        CHECK(log.lastSeq() == before + 1);
        EventRec e;
        CHECK(log.read(log.lastSeq(), e));
        CHECK(e.evType == EV_CONFIG_CHANGED && e.valueA == 2 && e.actorId == adminId);
        CHECK(hookCalls == 1);
        Settings fromDisk;
        CHECK(cf.load(fromDisk, err));
        CHECK(fromDisk.get(CFG_REPORTS_X) == 1 && fromDisk.get(CFG_NIGHT_MULT) == 30);

        // All or nothing: one bad value means nothing changes.
        before = log.lastSeq();
        r = ac.put(withToken(makeReq("PUT", "{\"reportsX\":7,\"nightStart\":99}"), adminTok), 2003);
        CHECK(r.status == 400 && has(r, "nightStart"));
        CHECK(st.get(CFG_REPORTS_X) == 1);
        CHECK(cf.load(fromDisk, err) && fromDisk.get(CFG_REPORTS_X) == 1);
        CHECK(log.lastSeq() == before);
        CHECK(hookCalls == 1);

        // Other bad requests.
        CHECK(ac.put(withToken(makeReq("PUT", "{\"foo\":1}"), adminTok), 2004).status == 400);
        CHECK(ac.put(withToken(makeReq("PUT", "{\"reportsX\":\"5\"}"), adminTok), 2004).status == 400);
        CHECK(ac.put(withToken(makeReq("PUT", "{\"reportsX\":5.5}"), adminTok), 2004).status == 400);
        CHECK(ac.put(withToken(makeReq("PUT", "{}"), adminTok), 2004).status == 400);
        CHECK(ac.put(withToken(makeReq("PUT", "nope"), adminTok), 2004).status == 400);
        CHECK(ac.put(withToken(makeReq("PUT", "{\"reportsX\":2}"), userTok), 2004).status == 403);
        CHECK(st.get(CFG_REPORTS_X) == 1);

        // Same value again: nothing changed, no new event.
        before = log.lastSeq();
        CHECK(ac.put(withToken(makeReq("PUT", "{\"reportsX\":1}"), adminTok), 2005).status == 200);
        CHECK(log.lastSeq() == before);

        // /me already uses the new X.
        r = auth.me(withToken(makeReq("GET"), userTok), 2006);
        CHECK(has(r, "\"reportsLeft\":1"));

        // Lock mode.
        CHECK(ac.put(withToken(makeReq("PUT", "{\"lockMode\":1}"), adminTok), 2007).status == 200);
        UserRec normal, adminRec;
        CHECK(users.get(users.findByName("normal1"), normal));
        CHECK(users.get(adminId, adminRec));
        Response lockErr;
        CHECK(lockBlocks(st, normal, lockErr));
        CHECK(lockErr.status == 423 && has(lockErr, "read-only for moderation"));
        CHECK(!lockBlocks(st, adminRec, lockErr));
        CHECK(ac.put(withToken(makeReq("PUT", "{\"lockMode\":0}"), adminTok), 2008).status == 200);
        CHECK(!lockBlocks(st, normal, lockErr));
    }

    // ---- X/Y limiter ----
    {
        Settings s;
        s.v[CFG_REPORTS_X] = 2;
        s.v[CFG_WINDOW_MIN] = 60;
        UserRec u;
        std::memset(&u, 0, sizeof u);
        std::string msg;
        const int64_t t = 10000;
        CHECK(reportAllowed(u, s, t, msg));
        CHECK(reportQuota(u, s, t).left == 2);
        countReport(u);
        CHECK(reportAllowed(u, s, t + 10, msg));
        countReport(u);
        CHECK(reportQuota(u, s, t + 10).left == 0);
        CHECK(!reportAllowed(u, s, t + 10, msg));
        CHECK(msg == "0 reports left, resets in 60 minutes");
        CHECK(!reportAllowed(u, s, t + 3599, msg));
        CHECK(msg == "0 reports left, resets in 1 minutes");
        CHECK(reportAllowed(u, s, t + 3600, msg));  // new window
        CHECK(u.windowCount == 0);
        // Raising X takes effect at once.
        countReport(u);
        countReport(u);
        s.v[CFG_REPORTS_X] = 3;
        CHECK(reportAllowed(u, s, t + 3601, msg));
    }

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
