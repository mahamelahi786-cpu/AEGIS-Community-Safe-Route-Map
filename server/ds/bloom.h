#pragma once
#include <cstdint>
#include <string>
#include <vector>

// FNV-1a, 64 bit.
inline uint64_t fnv1a64(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

// Key for a hazard in a cell: three bytes x, y, type.
inline std::string hazardKey(int x, int y, int type) {
    std::string k(3, '\0');
    k[0] = (char)x;
    k[1] = (char)y;
    k[2] = (char)type;
    return k;
}

// Double hashing: index_i = (a + i * b) mod m, with a and b from one FNV hash.
inline void bloomIndexes(const std::string& key, int k, uint32_t m, uint32_t* out) {
    uint64_t h = fnv1a64(key);
    uint64_t a = (uint32_t)h;
    uint64_t b = ((uint32_t)(h >> 32)) | 1;
    for (int i = 0; i < k; i++) out[i] = (uint32_t)((a + (uint64_t)i * b) % m);
}

// Counting Bloom filter for duplicate hazard reports.
// 16,384 one-byte counters, k = 3. A counter at 255 stays at 255 forever
// (so it can never give a false "not there"); counters never go below 0.
// "maybe" must always be verified against the real data.
class CountingBloom {
public:
    static const uint32_t M = 16384;
    static const int K = 3;

    CountingBloom() : positives(0), realDuplicates(0), falsePositives(0), c_(M, 0) {}

    void add(const std::string& key) {
        uint32_t idx[K];
        bloomIndexes(key, K, M, idx);
        for (int i = 0; i < K; i++)
            if (c_[idx[i]] < 255) c_[idx[i]]++;
    }

    void remove(const std::string& key) {
        uint32_t idx[K];
        bloomIndexes(key, K, M, idx);
        for (int i = 0; i < K; i++)
            if (c_[idx[i]] > 0 && c_[idx[i]] < 255) c_[idx[i]]--;
    }

    bool maybe(const std::string& key) const {
        uint32_t idx[K];
        bloomIndexes(key, K, M, idx);
        for (int i = 0; i < K; i++)
            if (c_[idx[i]] == 0) return false;
        return true;
    }

    void clear() { c_.assign(M, 0); }

    // After a "maybe", record whether the grid confirmed a real duplicate.
    void noteResult(bool realDuplicate) {
        positives++;
        if (realDuplicate) realDuplicates++;
        else falsePositives++;
    }

    uint64_t positives, realDuplicates, falsePositives;

private:
    std::vector<uint8_t> c_;
};

// Plain Bloom filter for banned usernames: 16,384 bits, k = 4.
class BitBloom {
public:
    static const uint32_t M = 16384;
    static const int K = 4;

    BitBloom() : bits_(M / 8, 0) {}

    void add(const std::string& key) {
        uint32_t idx[K];
        bloomIndexes(key, K, M, idx);
        for (int i = 0; i < K; i++) bits_[idx[i] / 8] |= (uint8_t)(1u << (idx[i] % 8));
    }

    bool maybe(const std::string& key) const {
        uint32_t idx[K];
        bloomIndexes(key, K, M, idx);
        for (int i = 0; i < K; i++)
            if (!(bits_[idx[i] / 8] & (1u << (idx[i] % 8)))) return false;
        return true;
    }

private:
    std::vector<uint8_t> bits_;
};
