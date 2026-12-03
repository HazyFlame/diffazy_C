#include "json.h"

#include "util.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace jsonx {
namespace {

struct Parser {
    const std::string& s;
    size_t i = 0;
    std::string err;

    explicit Parser(const std::string& src) : s(src) {}

    bool eof() const { return i >= s.size(); }
    char peek() const { return i < s.size() ? s[i] : '\0'; }

    void skipWs() {
        while (i < s.size()) {
            char c = s[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++i;
            } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
                while (i < s.size() && s[i] != '\n') ++i;
            } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
                i += 2;
                while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) ++i;
                i = (i + 1 < s.size()) ? i + 2 : s.size();
            } else {
                break;
            }
        }
    }

    void fail(const std::string& msg) {
        if (!err.empty()) return;
        int line = 1, col = 1;
        for (size_t k = 0; k < i && k < s.size(); ++k) {
            if (s[k] == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), " (dòng %d, cột %d)", line, col);
        err = msg + buf;
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool parseHex4(unsigned& out) {
        if (i + 4 > s.size()) return false;
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i + k];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') v |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= unsigned(c - 'A' + 10);
            else return false;
        }
        i += 4;
        out = v;
        return true;
    }

    bool parseString(std::string& out) {
        if (peek() != '"') {
            fail("Cần chuỗi (dấu \" )");
            return false;
        }
        ++i;
        while (i < s.size()) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (c == '"') {
                ++i;
                return true;
            }
            if (c == '\\') {
                ++i;
                if (i >= s.size()) break;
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
                        unsigned cp = 0;
                        if (!parseHex4(cp)) {
                            fail("\\u cần 4 chữ số hex");
                            return false;
                        }
                        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size() &&
                            s[i] == '\\' && s[i + 1] == 'u') {
                            size_t save = i;
                            i += 2;
                            unsigned lo = 0;
                            if (parseHex4(lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            } else {
                                i = save;
                            }
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default:
                        fail("Escape không hợp lệ trong chuỗi");
                        return false;
                }
                continue;
            }
            if (c < 0x20) {
                fail("Ký tự điều khiển chưa escape trong chuỗi");
                return false;
            }
            out += static_cast<char>(c);
            ++i;
        }
        fail("Chuỗi chưa đóng");
        return false;
    }

    bool parseNumber(std::string& out) {
        size_t start = i;
        if (peek() == '-') ++i;
        if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) {
            i = start;
            fail("Số không hợp lệ");
            return false;
        }
        if (s[i] == '0') {
            ++i;
        } else {
            while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        if (i < s.size() && s[i] == '.') {
            ++i;
            if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) {
                fail("Phần thập phân không hợp lệ");
                return false;
            }
            while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            if (i >= s.size() || !isdigit(static_cast<unsigned char>(s[i]))) {
                fail("Số mũ không hợp lệ");
                return false;
            }
            while (i < s.size() && isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        out.assign(s, start, i - start);
        return true;
    }

    bool parseLiteral(const char* lit) {
        size_t n = std::strlen(lit);
        if (s.compare(i, n, lit) != 0) {
            fail(std::string("Giá trị không hợp lệ, cần '") + lit + "'");
            return false;
        }
        i += n;
        return true;
    }

    bool parseValue(Value& v, int depth) {
        if (depth > 512) {
            fail("Lồng quá sâu");
            return false;
        }
        skipWs();
        if (eof()) {
            fail("Thiếu giá trị");
            return false;
        }
        char c = peek();
        if (c == '{') {
            ++i;
            v.type = Type::Object;
            skipWs();
            if (peek() == '}') {
                ++i;
                return true;
            }
            while (true) {
                skipWs();
                std::string key;
                if (!parseString(key)) return false;
                skipWs();
                if (peek() != ':') {
                    fail("Cần dấu ':' sau key");
                    return false;
                }
                ++i;
                Value child;
                if (!parseValue(child, depth + 1)) return false;
                v.members.emplace_back(std::move(key), std::move(child));
                skipWs();
                if (peek() == ',') {
                    ++i;
                    continue;
                }
                if (peek() == '}') {
                    ++i;
                    return true;
                }
                fail("Cần ',' hoặc '}'");
                return false;
            }
        }
        if (c == '[') {
            ++i;
            v.type = Type::Array;
            skipWs();
            if (peek() == ']') {
                ++i;
                return true;
            }
            while (true) {
                Value child;
                if (!parseValue(child, depth + 1)) return false;
                v.items.push_back(std::move(child));
                skipWs();
                if (peek() == ',') {
                    ++i;
                    continue;
                }
                if (peek() == ']') {
                    ++i;
                    return true;
                }
                fail("Cần ',' hoặc ']'");
                return false;
            }
        }
        if (c == '"') {
            v.type = Type::String;
            return parseString(v.text);
        }
        if (c == 't') {
            v.type = Type::Bool;
            v.boolean = true;
            return parseLiteral("true");
        }
        if (c == 'f') {
            v.type = Type::Bool;
            v.boolean = false;
            return parseLiteral("false");
        }
        if (c == 'n') {
            v.type = Type::Null;
            return parseLiteral("null");
        }
        if (c == '-' || isdigit(static_cast<unsigned char>(c))) {
            v.type = Type::Number;
            return parseNumber(v.text);
        }
        fail("Ký tự không mong đợi");
        return false;
    }
};

