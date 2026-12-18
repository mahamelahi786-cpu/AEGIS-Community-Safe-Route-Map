#include "check.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "server/storage/archive.h"

static std::vector<HazardRec> fake(int n) {
    std::vector<HazardRec> v;
    for (int i = 0; i < n; i++) {
        HazardRec h;
        std::memset(&h, 0, sizeof h);
        h.id = (uint32_t)(i + 1);
        h.reporterId = (uint32_t)(i % 5 + 1);
        h.createdAt = 1000 + i;
        h.expiresAt = 1000 + i + 172800;
        h.x = (uint8_t)(2 + (i % 4) * 5);
        h.y = (uint8_t)(2 + (i % 3) * 5);
        h.type = (uint8_t)(i % 8 + 1);
        h.severity = (uint8_t)(i % 5 + 1);
        h.status = 1;
        h.confirms = (uint16_t)(i % 3);
        v.push_back(h);
    }
    return v;
}

static bool same(const std::vector<HazardRec>& a, const std::vector<HazardRec>& b) {
    return a.size() == b.size() &&
           (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(HazardRec)) == 0);
}

int main() {
    const std::string path = "/tmp/aegis_test_archive.bin";
    std::remove(path.c_str());
    std::string err;
    SnapshotInfo info;
    std::vector<HazardRec> back;

    {
        Archive a;
        CHECK(a.open(path, err));
        CHECK(a.count() == 0 && a.lastSnapshotSeq() == 0);

        // 150 hazards: round trip, and the block is smaller than the data.
        std::vector<HazardRec> h150 = fake(150);
        CHECK(a.write(h150, 5000, 300, info, err));
        CHECK(info.block == 0 && info.items == 150 && info.origBytes == 7200 && info.lastSeq == 300);
        CHECK(info.blockBytes < info.origBytes && info.savedPercent > 0);
        std::printf("150 hazards: %u bytes -> %u bytes (%d%% saved)\n", info.origBytes,
                    info.blockBytes, info.savedPercent);
        CHECK(a.read(0, back, err) && same(back, h150));

        // 0 hazards and 1 hazard.
        CHECK(a.write(std::vector<HazardRec>(), 5100, 350, info, err));
        CHECK(info.items == 0 && info.origBytes == 0);
        CHECK(a.read(1, back, err) && back.empty());
        std::vector<HazardRec> one = fake(1);
        CHECK(a.write(one, 5200, 400, info, err));
        CHECK(a.read(2, back, err) && same(back, one));
        CHECK(!a.read(3, back, err));
    }

    // Reopen: three blocks, header count right, newest-before search.
    {
        Archive a;
        CHECK(a.open(path, err));
        CHECK(a.count() == 3 && a.lastSnapshotSeq() == 400);
        uint32_t idx = 99;
        CHECK(!a.newestAtOrBefore(299, idx));
        CHECK(a.newestAtOrBefore(300, idx) && idx == 0);
        CHECK(a.newestAtOrBefore(349, idx) && idx == 0);
        CHECK(a.newestAtOrBefore(350, idx) && idx == 1);
        CHECK(a.newestAtOrBefore(99999, idx) && idx == 2);
        SnapshotInfo m;
        CHECK(a.metaOf(0, m) && m.items == 150 && m.lastSeq == 300);

        std::ifstream in(path, std::ios::binary);
        FileHeader fh;
        in.read(reinterpret_cast<char*>(&fh), sizeof fh);
        CHECK(std::memcmp(fh.magic, "AEGS", 4) == 0 && fh.recordSize == 0 && fh.recordCount == 3);
    }

    // Cut 10 bytes (half-written last block): it is cut off, writing works again.
    {
        std::filesystem::resize_file(path, std::filesystem::file_size(path) - 10);
        Archive a;
        CHECK(a.open(path, err));
        CHECK(a.count() == 2);
        CHECK(a.write(fake(3), 6000, 450, info, err));
        CHECK(a.count() == 3);
    }

    // A damaged block in the middle: the file is cut there.
    {
        Archive a;
        CHECK(a.open(path, err));
        SnapshotInfo m;
        CHECK(a.metaOf(0, m));
        uint64_t second = 16 + m.blockBytes;
        std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
        f.seekp((std::streamoff)second);
        f.write("XXXX", 4);
    }
    {
        Archive a;
        CHECK(a.open(path, err));
        CHECK(a.count() == 1);
        std::vector<HazardRec> h150 = fake(150);
        CHECK(a.read(0, back, err) && same(back, h150));
    }

    // Wrong magic in the file header: refused, not deleted.
    {
        std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
        f.write("ZZZZ", 4);
    }
    {
        Archive a;
        CHECK(!a.open(path, err));
        CHECK(std::filesystem::exists(path));
    }

    std::remove(path.c_str());
    TEST_DONE();
}
