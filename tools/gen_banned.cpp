// Builds banned.bin (sorted, lower-case) from a text file with one name per line.
// Usage: gen_banned --out data [--list tools/banned_names.txt]
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "server/storage/fixed_file.h"

int main(int argc, char** argv) {
    std::string out = "data", list = "tools/banned_names.txt";
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--out" && i + 1 < argc) out = argv[++i];
        else if (a == "--list" && i + 1 < argc) list = argv[++i];
    }
    std::ifstream in(list);
    if (!in) {
        std::cerr << "Cannot read " << list << std::endl;
        return 1;
    }
    std::vector<std::string> names;
    std::string line;
    while (std::getline(in, line)) {
        std::string s;
        for (char c : line)
            if (!isspace((unsigned char)c)) s += (char)tolower((unsigned char)c);
        if (!s.empty() && s.size() < sizeof(BannedRec)) names.push_back(s);
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());

    std::filesystem::create_directories(out);
    std::string path = out + "/banned.bin";
    std::filesystem::remove(path);
    FixedFile<BannedRec> f;
    std::string err;
    if (!f.open(path, err)) {
        std::cerr << err << std::endl;
        return 1;
    }
    for (const std::string& n : names) {
        BannedRec r;
        std::memset(&r, 0, sizeof r);
        std::memcpy(r.name, n.data(), n.size());
        if (!f.append(r)) {
            std::cerr << "write failed" << std::endl;
            return 1;
        }
    }
    std::cout << "Wrote " << names.size() << " names to " << path << std::endl;
    return 0;
}
