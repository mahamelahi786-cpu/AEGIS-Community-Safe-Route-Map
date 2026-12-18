#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "server/common/records.h"
#include "server/ds/huffman.h"

// Header of every Huffman block in archive.bin (32 bytes).
struct SnapBlockHeader {
    char magic[4];         // "SNAP"
    uint16_t symbolCount;  // entries in the frequency table
    uint8_t padBits;       // unused bits at the end of the last byte
    uint8_t reserved;
    int64_t snapTime;
    uint32_t lastSeq;      // the snapshot contains every event up to this seq
    uint32_t itemCount;    // number of hazard records
    uint32_t origBytes;    // itemCount * 48
    uint32_t packedBytes;  // size of the Huffman bits
};
static_assert(sizeof(SnapBlockHeader) == 32, "SnapBlockHeader must be 32 bytes");

struct SnapshotInfo {
    uint32_t block = 0;
    int64_t snapTime = 0;
    uint32_t lastSeq = 0;
    uint32_t items = 0;
    uint32_t origBytes = 0;
    uint32_t blockBytes = 0;  // header + table + bits
    int savedPercent = 0;     // can be negative for tiny snapshots
};

// archive.bin: the 16-byte file header (recordSize 0, recordCount = number of
// blocks), then Huffman-compressed snapshots of all active hazards:
//   block header (32) + symbolCount * (symbol 1 + frequency u32 4) + Huffman bits.
class Archive {
public:
    // Opens or creates the file. Every block is checked and decoded; the file is
    // cut at the first broken block. A wrong file header is refused (never deleted).
    bool open(const std::string& path, std::string& err) {
        path_ = path;
        meta_.clear();
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::exists(path, ec)) {
            std::ofstream create(path, std::ios::binary);
            FileHeader h;
            std::memset(&h, 0, sizeof h);
            std::memcpy(h.magic, "AEGS", 4);
            h.version = 2;
            create.write(reinterpret_cast<const char*>(&h), sizeof h);
            create.flush();
            if (!create) { err = "cannot create " + path; return false; }
        }
        uint64_t size = fs::file_size(path, ec);
        if (ec || size < sizeof(FileHeader)) { err = path + ": file too small"; return false; }
        std::vector<uint8_t> hb;
        if (!readAt(0, sizeof(FileHeader), hb)) { err = "cannot read " + path; return false; }
        FileHeader fh;
        std::memcpy(&fh, hb.data(), sizeof fh);
        if (std::memcmp(fh.magic, "AEGS", 4) != 0) { err = path + ": wrong magic"; return false; }
        if (fh.version != 2) { err = path + ": unsupported version"; return false; }
        if (fh.recordSize != 0) { err = path + ": wrong record size in header"; return false; }

        uint64_t pos = sizeof(FileHeader);
        while (pos + sizeof(SnapBlockHeader) <= size) {
            std::vector<uint8_t> buf;
            if (!readAt(pos, sizeof(SnapBlockHeader), buf)) break;
            SnapBlockHeader h;
            std::memcpy(&h, buf.data(), sizeof h);
            if (std::memcmp(h.magic, "SNAP", 4) != 0 || h.symbolCount > 256 || h.padBits > 7) break;
            uint64_t len = blockLength(h);
            if (pos + len > size) break;
            if (!readAt(pos, len, buf)) break;
            std::vector<HazardRec> items;
            if (!parseBlock(buf, h, items)) break;
            meta_.push_back(Meta{pos, len, h});
            pos += len;
        }
        if (pos < size) {
            fs::resize_file(path, pos, ec);  // cut the broken or half-written tail
            if (ec) { err = path + ": cannot repair the end of the file"; return false; }
        }
        if (fh.recordCount != meta_.size() && !writeCount()) {
            err = path + ": cannot fix the block count";
            return false;
        }
        return true;
    }

    uint32_t count() const { return (uint32_t)meta_.size(); }

    uint32_t lastSnapshotSeq() const { return meta_.empty() ? 0 : meta_.back().h.lastSeq; }

    bool metaOf(uint32_t index, SnapshotInfo& out) const {
        if (index >= meta_.size()) return false;
        out = infoOf(index);
        return true;
    }

    // Writes a new block, reads it back, decodes and compares.
    // If it differs, the block is cut off again and an error is returned.
    bool write(const std::vector<HazardRec>& items, int64_t snapTime, uint32_t lastSeq,
               SnapshotInfo& info, std::string& err) {
        std::vector<uint8_t> raw(items.size() * sizeof(HazardRec));
        if (!raw.empty()) std::memcpy(raw.data(), items.data(), raw.size());
        std::vector<HuffSymbol> table;
        std::vector<uint8_t> bits;
        uint8_t pad = 0;
        if (!Huffman::encode(raw, table, bits, pad)) { err = "Huffman encode failed"; return false; }

        SnapBlockHeader h;
        std::memset(&h, 0, sizeof h);
        std::memcpy(h.magic, "SNAP", 4);
        h.symbolCount = (uint16_t)table.size();
        h.padBits = pad;
        h.snapTime = snapTime;
        h.lastSeq = lastSeq;
        h.itemCount = (uint32_t)items.size();
        h.origBytes = (uint32_t)raw.size();
        h.packedBytes = (uint32_t)bits.size();

        std::vector<uint8_t> block(sizeof h);
        std::memcpy(block.data(), &h, sizeof h);
        for (const HuffSymbol& s : table) {
            block.push_back(s.symbol);
            uint8_t f[4];
            std::memcpy(f, &s.freq, 4);
            block.insert(block.end(), f, f + 4);
        }
        block.insert(block.end(), bits.begin(), bits.end());

        namespace fs = std::filesystem;
        std::error_code ec;
        uint64_t offset = fs::file_size(path_, ec);
        if (ec) { err = "cannot read the archive size"; return false; }
        {
            std::ofstream out(path_, std::ios::binary | std::ios::app);
            out.write(reinterpret_cast<const char*>(block.data()), (std::streamsize)block.size());
            out.flush();
            if (!out) { err = "cannot write the archive"; return false; }
        }

        // Read back, decode, compare.
        std::vector<uint8_t> back;
        SnapBlockHeader h2;
        std::vector<HazardRec> items2;
        bool good = readAt(offset, block.size(), back) && parseBlock(back, h2, items2) &&
                    items2.size() == items.size() &&
                    (raw.empty() || std::memcmp(items2.data(), raw.data(), raw.size()) == 0);
        if (!good) {
            fs::resize_file(path_, offset, ec);
            err = "the block read back differently, so it was cut off";
            return false;
        }
        meta_.push_back(Meta{offset, (uint64_t)block.size(), h});
        if (!writeCount()) { err = "cannot update the block count"; return false; }
        info = infoOf((uint32_t)meta_.size() - 1);
        return true;
    }

    // Decodes block number index into hazard records.
    bool read(uint32_t index, std::vector<HazardRec>& items, std::string& err) const {
        items.clear();
        if (index >= meta_.size()) { err = "no such snapshot"; return false; }
        std::vector<uint8_t> buf;
        SnapBlockHeader h;
        if (!readAt(meta_[index].offset, meta_[index].length, buf) || !parseBlock(buf, h, items)) {
            err = "snapshot block is damaged";
            return false;
        }
        return true;
    }

    // Newest block with lastSeq <= seq (used by replay). False if there is none.
    bool newestAtOrBefore(uint32_t seq, uint32_t& index) const {
        for (size_t i = meta_.size(); i > 0; i--) {
            if (meta_[i - 1].h.lastSeq <= seq) {
                index = (uint32_t)(i - 1);
                return true;
            }
        }
        return false;
    }