using util::naturalLess;

std::string escapeString(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out += '"';
    for (size_t k = 0; k < s.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(s[k]);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
    return out;
}

std::string scalarText(const Value& v) {
    switch (v.type) {
        case Type::Null: return "null";
        case Type::Bool: return v.boolean ? "true" : "false";
        case Type::Number: return v.text;
        case Type::String: return escapeString(v.text);
        default: return v.type == Type::Array ? "[]" : "{}";
    }
}

void sortMembers(std::vector<std::pair<std::string, Value>>& m) {
    std::stable_sort(m.begin(), m.end(),
                     [](const std::pair<std::string, Value>& x,
                        const std::pair<std::string, Value>& y) { return naturalLess(x.first, y.first); });
}

// Ordering key for an array element. Elements that carry a recognisable
// identifier (`sku`, `id`, `name`, ...) are ordered by it, which is both the
// order a reader expects and the order the structural diff pairs them in.
// Everything else falls back to the compact form.
std::string arraySortKey(const Value& v) {
    static const char* kIds[] = {"id",  "_id", "key",  "sku",  "code",
                                 "uuid", "name", "slug", "email", "ref"};
    if (v.type == Type::Object) {
        for (size_t i = 0; i < sizeof(kIds) / sizeof(kIds[0]); ++i) {
            for (size_t m = 0; m < v.members.size(); ++m) {
                if (v.members[m].first == kIds[i]) {
                    const Value& f = v.members[m].second;
                    if (f.type == Type::String) return f.text;
                    if (f.type == Type::Number) return f.text;
                    break;
                }
            }
        }
    }
    return compact(v);
}

void sortItems(std::vector<Value>& items) {
    std::stable_sort(items.begin(), items.end(), [](const Value& x, const Value& y) {
        return naturalLess(arraySortKey(x), arraySortKey(y));
    });
}

void prettyInto(const Value& v, const FormatOptions& opt, int level, std::string& out) {
    const std::string pad(size_t(level) * size_t(opt.indent), ' ');
    const std::string pad2(size_t(level + 1) * size_t(opt.indent), ' ');
    switch (v.type) {
        case Type::Object: {
            if (v.members.empty()) {
                out += "{}";
                return;
            }
            auto members = v.members;
            if (opt.sortKeys) sortMembers(members);
            out += "{\n";
            for (size_t k = 0; k < members.size(); ++k) {
                out += pad2;
                out += escapeString(members[k].first);
                out += ": ";
                prettyInto(members[k].second, opt, level + 1, out);
                if (k + 1 < members.size()) out += ',';
                out += '\n';
            }
            out += pad;
            out += '}';
            return;
        }
        case Type::Array: {
            if (v.items.empty()) {
                out += "[]";
                return;
            }
            auto items = v.items;
            if (opt.sortArrays) sortItems(items);
            out += "[\n";
            for (size_t k = 0; k < items.size(); ++k) {
                out += pad2;
                prettyInto(items[k], opt, level + 1, out);
                if (k + 1 < items.size()) out += ',';
                out += '\n';
            }
            out += pad;
            out += ']';
            return;
        }
        default:
            out += scalarText(v);
    }
}

}  // namespace

