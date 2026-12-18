#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include "server/admin/config.h"
#include "server/admin/settings.h"
#include "server/auth/auth.h"
#include "server/common/json.h"
#include "server/common/timeutil.h"
#include "server/net/http_server.h"
#include "server/net/router.h"
#include "server/storage/event_log.h"

static HttpServer* g_server = nullptr;

static void onSignal(int) {
    if (g_server) g_server->stop();
}

int main(int argc, char** argv) {
    int port = 8080;
    std::string origin = "http://localhost:5500";
    std::string dataDir = "data";

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--port" && i + 1 < argc) port = atoi(argv[++i]);
        else if (a == "--origin" && i + 1 < argc) origin = argv[++i];
        else if (a == "--data-dir" && i + 1 < argc) dataDir = argv[++i];
    }

    std::error_code ec;
    std::filesystem::create_directories(dataDir, ec);
    if (ec) {
        std::cerr << "Cannot create data directory " << dataDir << std::endl;
        return 1;
    }

    // Open every file. A wrong header stops the server (data is never deleted).
    std::string err;
    EventLog eventLog;
    UserStore users;
    SessionStore sessions;
    Settings settings;
    ConfigFile configFile(dataDir + "/config.bin");
    if (!eventLog.open(dataDir + "/events.log", err) ||
        !users.open(dataDir + "/users.bin", err) ||
        !sessions.open(dataDir + "/sessions.bin", err, nowSeconds()) ||
        !configFile.load(settings, err)) {
        std::cerr << "Startup error: " << err << std::endl;
        return 1;
    }

    Auth auth(users, sessions, eventLog, settings);
    AdminConfig adminConfig(auth, configFile, settings, eventLog);

    const char* adminUser = getenv("AEGIS_ADMIN_USER");
    const char* adminPass = getenv("AEGIS_ADMIN_PASS");
    if (adminUser && adminPass) {
        if (!auth.ensureAdmin(adminUser, adminPass, nowSeconds(), err))
            std::cerr << "Admin account problem: " << err << std::endl;
    } else {
        std::cout << "Note: AEGIS_ADMIN_USER / AEGIS_ADMIN_PASS not set, no admin account" << std::endl;
    }

    Router router;
    router.add("GET", "/ping", [](const Request&) {
        Response r;
        r.body = JsonWriter().boolean("ok", true).str("message", "pong").finish();
        return r;
    });
    router.add("POST", "/signup", [&](const Request& r) { return auth.signup(r, nowSeconds()); });
    router.add("POST", "/login", [&](const Request& r) { return auth.login(r, nowSeconds()); });
    router.add("POST", "/logout", [&](const Request& r) { return auth.logout(r); });
    router.add("GET", "/me", [&](const Request& r) { return auth.me(r, nowSeconds()); });
    router.add("GET", "/admin/config", [&](const Request& r) { return adminConfig.get(r, nowSeconds()); });
    router.add("PUT", "/admin/config", [&](const Request& r) { return adminConfig.put(r, nowSeconds()); });
    // Partner B adds the hazard, map and route handlers here.
    // Partner B: set adminConfig.onChanged to recompute risks after a settings change.

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, onSignal);
    signal(SIGTERM, onSignal);

    HttpServer server(port, origin, [&router](const Request& r) { return router.dispatch(r); });
    g_server = &server;
    std::cout << "AEGIS server on port " << port << ", origin " << origin
              << ", data dir " << dataDir << std::endl;
    return server.run();
}
