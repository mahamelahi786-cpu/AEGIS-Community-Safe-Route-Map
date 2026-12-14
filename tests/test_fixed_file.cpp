#include "check.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "server/storage/fixed_file.h"

int main() {
    const std::string path = "/tmp/aegis_test_users.bin";
    std::remove(path.c_str());
    std::string err;

    // Create a new file, append 3 records.
    {
        FixedFile<HazardRec> f;
        CHECK(f.open(path, err));
        CHECK(f.count() == 0);
        for (uint32_t i = 1; i <= 3; i++) {
            HazardRec h;
            std::memset(&h, 0, sizeof h);
            h.id = i;
            h.x = (uint8_t)(i * 2);
            CHECK(f.append(h));
        }
        CHECK(f.count() == 3);
        HazardRec none;
        CHECK(!f.read(3, none));
    }

    // Reopen: data and count are still there, header count is right.
    {
        FixedFile<HazardRec> f;
        CHECK(f.open(path, err));
        CHECK(f.count() == 3);
        HazardRec h;
        CHECK(f.read(1, h));
        CHECK(h.id == 2 && h.x == 4);
        h.x = 99;
        CHECK(f.write(1, h));
        HazardRec back;
        CHECK(f.read(1, back));
        CHECK(back.x == 99);
        CHECK(std::filesystem::file_size(path) == 16 + 3 * 48);
    }

    // Cut 10 bytes (a half-written record): open repairs the file.
    {
        std::filesystem::resize_file(path, 16 + 3 * 48 - 10);
        FixedFile<HazardRec> f;
        CHECK(f.open(path, err));
        CHECK(f.count() == 2);
        CHECK(std::filesystem::file_size(path) == 16 + 2 * 48);
        CHECK(f.dropLast());
        CHECK(f.count() == 1);
    }

    // Wrong record size: refuse to open.
    {
        FixedFile<UserRec> f;
        CHECK(!f.open(path, err));
        CHECK(!err.empty());
    }

    // Wrong magic: refuse to open.
    {
        std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
        f.write("XXXX", 4);
    }
    {
        FixedFile<HazardRec> f;
        CHECK(!f.open(path, err));
    }

    // Event-log style: header count stays 0.
    {
        const std::string p2 = "/tmp/aegis_test_events.log";
        std::remove(p2.c_str());
        FixedFile<EventRec> f(false);
        CHECK(f.open(p2, err));
        EventRec e;
        std::memset(&e, 0, sizeof e);
        e.seq = 1;
        CHECK(f.append(e));
        e.seq = 2;
        CHECK(f.append(e));
        FixedFile<EventRec> g(false);
        CHECK(g.open(p2, err));
        CHECK(g.count() == 2);
        std::ifstream in(p2, std::ios::binary);
        FileHeader h;
        in.read(reinterpret_cast<char*>(&h), sizeof h);
        CHECK(h.recordCount == 0);
        std::remove(p2.c_str());
    }

    std::remove(path.c_str());
    TEST_DONE();
}
