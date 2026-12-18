#include "check.h"
#include <cstdio>
#include <cstring>
#include <string>
#include "server/ds/bloom.h"
#include "server/storage/banned_names.h"

int main() {
    CountingBloom cb;
    for (int i = 0; i < 1000; i++) cb.add("key" + std::to_string(i));
    int missing = 0;
    for (int i = 0; i < 1000; i++)
        if (!cb.maybe("key" + std::to_string(i))) missing++;
    CHECK(missing == 0);

    int fp = 0;
    for (int i = 0; i < 10000; i++)
        if (cb.maybe("other" + std::to_string(i))) fp++;
    CHECK(fp < 300);
    std::printf("counting bloom false positives: %d of 10000\n", fp);

    CountingBloom c2;
    c2.remove(hazardKey(3, 4, 1));
    c2.add(hazardKey(3, 4, 1));
    CHECK(c2.maybe(hazardKey(3, 4, 1)));
    c2.remove(hazardKey(3, 4, 1));
    CHECK(!c2.maybe(hazardKey(3, 4, 1)));

    CountingBloom c3;
    for (int i = 0; i < 300; i++) c3.add("hot");
    for (int i = 0; i < 300; i++) c3.remove("hot");
    CHECK(c3.maybe("hot"));

    c3.noteResult(true);
    c3.noteResult(false);
    CHECK(c3.positives == 2 && c3.realDuplicates == 1 && c3.falsePositives == 1);

    BitBloom bb;
    for (int i = 0; i < 1000; i++) bb.add("name" + std::to_string(i));
    int bmiss = 0;
    for (int i = 0; i < 1000; i++)
        if (!bb.maybe("name" + std::to_string(i))) bmiss++;
    CHECK(bmiss == 0);
    int bfp = 0;
    for (int i = 0; i < 10000; i++)
        if (bb.maybe("zzz" + std::to_string(i))) bfp++;
    CHECK(bfp < 300);

    const std::string path = "/tmp/aegis_test_banned.bin";
    std::remove(path.c_str());
    std::string err;
    {
        FixedFile<BannedRec> f;
        CHECK(f.open(path, err));
        const char* names[] = {"admin", "aegis", "moderator", "root", "support"};
        for (const char* n : names) {
            BannedRec r;
            std::memset(&r, 0, sizeof r);
            std::memcpy(r.name, n, std::strlen(n));
            CHECK(f.append(r));
        }
    }
    BannedNames bn;
    CHECK(bn.open(path, err));
    CHECK(bn.count() == 5);
    CHECK(bn.isBanned("admin"));
    CHECK(bn.isBanned("support"));
    CHECK(bn.isBanned("aegis"));
    CHECK(!bn.isBanned("zara_1"));
    CHECK(!bn.isBanned("adminx"));
    CHECK(bn.found == 3);
    CHECK(bn.bloomNo >= 1);
    std::remove(path.c_str());
    TEST_DONE();
}
