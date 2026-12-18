#pragma once
#include <functional>
#include <map>
#include <string>

#include "server/common/hex.h"
#include "server/net/http_server.h"

// Maps "METHOD /path" to a handler function.
class Router {
public:
    typedef std::function<Response(const Request&)> Handler;

    void add(const std::string& method, const std::string& path, Handler h) {
        routes_[method + " " + path] = h;
    }

    Response dispatch(const Request& req) const {
        auto it = routes_.find(req.method + " " + req.path);
        if (it == routes_.end()) return makeError(404, "NOT_FOUND", "Not found");
        return it->second(req);
    }

private:
    std::map<std::string, Handler> routes_;
};

// Decodes %XX and '+' in a query string part.
inline std::string urlDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size() + 0 && hexValue(s[i + 1]) >= 0 &&
                   hexValue(s[i + 2]) >= 0) {
            out += (char)(hexValue(s[i + 1]) * 16 + hexValue(s[i + 2]));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

// Finds key in "a=1&b=two". Returns false if the key is missing.
inline bool queryParam(const std::string& query, const std::string& key, std::string& out) {
    size_t pos = 0;
    while (pos <= query.size()) {
        size_t amp = query.find('&', pos);
        if (amp == std::string::npos) amp = query.size();
        std::string part = query.substr(pos, amp - pos);
        size_t eq = part.find('=');
        std::string k = urlDecode(eq == std::string::npos ? part : part.substr(0, eq));
        if (k == key) {
            out = eq == std::string::npos ? "" : urlDecode(part.substr(eq + 1));
            return true;
        }
        pos = amp + 1;
    }
    return false;
}

// Reads an integer query value. Returns false if missing or not a number.
inline bool queryInt(const std::string& query, const std::string& key, long long& out) {
    std::string s;
    if (!queryParam(query, key, s) || s.empty()) return false;
    size_t i = 0;
    if (s[0] == '-') i = 1;
    if (i >= s.size() || s.size() - i > 18) return false;
    for (size_t k = i; k < s.size(); k++)
        if (s[k] < '0' || s[k] > '9') return false;
    out = strtoll(s.c_str(), nullptr, 10);
    return true;
}
