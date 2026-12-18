#include "check.h"
#include <cstdint>
#include <map>
#include <random>
#include <utility>
#include "server/ds/skiplist.h"

int main() {
    SkipList s;
    int64_t t;
    uint32_t q;
    CHECK(!s.floor(100, t, q));
    CHECK(s.insert(100, 8));
    CHECK(!s.insert(100, 8));
    CHECK(s.insert(100, 16));
    CHECK(s.size() == 2);
    CHECK(!s.floor(99, t, q));
    CHECK(s.floor(100, t, q) && t == 100 && q == 16);

    std::mt19937 rng(3);
    SkipList sl;
    std::map<std::pair<int64_t, uint32_t>, int> ref;
    for (int i = 0; i < 10000; i++) {
        int64_t time = (int64_t)(rng() % 3000);
        uint32_t seq = (uint32_t)(rng() % 100000);
        bool isNew = ref.emplace(std::make_pair(time, seq), 0).second;
        CHECK(sl.insert(time, seq) == isNew);
    }
    CHECK(sl.size() == ref.size());
    for (int i = 0; i < 5000; i++) {
        int64_t query = (int64_t)(rng() % 3200) - 100;
        auto it = ref.upper_bound(std::make_pair(query, UINT32_MAX));
        bool expect = it != ref.begin();
        bool got = sl.floor(query, t, q);
        CHECK(got == expect);
        if (got && expect) {
            --it;
            CHECK(t == it->first.first && q == it->first.second);
        }
    }

    std::pair<int64_t, uint32_t> prev(-1, 0);
    int walked = 0;
    bool sorted = true, startOk = true;
    sl.forEachFrom(1000, [&](int64_t time, uint32_t seq) {
        if (walked == 0 && time < 1000) startOk = false;
        if (std::make_pair(time, seq) < prev) sorted = false;
        prev = std::make_pair(time, seq);
        walked++;
        return true;
    });
    size_t expectCount = 0;
    for (auto& kv : ref)
        if (kv.first.first >= 1000) expectCount++;
    CHECK(sorted && startOk && (size_t)walked == expectCount);
    TEST_DONE();
}