std::string compact(const Value& v) {
    switch (v.type) {
        case Type::Object: {
            auto members = v.members;
            sortMembers(members);
            std::string out = "{";
            for (size_t k = 0; k < members.size(); ++k) {
                if (k) out += ",";
                out += escapeString(members[k].first);
                out += ":";
                out += compact(members[k].second);
            }
            out += "}";
            return out;
        }
        case Type::Array: {
            std::string out = "[";
            for (size_t k = 0; k < v.items.size(); ++k) {
                if (k) out += ",";
                out += compact(v.items[k]);
            }
            out += "]";
            return out;
        }
        default:
            return scalarText(v);
    }
}

std::string pretty(const Value& v, const FormatOptions& opt) {
    std::string out;
    prettyInto(v, opt, 0, out);
    return out;
}

namespace {

// Compact single-line form that honours both sort options. Unlike compact(),
// arrays are sorted too and the separators are spaced for readability, so the
// inline form looks like the way people actually write JSON.
std::string compactSorted(const Value& v, const FormatOptions& opt) {
    switch (v.type) {
        case Type::Object: {
            auto members = v.members;
            if (opt.sortKeys) sortMembers(members);
            std::string out = "{ ";
            for (size_t k = 0; k < members.size(); ++k) {
                if (k) out += ", ";
                out += escapeString(members[k].first);
                out += ": ";
                out += compactSorted(members[k].second, opt);
            }
            out += " }";
            return out;
        }
        case Type::Array: {
            auto items = v.items;
            if (opt.sortArrays) sortItems(items);
            std::string out = "[";
            for (size_t k = 0; k < items.size(); ++k) {
                if (k) out += ", ";
                out += compactSorted(items[k], opt);
            }
            out += "]";
            return out;
        }
        default:
            return scalarText(v);
    }
}

void prettyDiffInto(const Value& v, const FormatOptions& opt, int level, int room,
                    std::string& out) {
    if (v.type != Type::Object && v.type != Type::Array) {
        out += scalarText(v);
        return;
    }
    if (v.type == Type::Object && v.members.empty()) {
        out += "{}";
        return;
    }
    if (v.type == Type::Array && v.items.empty()) {
        out += "[]";
        return;
    }

    std::string flat = compactSorted(v, opt);
    if (int(flat.size()) <= room) {
        out += flat;
        return;
    }

    const std::string pad(size_t(level) * size_t(opt.indent), ' ');
    const std::string pad2(size_t(level + 1) * size_t(opt.indent), ' ');
    const int inner = room - opt.indent;

    if (v.type == Type::Object) {
        auto members = v.members;
        if (opt.sortKeys) sortMembers(members);
        out += "{\n";
        for (size_t k = 0; k < members.size(); ++k) {
            out += pad2;
            std::string key = escapeString(members[k].first) + ": ";
            out += key;
            prettyDiffInto(members[k].second, opt, level + 1, inner - int(key.size()), out);
            if (k + 1 < members.size()) out += ',';
            out += '\n';
        }
        out += pad;
        out += '}';
        return;
    }

    auto items = v.items;
    if (opt.sortArrays) sortItems(items);
    out += "[\n";
    for (size_t k = 0; k < items.size(); ++k) {
        out += pad2;
        prettyDiffInto(items[k], opt, level + 1, inner, out);
        if (k + 1 < items.size()) out += ',';
        out += '\n';
    }
    out += pad;
    out += ']';
}

}  // namespace

std::string prettyDiff(const Value& v, const FormatOptions& opt, int width) {
    std::string out;
    prettyDiffInto(v, opt, 0, width, out);
    return out;
}

bool parse(const std::string& src, Value& out, std::string& error) {
    Parser p(src);
    // Skip a UTF-8 BOM if present.
    if (src.size() >= 3 && static_cast<unsigned char>(src[0]) == 0xEF &&
        static_cast<unsigned char>(src[1]) == 0xBB && static_cast<unsigned char>(src[2]) == 0xBF) {
        p.i = 3;
    }
    p.skipWs();
    if (p.eof()) {
        error = "Nội dung rỗng";
        return false;
    }
    Value v;
    if (!p.parseValue(v, 0)) {
        error = p.err.empty() ? "JSON không hợp lệ" : p.err;
        return false;
    }
    p.skipWs();
    if (!p.eof()) {
        p.fail("Còn dữ liệu thừa sau giá trị JSON");
        error = p.err;
        return false;
    }
    out = std::move(v);
    return true;
}

}  // namespace jsonx
