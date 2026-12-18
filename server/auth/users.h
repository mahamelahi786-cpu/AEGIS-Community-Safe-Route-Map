#pragma once
#include <cstring>
#include <string>
#include <unordered_map>

#include "server/common/records.h"
#include "server/storage/fixed_file.h"

// Accounts stored in users.bin. User id = slot + 1, never reused.
// The name index lives in memory and is rebuilt from the file at start.
class UserStore {
public:
    bool open(const std::string& path, std::string& err) {
        if (!file_.open(path, err)) return false;
        byName_.clear();
        for (uint32_t i = 0; i < file_.count(); i++) {
            UserRec u;
            if (!file_.read(i, u)) {
                err = path + ": cannot read a user record";
                return false;
            }
            byName_[nameOf(u)] = u.id;
        }
        return true;
    }

    uint32_t count() const { return file_.count(); }

    // Returns the user id, or 0 if the name is unknown.
    uint32_t findByName(const std::string& name) const {
        auto it = byName_.find(name);
        return it == byName_.end() ? 0 : it->second;
    }

    bool get(uint32_t id, UserRec& out) {
        if (id == 0) return false;
        return file_.read(id - 1, out);
    }

    bool update(const UserRec& u) {
        if (u.id == 0) return false;
        return file_.write(u.id - 1, u);
    }

    // Sets u.id and appends the record.
    bool add(UserRec& u) {
        u.id = file_.count() + 1;
        if (!file_.append(u)) return false;
        byName_[nameOf(u)] = u.id;
        return true;
    }

    // Removes the last user (recovery, or a failed signup).
    bool dropLast() {
        if (file_.count() == 0) return false;
        UserRec u;
        if (file_.read(file_.count() - 1, u)) byName_.erase(nameOf(u));
        return file_.dropLast();
    }

    static std::string nameOf(const UserRec& u) {
        return std::string(u.username, strnlen(u.username, sizeof u.username));
    }

    // The name field is always zero-filled first, so no garbage is saved.
    static void setName(UserRec& u, const std::string& name) {
        std::memset(u.username, 0, sizeof u.username);
        size_t n = name.size() < sizeof u.username - 1 ? name.size() : sizeof u.username - 1;
        std::memcpy(u.username, name.data(), n);
    }

private:
    FixedFile<UserRec> file_;
    std::unordered_map<std::string, uint32_t> byName_;
};
