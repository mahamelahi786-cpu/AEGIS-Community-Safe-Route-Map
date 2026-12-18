#pragma once
#include <cstring>
#include <string>

#include "server/common/records.h"
#include "server/ds/bloom.h"
#include "server/storage/fixed_file.h"

// Banned or reserved usernames. banned.bin is sorted A to Z.
// The Bloom filter answers "definitely allowed" without touching the disk;
// on "maybe" we binary-search the file on disk.
class BannedNames {
public:
    BannedNames() : bloomNo(0), diskLookups(0), found(0) {}

    bool open(const std::string& path, std::string& err) {
        if (!file_.open(path, err)) return false;
        for (uint32_t i = 0; i < file_.count(); i++) {
            BannedRec r;
            if (!file_.read(i, r)) {
                err = path + ": cannot read a banned name";
                return false;
            }
            bloom_.add(nameOf(r));
        }
        return true;
    }

    uint32_t count() const { return file_.count(); }

    // name must already be lower-case.
    bool isBanned(const std::string& name) {
        if (!bloom_.maybe(name)) {
            bloomNo++;
            return false;
        }
        diskLookups++;
        long long lo = 0, hi = (long long)file_.count() - 1;
        while (lo <= hi) {
            long long mid = (lo + hi) / 2;
            BannedRec r;
            if (!file_.read((uint32_t)mid, r)) return false;
            int c = name.compare(nameOf(r));
            if (c == 0) {
                found++;
                return true;
            }
            if (c < 0) hi = mid - 1;
            else lo = mid + 1;
        }
        return false;
    }

    uint64_t bloomNo, diskLookups, found;

private:
    static std::string nameOf(const BannedRec& r) {
        return std::string(r.name, strnlen(r.name, sizeof r.name));
    }
    FixedFile<BannedRec> file_;
    BitBloom bloom_;
};
