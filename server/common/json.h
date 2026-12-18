#pragma once
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

// Every string must pass through this before going into JSON output.
inline std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += (char)c;
                }
        }
    }
    return out;
}

// Builds a flat JSON object: JsonWriter().str("a","x").num("n",5).finish()
class JsonWriter {
public:
    JsonWriter& str(const std::string& k, const std::string& v) {
        key(k);
        body_ += "\"" + jsonEscape(v) + "\"";
        return *this;
    }
    JsonWriter& num(const std::string& k, long long v) {
        key(k);
        body_ += std::to_string(v);
        return *this;
    }
    JsonWriter& boolean(const std::string& k, bool v) {
        key(k);
        body_ += v ? "true" : "false";
        return *this;
    }
    // Insert already-built JSON (an array or object) as is.
    JsonWriter& raw(const std::string& k, const std::string& json) {
        key(k);
        body_ += json;
        return *this;
    }
    std::string finish() const { return "{" + body_ + "}"; }

private:
    void key(const std::string& k) {
        if (!first_) body_ += ",";
        first_ = false;
        body_ += "\"" + jsonEscape(k) + "\":";
    }
    std::string body_;
    bool first_ = true;
};

inline std::string okJson() {
    return JsonWriter().boolean("ok", true).finish();
}

inline std::string errorJson(const std::string& code, const std::string& msg) {
    return JsonWriter().boolean("ok", false).str("code", code).str("error", msg).finish();
}

// Reads flat JSON only: {"name":"text","n":5,"flag":true}.
// Nested objects, arrays, decimals and duplicate keys are rejected.
class FlatJson {
public:
    bool parse(const std::string& s) {
        vals_.clear();
        size_t i = 0;
        skipWs(s, i);
        if (i >= s.size() || s[i] != '{') return false;
        i++;
        skipWs(s, i);
        if (i < s.size() && s[i] == '}') {
            i++;
            skipWs(s, i);
            return i == s.size();
        }
        while (true) {
            skipWs(s, i);
            std::string key;
            if (!readString(s, i, key)) return false;
            skipWs(s, i);
            if (i >= s.size() || s[i] != ':') return false;
            i++;
            skipWs(s, i);
            Value v;
            if (i < s.size() && s[i] == '"') {
                v.isString = true;
                if (!readString(s, i, v.text)) return false;
            } else {
                size_t st = i;
                while (i < s.size() && s[i] != ',' && s[i] != '}' &&
                       !isspace((unsigned char)s[i]))
                    i++;
                v.text = s.substr(st, i - st);
                if (!validLiteral(v.text)) return false;
            }
            if (vals_.count(key)) return false;
            vals_[key] = v;
            skipWs(s, i);
            if (i >= s.size()) return false;
            if (s[i] == ',') { i++; continue; }
            if (s[i] == '}') { i++; break; }
            return false;
        }
        skipWs(s, i);
        return i == s.size();
    }

    bool has(const std::string& k) const { return vals_.count(k) > 0; }

    // All keys of the parsed object.
    std::vector<std::string> keys() const {
        std::vector<std::string> out;
        for (auto& kv : vals_) out.push_back(kv.first);
        return out;
    }

    bool getString(const std::string& k, std::string& out) const {
        auto it = vals_.find(k);
        if (it == vals_.end() || !it->second.isString) return false;
        out = it->second.text;
        return true;
    }

    bool getInt(const std::string& k, long long& out) const {
        auto it = vals_.find(k);
        if (it == vals_.end() || it->second.isString) return false;
        if (!isInteger(it->second.text)) return false;
        out = strtoll(it->second.text.c_str(), nullptr, 10);
        return true;
    }

    bool getBool(const std::string& k, bool& out) const {
        auto it = vals_.find(k);
        if (it == vals_.end() || it->second.isString) return false;
        if (it->second.text == "true") { out = true; return true; }
        if (it->second.text == "false") { out = false; return true; }
        return false;
    }

private:
    struct Value {
        bool isString = false;
        std::string text;
    };

    static void skipWs(const std::string& s, size_t& i) {
        while (i < s.size() && isspace((unsigned char)s[i])) i++;
    }

    static bool isInteger(const std::string& t) {
        size_t i = 0;
        if (i < t.size() && t[i] == '-') i++;
        if (i >= t.size()) return false;
        if (t.size() - i > 18) return false;
        for (; i < t.size(); i++)
            if (t[i] < '0' || t[i] > '9') return false;
        return true;
    }

    static bool validLiteral(const std::string& t) {
        if (t == "true" || t == "false" || t == "null") return true;
        return isInteger(t);
    }

    static void appendUtf8(std::string& out, unsigned code) {
        if (code < 0x80) {
            out += (char)code;
        } else if (code < 0x800) {
            out += (char)(0xC0 | (code >> 6));
            out += (char)(0x80 | (code & 0x3F));
        } else {
            out += (char)(0xE0 | (code >> 12));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
    }

    // Reads a quoted string starting at s[i], handling escape sequences.
    static bool readString(const std::string& s, size_t& i, std::string& out) {
        if (i >= s.size() || s[i] != '"') return false;
        i++;
        out.clear();
        while (i < s.size()) {
            unsigned char c = s[i++];
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c != '\\') { out += (char)c; continue; }
            if (i >= s.size()) return false;
            char e = s[i++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    if (i + 4 > s.size()) return false;
                    unsigned code = 0;
                    for (int k = 0; k < 4; k++) {
                        char h = s[i++];
                        int v;
                        if (h >= '0' && h <= '9') v = h - '0';
                        else if (h >= 'a' && h <= 'f') v = h - 'a' + 10;
                        else if (h >= 'A' && h <= 'F') v = h - 'A' + 10;
                        else return false;
                        code = code * 16 + v;
                    }
                    appendUtf8(out, code);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    std::map<std::string, Value> vals_;
};
