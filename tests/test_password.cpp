#include "check.h"
#include <cstring>
#include "server/auth/password.h"
#include "server/common/hex.h"

int main() {
    // RFC 7914 section 11: PBKDF2-HMAC-SHA256, "passwd", "salt", c = 1 (first 32 bytes).
    uint8_t out[32];
    CHECK(pbkdf2Sha256("passwd", reinterpret_cast<const uint8_t*>("salt"), 4, 1, out));
    CHECK(toHex(out, 32) == "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc");

    // Same password + same salt = same hash; different salt = different hash.
    uint8_t saltA[16], saltB[16], h1[32], h2[32], h3[32];
    CHECK(randomBytes(saltA, 16));
    CHECK(randomBytes(saltB, 16));
    CHECK(std::memcmp(saltA, saltB, 16) != 0);
    CHECK(hashPassword("secret123", saltA, h1));
    CHECK(hashPassword("secret123", saltA, h2));
    CHECK(hashPassword("secret123", saltB, h3));
    CHECK(sameBytes(h1, h2, 32));
    CHECK(!sameBytes(h1, h3, 32));

    // Different password = different hash.
    CHECK(hashPassword("secret124", saltA, h3));
    CHECK(!sameBytes(h1, h3, 32));
    TEST_DONE();
}
