#include "check.h"
#include "server/net/router.h"

int main() {
    Router r;
    r.add("GET", "/hello", [](const Request&) {
        Response x;
        x.body = "hi";
        return x;
    });
    Request req;
    req.method = "GET";
    req.path = "/hello";
    CHECK(r.dispatch(req).body == "hi");
    req.method = "POST";
    CHECK(r.dispatch(req).status == 404);
    req.method = "GET";
    req.path = "/nothing";
    CHECK(r.dispatch(req).status == 404);

    std::string s;
    long long n = 0;
    CHECK(queryParam("q=main%20road&x=5&y=-3&e=", "q", s) && s == "main road");
    CHECK(queryParam("q=a+b", "q", s) && s == "a b");
    CHECK(queryParam("q=1&e=", "e", s) && s == "");
    CHECK(!queryParam("q=1", "z", s));
    CHECK(queryInt("q=main&x=5&y=-3", "x", n) && n == 5);
    CHECK(queryInt("x=5&y=-3", "y", n) && n == -3);
    CHECK(!queryInt("x=abc", "x", n));
    CHECK(!queryInt("x=", "x", n));
    CHECK(!queryInt("x=1", "y", n));
    TEST_DONE();
}
