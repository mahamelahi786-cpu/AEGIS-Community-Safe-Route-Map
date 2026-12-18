#include "check.h"
#include <filesystem>
#include "server/auth/auth.h"

static Request post(const std::string& body) {
    Request r;
    r.method = "POST";
    r.body = body;
    return r;
}

int main() {
    const std::string dir = "/tmp/aegis_test_signup_banned";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;
    {
        FixedFile<BannedRec> f;
        CHECK(f.open(dir + "/banned.bin", err));
        BannedRec r;
        std::memset(&r, 0, sizeof r);
        std::memcpy(r.name, "admin", 5);
        CHECK(f.append(r));
    }
    EventLog log;
    UserStore users;
    SessionStore sessions;
    Settings st;
    BannedNames banned;
    CHECK(log.open(dir + "/events.log", err));
    CHECK(users.open(dir + "/users.bin", err));
    CHECK(sessions.open(dir + "/sessions.bin", err, 1000));
    CHECK(banned.open(dir + "/banned.bin", err));
    Auth auth(users, sessions, log, st);
    auth.setBanned(&banned);

    Response r = auth.signup(post("{\"username\":\"Admin\",\"password\":\"password123\"}"), 1000);
    CHECK(r.status == 400 && r.body.find("not allowed") != std::string::npos);
    CHECK(users.count() == 0);
    CHECK(auth.signup(post("{\"username\":\"zara_ok\",\"password\":\"password123\"}"), 1000).status == 201);

    // The real admin account is created by the server itself, so the ban does not apply.
    std::string e2;
    CHECK(auth.ensureAdmin("admin", "adminpass99", 1000, e2));
    CHECK(users.count() == 2);

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
