#include "check.h"
#include <cstdio>
#include <random>
#include <vector>
#include "server/ds/huffman.h"

typedef std::vector<uint8_t> Bytes;

// Encode, decode and compare. Returns the packed size.
static size_t roundTrip(const Bytes& data, bool& ok) {
    std::vector<HuffSymbol> table;
    Bytes bits, back;
    uint8_t pad = 0;
    ok = Huffman::encode(data, table, bits, pad);
    ok = ok && pad < 8;
    ok = ok && Huffman::decode(table, bits, pad, (uint32_t)data.size(), back);
    ok = ok && back == data;
    return bits.size();
}

int main() {
    bool ok = false;

    // Empty input.
    roundTrip(Bytes(), ok);
    CHECK(ok);

    // One byte, and one byte value repeated.
    roundTrip(Bytes(1, 65), ok);
    CHECK(ok);
    roundTrip(Bytes(1000, 0), ok);
    CHECK(ok);

    // All 256 values, each once and with different counts.
    Bytes all;
    for (int i = 0; i < 256; i++) all.push_back((uint8_t)i);
    roundTrip(all, ok);
    CHECK(ok);
    Bytes skew;
    for (int i = 0; i < 256; i++)
        for (int k = 0; k <= i % 7; k++) skew.push_back((uint8_t)i);
    roundTrip(skew, ok);
    CHECK(ok);

    // Random 1 MB.
    std::mt19937 rng(11);
    Bytes big(1 << 20);
    for (auto& b : big) b = (uint8_t)rng();
    roundTrip(big, ok);
    CHECK(ok);

    // Mostly zeros compresses well.
    Bytes zeros(100000, 0);
    for (int i = 0; i < 100000; i += 50) zeros[i] = (uint8_t)(i % 9);
    size_t packed = roundTrip(zeros, ok);
    CHECK(ok);
    CHECK(packed < zeros.size() / 4);
    std::printf("zeros: %zu bytes -> %zu bytes\n", zeros.size(), packed);

    // Tie-break and left/right rule, checked by hand: "aab" has a=2, b=1.
    // b is popped first (left, 0), a second (right, 1): a a b = 1 1 0 -> 0xC0, 5 pad bits.
    {
        Bytes data = {'a', 'a', 'b'};
        std::vector<HuffSymbol> table;
        Bytes bits;
        uint8_t pad = 0;
        CHECK(Huffman::encode(data, table, bits, pad));
        CHECK(table.size() == 2 && table[0].symbol == 'a' && table[0].freq == 2);
        CHECK(bits.size() == 1 && bits[0] == 0xC0 && pad == 5);
    }

    // Equal frequencies: encoding twice gives identical output, decoder agrees.
    {
        Bytes data = {'d', 'c', 'b', 'a', 'a', 'b', 'c', 'd', 'a', 'd'};
        std::vector<HuffSymbol> t1, t2;
        Bytes b1, b2, back;
        uint8_t p1 = 0, p2 = 0;
        CHECK(Huffman::encode(data, t1, b1, p1));
        CHECK(Huffman::encode(data, t2, b2, p2));
        CHECK(b1 == b2 && p1 == p2);
        CHECK(Huffman::decode(t1, b1, p1, (uint32_t)data.size(), back) && back == data);
    }

    // Bad input is refused, not crashed on.
    {
        Bytes data = {'a', 'a', 'b', 'c', 'c', 'c'};
        std::vector<HuffSymbol> table;
        Bytes bits, back;
        uint8_t pad = 0;
        CHECK(Huffman::encode(data, table, bits, pad));
        CHECK(!Huffman::decode(table, bits, 8, 6, back));       // pad too big
        CHECK(!Huffman::decode(table, bits, pad, 7, back));     // count does not match table
        Bytes cut(bits.begin(), bits.end() - 1);
        CHECK(!Huffman::decode(table, cut, 0, 6, back));        // bits cut short
        std::vector<HuffSymbol> unsorted = table;
        std::swap(unsorted[0], unsorted[1]);
        CHECK(!Huffman::decode(unsorted, bits, pad, 6, back));  // table not sorted
        std::vector<HuffSymbol> zero = table;
        zero[0].freq = 0;
        CHECK(!Huffman::decode(zero, bits, pad, 4, back));      // zero frequency
        CHECK(Huffman::decode(std::vector<HuffSymbol>(), Bytes(), 0, 0, back));
        CHECK(!Huffman::decode(std::vector<HuffSymbol>(), Bytes(), 0, 3, back));
    }

    TEST_DONE();
}
