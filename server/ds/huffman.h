#pragma once
#include <cstdint>
#include <queue>
#include <string>
#include <utility>
#include <vector>

// One entry of the frequency table stored with every compressed block.
struct HuffSymbol {
    uint8_t symbol;
    uint32_t freq;
};

// Huffman coding over bytes.
//
// The tree is built from the frequency table only, so the encoder and the
// decoder always build the identical tree. Rules:
//  - nodes are ordered by (frequency, smallest byte value under the node)
//  - the first node popped becomes the LEFT child (bit 0), the second the RIGHT (bit 1)
//  - one distinct byte: its code is "0" and the decoder repeats it origBytes times
//  - decoding stops after exactly origBytes bytes; padBits (0..7) are unused bits
//    at the end of the last byte
class Huffman {
public:
    // data -> table (sorted by byte value), packed bits, padBits.
    static bool encode(const std::vector<uint8_t>& data, std::vector<HuffSymbol>& table,
                       std::vector<uint8_t>& bits, uint8_t& padBits) {
        table.clear();
        bits.clear();
        padBits = 0;
        if (data.empty()) return true;
        if (data.size() > 0xFFFFFFFFu) return false;

        uint32_t freq[256] = {0};
        for (uint8_t b : data) freq[b]++;
        for (int s = 0; s < 256; s++)
            if (freq[s] > 0) table.push_back(HuffSymbol{(uint8_t)s, freq[s]});

        std::vector<Node> nodes;
        int root = 0;
        if (!buildTree(table, nodes, root)) return false;
        std::string codes[256];
        makeCodes(nodes, root, codes);

        uint8_t cur = 0;
        int used = 0;
        for (uint8_t b : data) {
            const std::string& c = codes[b];
            for (char ch : c) {
                cur = (uint8_t)((cur << 1) | (ch == '1' ? 1 : 0));
                if (++used == 8) {
                    bits.push_back(cur);
                    cur = 0;
                    used = 0;
                }
            }
        }
        if (used > 0) {
            padBits = (uint8_t)(8 - used);
            bits.push_back((uint8_t)(cur << padBits));
        }
        return true;
    }

    // Returns false if the table or the bits are not valid.
    static bool decode(const std::vector<HuffSymbol>& table, const std::vector<uint8_t>& bits,
                       uint8_t padBits, uint32_t origBytes, std::vector<uint8_t>& out) {
        out.clear();
        if (padBits > 7) return false;
        if (bits.empty() && padBits != 0) return false;
        if (table.empty()) return origBytes == 0 && bits.empty();

        uint64_t sum = 0;
        for (const HuffSymbol& h : table) sum += h.freq;
        if (sum != origBytes) return false;

        std::vector<Node> nodes;
        int root = 0;
        if (!buildTree(table, nodes, root)) return false;
        uint64_t totalBits = (uint64_t)bits.size() * 8 - padBits;

        if (table.size() == 1) {
            if (totalBits < origBytes) return false;
            out.assign(origBytes, table[0].symbol);
            return true;
        }

        int node = root;
        for (uint64_t i = 0; i < totalBits && out.size() < origBytes; i++) {
            int bit = (bits[i / 8] >> (7 - (i % 8))) & 1;
            node = bit ? nodes[node].right : nodes[node].left;
            if (nodes[node].left < 0) {  // leaf
                out.push_back((uint8_t)nodes[node].symbol);
                node = root;
            }
        }
        return out.size() == origBytes;
    }

private:
    struct Node {
        uint64_t freq;
        int minByte;  // smallest byte value in this subtree
        int left, right;
        int symbol;  // only for leaves
    };

    static bool buildTree(const std::vector<HuffSymbol>& table, std::vector<Node>& nodes, int& root) {
        nodes.clear();
        for (size_t i = 0; i < table.size(); i++) {
            if (table[i].freq == 0) return false;
            if (i > 0 && table[i].symbol <= table[i - 1].symbol) return false;  // must be sorted
            nodes.push_back(Node{table[i].freq, table[i].symbol, -1, -1, table[i].symbol});
        }
        if (nodes.empty()) return false;

        // Min-heap by (frequency, smallest byte): popped first = smaller.
        auto cmp = [&nodes](int a, int b) {
            if (nodes[a].freq != nodes[b].freq) return nodes[a].freq > nodes[b].freq;
            return nodes[a].minByte > nodes[b].minByte;
        };
        std::priority_queue<int, std::vector<int>, decltype(cmp)> pq(cmp);
        for (size_t i = 0; i < nodes.size(); i++) pq.push((int)i);

        while (pq.size() > 1) {
            int a = pq.top(); pq.pop();  // first popped = left (0)
            int b = pq.top(); pq.pop();  // second popped = right (1)
            Node parent;
            parent.freq = nodes[a].freq + nodes[b].freq;
            parent.minByte = nodes[a].minByte < nodes[b].minByte ? nodes[a].minByte : nodes[b].minByte;
            parent.left = a;
            parent.right = b;
            parent.symbol = -1;
            nodes.push_back(parent);
            pq.push((int)nodes.size() - 1);
        }
        root = pq.top();
        return true;
    }

    static void makeCodes(const std::vector<Node>& nodes, int root, std::string codes[256]) {
        if (nodes[root].left < 0) {  // one distinct byte
            codes[nodes[root].symbol] = "0";
            return;
        }
        std::vector<std::pair<int, std::string> > stack;
        stack.push_back(std::make_pair(root, std::string()));
        while (!stack.empty()) {
            std::pair<int, std::string> cur = stack.back();
            stack.pop_back();
            const Node& n = nodes[cur.first];
            if (n.left < 0) {
                codes[n.symbol] = cur.second;
            } else {
                stack.push_back(std::make_pair(n.right, cur.second + "1"));
                stack.push_back(std::make_pair(n.left, cur.second + "0"));
            }
        }
    }
};
