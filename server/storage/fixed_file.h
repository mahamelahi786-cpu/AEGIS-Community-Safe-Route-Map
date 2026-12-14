#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "server/common/records.h"

// A binary file made of fixed-size records after a 16-byte header.
// Record n starts at byte 16 + n * sizeof(Rec), so reading it is one seek.
// If keepCountInHeader is false (events.log), the header count stays 0
// and the count is worked out from the file size.
template <typename Rec>
class FixedFile {
public:
    explicit FixedFile(bool keepCountInHeader = true)
        : keepCount_(keepCountInHeader), count_(0), extra_(0) {}

    // Opens the file, or creates it with a header if it does not exist.
    // Returns false and fills err if the header is wrong.
    bool open(const std::string& path, std::string& err, uint32_t extra = 0) {
        path_ = path;
        namespace fs = std::filesystem;
        std::error_code ec;

        if (!fs::exists(path, ec)) {
            std::ofstream create(path, std::ios::binary);
            if (!create) { err = "cannot create " + path; return false; }
            FileHeader h = makeHeader(0, extra);
            create.write(reinterpret_cast<const char*>(&h), sizeof h);
            create.flush();
            if (!create) { err = "cannot write header of " + path; return false; }
        }

        uint64_t size = fs::file_size(path, ec);
        if (ec || size < sizeof(FileHeader)) {
            err = path + ": file is too small to have a header";
            return false;
        }

        FileHeader h;
        {
            std::ifstream in(path, std::ios::binary);
            in.read(reinterpret_cast<char*>(&h), sizeof h);
            if (!in) { err = "cannot read header of " + path; return false; }
        }
        if (std::memcmp(h.magic, "AEGS", 4) != 0) {
            err = path + ": wrong magic (not an AEGIS file)";
            return false;
        }
        if (h.version != 2) {
            err = path + ": unsupported version";
            return false;
        }
        if (h.recordSize != sizeof(Rec)) {
            err = path + ": wrong record size in header";
            return false;
        }
        extra_ = h.extra;

        // A crash can leave a half-written last record: cut it off.
        uint64_t dataBytes = size - sizeof(FileHeader);
        uint64_t whole = dataBytes / sizeof(Rec);
        if (dataBytes % sizeof(Rec) != 0) {
            fs::resize_file(path, sizeof(FileHeader) + whole * sizeof(Rec), ec);
            if (ec) { err = path + ": cannot repair the end of the file"; return false; }
        }
        count_ = (uint32_t)whole;

        f_.close();
        f_.clear();
        f_.open(path, std::ios::in | std::ios::out | std::ios::binary);
        if (!f_) { err = "cannot open " + path; return false; }

        if (keepCount_ && h.recordCount != count_) writeHeader();
        return true;
    }

    uint32_t count() const { return count_; }
    uint32_t extra() const { return extra_; }

    // Reads record number index (0-based).
    bool read(uint32_t index, Rec& out) {
        if (index >= count_) return false;
        f_.clear();
        f_.seekg(offsetOf(index));
        f_.read(reinterpret_cast<char*>(&out), sizeof(Rec));
        return (bool)f_;
    }

    // Overwrites an existing record.
    bool write(uint32_t index, const Rec& rec) {
        if (index >= count_) return false;
        f_.clear();
        f_.seekp(offsetOf(index));
        f_.write(reinterpret_cast<const char*>(&rec), sizeof(Rec));
        f_.flush();
        return (bool)f_;
    }

    // Adds a record at the end, updates the header count, flushes.
    bool append(const Rec& rec) {
        f_.clear();
        f_.seekp(offsetOf(count_));
        f_.write(reinterpret_cast<const char*>(&rec), sizeof(Rec));
        f_.flush();
        if (!f_) return false;
        count_++;
        if (keepCount_) return writeHeader();
        return true;
    }

    // Removes the last record (used by crash recovery).
    bool dropLast() {
        if (count_ == 0) return false;
        count_--;
        std::error_code ec;
        f_.flush();
        std::filesystem::resize_file(path_, offsetOf(count_), ec);
        if (ec) return false;
        if (keepCount_) return writeHeader();
        return true;
    }

private:
    static uint64_t offsetOf(uint32_t index) {
        return sizeof(FileHeader) + (uint64_t)index * sizeof(Rec);
    }

    FileHeader makeHeader(uint32_t count, uint32_t extra) const {
        FileHeader h;
        std::memset(&h, 0, sizeof h);
        std::memcpy(h.magic, "AEGS", 4);
        h.version = 2;
        h.recordSize = (uint16_t)sizeof(Rec);
        h.recordCount = keepCount_ ? count : 0;
        h.extra = extra;
        return h;
    }

    bool writeHeader() {
        FileHeader h = makeHeader(count_, extra_);
        f_.clear();
        f_.seekp(0);
        f_.write(reinterpret_cast<const char*>(&h), sizeof h);
        f_.flush();
        return (bool)f_;
    }

    std::string path_;
    std::fstream f_;
    bool keepCount_;
    uint32_t count_;
    uint32_t extra_;
};
