#include "util/NumberParse.h"

#include <algorithm>
#include <cctype>
#include <limits>

namespace NumberParse {

namespace {

constexpr uint64_t MAX = std::numeric_limits<uint64_t>::max();

uint64_t satMul(uint64_t a, uint64_t b) {
    if (a != 0 && b > MAX / a) return MAX;
    return a * b;
}

uint64_t satAdd(uint64_t a, uint64_t b) {
    return (b > MAX - a) ? MAX : a + b;
}

std::string clean(const std::string& text) {
    std::string s;
    for (unsigned char c : text) {
        if (std::isspace(c) || c == '"' || c == '\'' || c == ',' || c == '_') continue;
        s.push_back(static_cast<char>(std::tolower(c)));
    }
    return s;
}

bool parseDecimal(const std::string& s, uint64_t& out) {
    if (s.empty()) return false;
    uint64_t v = 0;
    for (unsigned char c : s) {
        if (!std::isdigit(c)) return false;
        v = satAdd(satMul(v, 10), c - '0');
    }
    out = v;
    return true;
}

bool parseHex(const std::string& s, uint64_t& out) {
    if (s.empty()) return false;
    uint64_t v = 0;
    for (unsigned char c : s) {
        if (!std::isxdigit(c)) return false;
        const uint64_t d = std::isdigit(c) ? c - '0' : c - 'a' + 10;
        v = satAdd(satMul(v, 16), d);
    }
    out = v;
    return true;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() > suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

bool parseSize(const std::string& text, uint64_t& out) {
    std::string s = clean(text);
    if (s.empty()) return false;

    // Hexadecimal (checked first: "0x1b" must not be read as "0x1" + "b").
    if (s.size() > 2 && s[0] == '0' && s[1] == 'x') return parseHex(s.substr(2), out);

    // base^exponent, e.g. 2^16
    const auto caret = s.find('^');
    if (caret != std::string::npos) {
        uint64_t base = 0, exp = 0;
        if (!parseDecimal(s.substr(0, caret), base) || !parseDecimal(s.substr(caret + 1), exp)) return false;
        uint64_t v = 1;
        for (uint64_t i = 0; i < exp && v != MAX; ++i) v = satMul(v, base);
        out = v;
        return true;
    }

    // Unit suffixes.
    static const struct { const char* suffix; uint64_t mult; } UNITS[] = {
        {"bytes", 1}, {"byte", 1},
        {"kib", 1ULL << 10}, {"kb", 1ULL << 10}, {"k", 1ULL << 10},
        {"mib", 1ULL << 20}, {"mb", 1ULL << 20}, {"m", 1ULL << 20},
        {"gib", 1ULL << 30}, {"gb", 1ULL << 30}, {"g", 1ULL << 30},
        {"b", 1},
    };
    uint64_t mult = 1;
    for (const auto& u : UNITS) {
        if (endsWith(s, u.suffix)) {
            s.resize(s.size() - std::char_traits<char>::length(u.suffix));
            mult = u.mult;
            break;
        }
    }

    uint64_t v = 0;
    if (!parseDecimal(s, v)) return false;
    out = satMul(v, mult);
    return true;
}

bool parseBool(const std::string& text, bool& out) {
    const std::string s = clean(text);
    if (s == "1" || s == "true" || s == "yes" || s == "on" || s == "y")  { out = true;  return true; }
    if (s == "0" || s == "false" || s == "no" || s == "off" || s == "n") { out = false; return true; }
    return false;
}

} // namespace NumberParse
