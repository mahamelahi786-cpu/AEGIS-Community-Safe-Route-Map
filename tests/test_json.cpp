#include "check.h"
#include "server/common/json.h"

int main() {
    FlatJson j;
    CHECK(j.parse("{\"username\":\"zara\",\"x\":12,\"neg\":-5,\"ok\":true}"));
    std::string s;
    long long n = 0;
    bool b = false;
    CHECK(j.getString("username", s) && s == "zara");
    CHECK(j.getInt("x", n) && n == 12);
    CHECK(j.getInt("neg", n) && n == -5);
    CHECK(j.getBool("ok", b) && b);
    CHECK(!j.getInt("username", n));
    CHECK(!j.getString("x", s));
    CHECK(!j.has("missing"));

    FlatJson e;
    CHECK(e.parse("{}"));
    CHECK(e.parse("  { \"a\" : \"b\" }  "));

    FlatJson bad;
    CHECK(!bad.parse(""));
    CHECK(!bad.parse("{"));
    CHECK(!bad.parse("[1]"));
    CHECK(!bad.parse("{\"a\":{\"b\":1}}"));
    CHECK(!bad.parse("{\"a\":[1]}"));
    CHECK(!bad.parse("{\"a\":1,}"));
    CHECK(!bad.parse("{\"a\":1,\"a\":2}"));
    CHECK(!bad.parse("{\"a\":1.5}"));
    CHECK(!bad.parse("{\"a\":1} extra"));

    FlatJson u;
    CHECK(u.parse("{\"a\":\"x\\u0041\\n\"}"));
    CHECK(u.getString("a", s) && s == "xA\n");

    CHECK(jsonEscape("a\"b\\c\n") == "a\\\"b\\\\c\\n");
    CHECK(JsonWriter().str("a", "x").num("n", 5).boolean("t", true).finish()
          == "{\"a\":\"x\",\"n\":5,\"t\":true}");
    CHECK(errorJson("RATE_LIMIT", "slow down")
          == "{\"ok\":false,\"code\":\"RATE_LIMIT\",\"error\":\"slow down\"}");
    TEST_DONE();
}
