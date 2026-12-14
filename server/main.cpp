#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>

#include "server/common/json.h"
#include "server/net/http_server.h"

static HttpServer* g_server = nullptr;

static void onSignal(int) {
    if (g_server) g_server->stop();
}

// Every request is routed here, running on the single worker thread.
static Response route(const Request& req) {
    if (req.method == "GET" && req.path == "/ping") {
        Response r;
        r.status = 200;
        r.body = JsonWriter().boolean("ok", true).str("message", "pong").finish();
        return r;
    }
    return makeError(404, "NOT_FOUND", "Not found");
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

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, onSignal);
    signal(SIGTERM, onSignal);

    HttpServer server(port, origin, route);
    g_server = &server;
    std::cout << "AEGIS server on port " << port << ", origin " << origin
              << ", data dir " << dataDir << std::endl;
    return server.run();
}
