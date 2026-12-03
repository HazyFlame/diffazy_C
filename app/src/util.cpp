#include "util.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace util {
namespace {
inline bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }
}  // namespace

bool naturalLess(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[j]);
        if (isDigit(ca) && isDigit(cb)) {
            size_t ia = i, jb = j;
            while (ia < a.size() && isDigit(static_cast<unsigned char>(a[ia]))) ++ia;
            while (jb < b.size() && isDigit(static_cast<unsigned char>(b[jb]))) ++jb;
            size_t sa = i, sb = j;
            while (sa + 1 < ia && a[sa] == '0') ++sa;
            while (sb + 1 < jb && b[sb] == '0') ++sb;
            size_t la = ia - sa, lb = jb - sb;
            if (la != lb) return la < lb;
            int cmp = a.compare(sa, la, b, sb, lb);
            if (cmp != 0) return cmp < 0;
            i = ia;
            j = jb;
            continue;
        }
        if (ca != cb) return ca < cb;
        ++i;
        ++j;
    }
    return (a.size() - i) < (b.size() - j);
}

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (unsigned char)s[b] <= ' ') ++b;
    while (e > b && (unsigned char)s[e - 1] <= ' ') --e;
    return s.substr(b, e - b);
}

std::string collapseWhitespace(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    bool pendingSpace = false;
    bool started = false;
    for (size_t k = 0; k < s.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(s[k]);
        if (c <= ' ') {
            pendingSpace = started;
        } else {
            if (pendingSpace) out += ' ';
            pendingSpace = false;
            out += static_cast<char>(c);
            started = true;
        }
    }
    return out;
}

std::string toLower(const std::string& s) {
    std::string out = s;
    for (size_t k = 0; k < out.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(out[k]);
        if (c < 0x80) out[k] = static_cast<char>(std::tolower(c));
    }
    return out;
}

std::string normalizeForCompare(const std::string& s, bool ignoreCase, bool ignoreSpace) {
    std::string out = s;
    if (ignoreSpace) out = collapseWhitespace(out);
    if (ignoreCase) out = toLower(out);
    return out;
}

std::vector<std::string> splitLines(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (size_t k = 0; k < s.size(); ++k) {
        char c = s[k];
        if (c == '\n') {
            if (!cur.empty() && cur.back() == '\r') cur.pop_back();
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) {
        if (cur.back() == '\r') cur.pop_back();
        out.push_back(cur);
    }
    return out;
}

std::string readFile(const std::string& path, bool& ok) {
    ok = false;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return std::string();
    std::string data;
    char buf[8192];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, n);
    std::fclose(f);
    ok = true;
    return data;
}

}  // namespace util