private:
    struct Meta {
        uint64_t offset;
        uint64_t length;
        SnapBlockHeader h;
    };

    static uint64_t blockLength(const SnapBlockHeader& h) {
        return sizeof(SnapBlockHeader) + 5ull * h.symbolCount + h.packedBytes;
    }

    SnapshotInfo infoOf(uint32_t i) const {
        const Meta& m = meta_[i];
        SnapshotInfo s;
        s.block = i;
        s.snapTime = m.h.snapTime;
        s.lastSeq = m.h.lastSeq;
        s.items = m.h.itemCount;
        s.origBytes = m.h.origBytes;
        s.blockBytes = (uint32_t)m.length;
        s.savedPercent = m.h.origBytes == 0
            ? 0
            : (int)(((long long)m.h.origBytes - (long long)m.length) * 100 / (long long)m.h.origBytes);
        return s;
    }

    // Checks and decodes one whole block.
    static bool parseBlock(const std::vector<uint8_t>& buf, SnapBlockHeader& h,
                           std::vector<HazardRec>& items) {
        if (buf.size() < sizeof h) return false;
        std::memcpy(&h, buf.data(), sizeof h);
        if (std::memcmp(h.magic, "SNAP", 4) != 0 || h.symbolCount > 256 || h.padBits > 7) return false;
        if (buf.size() != blockLength(h)) return false;
        if ((uint64_t)h.itemCount * sizeof(HazardRec) != h.origBytes) return false;
        std::vector<HuffSymbol> table;
        size_t p = sizeof h;
        for (int i = 0; i < h.symbolCount; i++, p += 5) {
            HuffSymbol s;
            s.symbol = buf[p];
            std::memcpy(&s.freq, &buf[p + 1], 4);
            table.push_back(s);
        }
        std::vector<uint8_t> bits(buf.begin() + (long)p, buf.end());
        std::vector<uint8_t> out;
        if (!Huffman::decode(table, bits, h.padBits, h.origBytes, out)) return false;
        items.resize(h.itemCount);
        if (h.origBytes > 0) std::memcpy(items.data(), out.data(), h.origBytes);
        return true;
    }

    bool readAt(uint64_t off, uint64_t len, std::vector<uint8_t>& buf) const {
        std::ifstream in(path_, std::ios::binary);
        if (!in) return false;
        buf.assign(len, 0);
        in.seekg((std::streamoff)off);
        if (len > 0) in.read(reinterpret_cast<char*>(buf.data()), (std::streamsize)len);
        return (bool)in;
    }

    // The header keeps the number of blocks at byte 8.
    bool writeCount() {
        std::fstream f(path_, std::ios::in | std::ios::out | std::ios::binary);
        if (!f) return false;
        uint32_t c = (uint32_t)meta_.size();
        f.seekp(8);
        f.write(reinterpret_cast<const char*>(&c), 4);
        f.flush();
        return (bool)f;
    }

    std::string path_;
    std::vector<Meta> meta_;
};
