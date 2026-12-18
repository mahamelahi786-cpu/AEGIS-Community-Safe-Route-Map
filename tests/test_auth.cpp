#include "check.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include "server/auth/auth.h"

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
    const std::string dir = "/tmp/aegis_test_auth";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;
    const int64_t t0 = 1000;
    std::string tokenA, tokenP;

    {
        EventLog log;
        UserStore users;
        SessionStore sessions;
        Settings st;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(users.open(dir + "/users.bin", err));
        CHECK(sessions.open(dir + "/sessions.bin", err, t0));
        Auth auth(users, sessions, log, st);

        // Signup: good, then every kind of bad input.
        Response r = auth.signup(makeReq("POST", cred("Zara_1", "password123")), t0);
        CHECK(r.status == 201);
        CHECK(users.count() == 1);
        CHECK(log.lastSeq() == 1);
        EventRec e;
        CHECK(log.read(1, e) && e.evType == EV_SIGNUP && e.targetId == 1);
        UserRec u;
        CHECK(users.get(1, u) && u.lastSeq == 1 && UserStore::nameOf(u) == "zara_1");
        CHECK(auth.signup(makeReq("POST", cred("ZARA_1", "password123")), t0).status == 409);
        CHECK(auth.signup(makeReq("POST", cred("ab", "password123")), t0).status == 400);
        CHECK(auth.signup(makeReq("POST", cred("bad name!", "password123")), t0).status == 400);
        CHECK(auth.signup(makeReq("POST", cred("abcdefghijklmnopqrstu", "password123")), t0).status == 400);
        CHECK(auth.signup(makeReq("POST", cred("shortpw", "short")), t0).status == 400);
        CHECK(auth.signup(makeReq("POST", "not json"), t0).status == 400);
        CHECK(auth.signup(makeReq("POST", "{\"username\":\"nopass\"}"), t0).status == 400);
        CHECK(users.count() == 1);

        // The password is never stored as plain text.
        {
            std::ifstream in(dir + "/users.bin", std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes.find("password123") == std::string::npos);
        }

        // Login and the token check.
        r = auth.login(makeReq("POST", cred("zara_1", "password123")), t0);
        CHECK(r.status == 200);
        tokenA = tokenOf(r);
        CHECK(tokenA.size() == 64);
        CHECK(has(r, "\"role\":\"user\""));
        Request meReq = withToken(makeReq("GET"), tokenA);
        UserRec who;
        Response bad;
        CHECK(auth.authenticate(meReq, t0 + 10, who, bad) && who.id == 1);
        r = auth.me(meReq, t0 + 10);
        CHECK(r.status == 200 && has(r, "\"username\":\"zara_1\"") && has(r, "\"reportsLeft\":5"));
        CHECK(auth.me(makeReq("GET"), t0).status == 401);
        CHECK(auth.me(withToken(makeReq("GET"), "abc"), t0).status == 401);
        CHECK(auth.me(withToken(makeReq("GET"), std::string(64, '0')), t0).status == 401);

        // Wrong password and unknown user give the same answer.
        Response w1 = auth.login(makeReq("POST", cred("zara_1", "wrongpass1")), t0);
        Response w2 = auth.login(makeReq("POST", cred("nobody_x", "wrongpass1")), t0);
        CHECK(w1.status == 401 && w1.body == w2.body);
        CHECK(has(w1, "Wrong username or password"));

        // Five wrong passwords: the sixth try is blocked, even with the right password.
        CHECK(auth.signup(makeReq("POST", cred("lock_me", "rightpass1")), t0).status == 201);
        for (int i = 0; i < 5; i++)
            CHECK(auth.login(makeReq("POST", cred("lock_me", "wrongpass1")), 3000).status == 401);
        r = auth.login(makeReq("POST", cred("lock_me", "rightpass1")), 3000);
        CHECK(r.status == 429 && has(r, "Try again in 5 minutes"));
        CHECK(auth.login(makeReq("POST", cred("lock_me", "rightpass1")), 3301).status == 200);

        // Logout ends the session.
        std::string tokenB = tokenOf(auth.login(makeReq("POST", cred("zara_1", "password123")), 3400));
        CHECK(auth.authenticate(withToken(makeReq("GET"), tokenB), 3401, who, bad));
        CHECK(auth.logout(withToken(makeReq("POST"), tokenB)).status == 200);
        CHECK(!auth.authenticate(withToken(makeReq("GET"), tokenB), 3402, who, bad));
        CHECK(bad.status == 401);

        // Admin account from the env file: created once, role admin, 403 for users.
        std::string aerr;
        CHECK(auth.ensureAdmin("admin", "adminpass99", t0, aerr));
        CHECK(auth.ensureAdmin("admin", "adminpass99", t0, aerr));
        CHECK(users.count() == 3);
        r = auth.login(makeReq("POST", cred("admin", "adminpass99")), 4000);
        CHECK(r.status == 200 && has(r, "\"role\":\"admin\""));
        std::string adminToken = tokenOf(r);
        CHECK(auth.authenticateAdmin(withToken(makeReq("GET"), adminToken), 4001, who, bad));
        CHECK(!auth.authenticateAdmin(meReq, 4001, who, bad));
        CHECK(bad.status == 403);
        CHECK(!auth.ensureAdmin("ad", "adminpass99", t0, aerr));
        CHECK(!auth.ensureAdmin("admin2", "short", t0, aerr));

        // One more session that must survive a restart.
        tokenP = tokenOf(auth.login(makeReq("POST", cred("zara_1", "password123")), 5000));

        // Session expiry: 12 hours = 43200 seconds after login at t0.
        CHECK(auth.authenticate(meReq, t0 + 43199, who, bad));
        CHECK(!auth.authenticate(meReq, t0 + 43200, who, bad));
        CHECK(bad.status == 401 && has(bad, "session expired"));
        CHECK(!auth.authenticate(meReq, t0 + 10, who, bad));  // ended for good
    }

    // Restart: accounts, sessions and the event count come back from the files.
    {
        EventLog log;
        UserStore users;
        SessionStore sessions;
        Settings st;
        CHECK(log.open(dir + "/events.log", err));
        CHECK(users.open(dir + "/users.bin", err));
        CHECK(sessions.open(dir + "/sessions.bin", err, 44300));
        Auth auth(users, sessions, log, st);
        CHECK(users.count() == 3);
        CHECK(log.lastSeq() == 3);
        CHECK(users.findByName("lock_me") == 2);
        UserRec who;
        Response bad;
        CHECK(auth.authenticate(withToken(makeReq("GET"), tokenP), 44300, who, bad));
        CHECK(!auth.authenticate(withToken(makeReq("GET"), tokenA), 44300, who, bad));
        CHECK(auth.login(makeReq("POST", cred("zara_1", "password123")), 44300).status == 200);
        CHECK(auth.signup(makeReq("POST", cred("new_user", "password123")), 44300).status == 201);
        CHECK(log.lastSeq() == 4);
        auth.tick(44300 + 100000);
        CHECK(!auth.authenticate(withToken(makeReq("GET"), tokenP), 44300 + 100000, who, bad));
    }

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
