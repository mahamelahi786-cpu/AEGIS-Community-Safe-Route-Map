#include "check.h"
#include <random>
#include <string>
#include <unordered_map>
#include "server/ds/hash_table.h"

int main() {
    HashTable<int, int> t;
    CHECK(t.size() == 0);
    CHECK(t.find(5) == nullptr);
    CHECK(!t.erase(5));
    CHECK(t.put(5, 50));
    CHECK(!t.put(5, 51));
    CHECK(t.size() == 1 && *t.find(5) == 51);
    CHECK(t.erase(5));
    CHECK(t.size() == 0);

    // 100,000 random operations compared with std::unordered_map.
    std::mt19937 rng(7);
    std::unordered_map<int, int> ref;
    HashTable<int, int> h;
    size_t startBuckets = h.bucketCount();
    for (int i = 0; i < 100000; i++) {
        int key = (int)(rng() % 6000);
        int op = (int)(rng() % 3);
        if (op == 0) {
            int v = (int)rng();
            bool isNew = ref.find(key) == ref.end();
            ref[key] = v;
            CHECK(h.put(key, v) == isNew);
        } else if (op == 1) {
            bool had = ref.erase(key) > 0;
            CHECK(h.erase(key) == had);
        } else {
            auto it = ref.find(key);
            int* p = h.find(key);
            CHECK((p != nullptr) == (it != ref.end()));
            if (p && it != ref.end()) CHECK(*p == it->second);
        }
        CHECK(h.size() == ref.size());
    }
    CHECK(h.bucketCount() > startBuckets);

    size_t seen = 0;
    h.forEach([&](const int& k, int& v) {
        auto it = ref.find(k);
        CHECK(it != ref.end() && it->second == v);
        seen++;
    });
    CHECK(seen == ref.size());

    HashTable<std::string, int> s;
    for (int i = 0; i < 1000; i++) s.put("user" + std::to_string(i), i);
    CHECK(s.size() == 1000 && *s.find("user777") == 777);
    s.clear();
    CHECK(s.size() == 0 && s.find("user1") == nullptr);
    s.put("a", 1);
    CHECK(*s.find("a") == 1);
    TEST_DONE();
}
