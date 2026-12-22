#include "check.h"
#include <filesystem>
#include "server/admin/snapshots.h"
#include "server/admin/stats.h"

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

static std::vector<HazardRec> fake(int n) {
    std::vector<HazardRec> v;
    for (int i = 0; i < n; i++) {
        HazardRec h;
        std::memset(&h, 0, sizeof h);
        h.id = (uint32_t)(i + 1);
        h.createdAt = 1000 + i;
        h.x = (uint8_t)(2 + i % 4);
        h.y = 7;
        h.type = (uint8_t)(i % 8 + 1);
        h.severity = 3;
        h.status = 1;
        v.push_back(h);
    }
    return v;
}

int main() {
    const std::string dir = "/tmp/aegis_test_stats";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    std::string err;

    EventLog log;
    UserStore users;
    SessionStore sessions;
    Settings st;
    BannedNames banned;
    Archive archive;
    CHECK(log.open(dir + "/events.log", err));
    CHECK(users.open(dir + "/users.bin", err));
    CHECK(sessions.open(dir + "/sessions.bin", err, 1000));
    CHECK(banned.open(dir + "/banned.bin", err));
    CHECK(archive.open(dir + "/archive.bin", err));
    Auth auth(users, sessions, log, st);

    std::string aerr;
    CHECK(auth.ensureAdmin("admin", "adminpass99", 1000, aerr));
    CHECK(auth.signup(makeReq("POST", cred("normal1", "password123")), 1000).status == 201);
    std::string adminTok = tokenOf(auth.login(makeReq("POST", cred("admin", "adminpass99")), 2000));
    std::string userTok = tokenOf(auth.login(makeReq("POST", cred("normal1", "password123")), 2000));
    Request adminReq = withToken(makeReq("POST"), adminTok);

    SnapshotService svc(archive, log, st, auth);

    // Hazard data not connected yet.
    CHECK(svc.post(adminReq, 2001).status == 503);
    CHECK(svc.post(withToken(makeReq("POST"), userTok), 2001).status == 403);
    CHECK(svc.post(makeReq("POST"), 2001).status == 401);

    //admin button.
    svc.collectActive = [](std::vector<HazardRec>& active, std::string& err){
        active = fake(150);
        err.clear();
        return true;
    };
    Response r = svc.post(adminReq, 2002);
    CHECK(r.status == 200 && has(r, "\"items\":150") && has(r, "\"originalBytes\":7200"));
    CHECK(has(r, "\"savedPercent\"") && has(r, "\"ratioMeaningful\":true"));
    CHECK(archive.count() == 1 && archive.lastSnapshotSeq() == log.lastSeq());
    CHECK(svc.post(withToken(makeReq("POST"), userTok), 2003).status == 403);
    CHECK(archive.count() == 1);

    // Automatic snapshot every N events (checked by the tick).
    st.v[CFG_SNAPSHOT_EVERY] = 10;
    svc.tick(3000);
    CHECK(archive.count() == 1);
    for (int i = 0; i < 10; i++) {
        EventRec e;
        std::memset(&e, 0, sizeof e);
        e.evType = 2;
        CHECK(log.append(e, 3000 + i) != 0);
    }
    svc.tick(3100);
    CHECK(archive.count() == 2);
    CHECK(archive.lastSnapshotSeq() == log.lastSeq());
    svc.tick(3200);
    CHECK(archive.count() == 2);

    //stats.
    AdminStats stats(auth, log, users, sessions, banned, archive, dir);
    stats.queueDepth = [] { return (size_t)3; };
    stats.hazardsTotal = [] { return (uint32_t)150; };
    stats.hazardsActive = [](uint32_t& count, std::string& err){
        count = 140;
        err.clear();
        return true;
    };

    CountingBloom bloom;
    bloom.noteResult(true);
    bloom.noteResult(false);
    stats.bloom = &bloom;

    r = stats.get(withToken(makeReq("GET"), adminTok), 3300);
    CHECK(r.status == 200);
    CHECK(has(r, "\"queueDepth\":3") && has(r, "\"users\":2") && has(r, "\"sessions\":2"));
    CHECK(has(r, "\"events\":12") && has(r, "\"total\":150") && has(r, "\"active\":140"));
    CHECK(has(r, "\"positives\":2") && has(r, "\"realDuplicates\":1") && has(r, "\"falsePositives\":1"));
    CHECK(has(r, "\"snapshots\":2") && has(r, "\"ratioMeaningful\":true"));
    CHECK(has(r, "\"users.bin\":") && has(r, "\"archive.bin\":") && has(r, "\"hazards.bin\":0"));
    CHECK(stats.get(withToken(makeReq("GET"), userTok), 3300).status == 403);
    CHECK(stats.get(makeReq("GET"), 3300).status == 401);

    std::filesystem::remove_all(dir);
    TEST_DONE();
}
