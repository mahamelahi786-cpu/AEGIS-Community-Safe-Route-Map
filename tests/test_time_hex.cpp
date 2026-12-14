#include "check.h"
#include <vector>
#include "server/common/hex.h"
#include "server/common/timeutil.h"

int main() {
    CHECK(localHour(0, 5) == 5);
    CHECK(localHour(0, -5) == 19);
    CHECK(localHour(3600 * 23, 5) == 4);

    CHECK(isNightHour(20, 20, 6));
    CHECK(isNightHour(23, 20, 6));
    CHECK(isNightHour(3, 20, 6));
    CHECK(!isNightHour(6, 20, 6));
    CHECK(!isNightHour(12, 20, 6));
    CHECK(isNightHour(2, 1, 5));
    CHECK(!isNightHour(5, 1, 5));

    uint8_t data[4] = {0x00, 0xAB, 0xFF, 0x10};
    std::string h = toHex(data, 4);
    CHECK(h == "00abff10");
    std::vector<uint8_t> back;
    CHECK(fromHex(h, back));
    CHECK(back.size() == 4 && back[1] == 0xAB && back[2] == 0xFF);
    CHECK(!fromHex("abc", back));
    CHECK(!fromHex("zz", back));
    TEST_DONE();
}
