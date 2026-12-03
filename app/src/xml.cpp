#include "xml.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "util.h"

namespace xmlx {
namespace {

void appendUtf8(std::string& out, unsigned cp) {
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

std::string decodeEntities(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t k = 0; k < s.size(); ++k) {
        if (s[k] != '&') {
            out += s[k];
            continue;
        }
        size_t semi = s.find(';', k);
        if (semi == std::string::npos || semi - k > 12) {
            out += s[k];
            continue;
        }
        std::string ent = s.substr(k + 1, semi - k - 1);
        if (ent == "lt") out += '<';
        else if (ent == "gt") out += '>';
        else if (ent == "amp") out += '&';
        else if (ent == "quot") out += '"';
        else if (ent == "apos") out += '\'';
        else if (ent.size() > 1 && ent[0] == '#') {
            unsigned cp = 0;
            if (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')) {
                for (size_t j = 2; j < ent.size(); ++j) {
                    char c = ent[j];
                    cp <<= 4;
                    if (c >= '0' && c <= '9') cp |= unsigned(c - '0');
                    else if (c >= 'a' && c <= 'f') cp |= unsigned(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') cp |= unsigned(c - 'A' + 10);
                    else { cp = 0; break; }
                }
            } else {
                for (size_t j = 1; j < ent.size(); ++j) {
                    char c = ent[j];
                    if (c < '0' || c > '9') { cp = 0; break; }
                    cp = cp * 10 + unsigned(c - '0');
                }
            }
            if (cp) appendUtf8(out, cp);
        } else {
            out += s.substr(k, semi - k + 1);
        }
        k = semi;
    }
    return out;
}

std::string escapeText(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t k = 0; k < s.size(); ++k) {
        switch (s[k]) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            default: out += s[k];
        }
    }
    return out;
}

std::string escapeAttr(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t k = 0; k < s.size(); ++k) {
        switch (s[k]) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += s[k];
        }
    }
    return out;
}

struct Parser {
    const std::string& s;
    size_t i = 0;
    std::string err;

    explicit Parser(const std::string& src) : s(src) {}

    bool eof() const { return i >= s.size(); }

    void fail(const std::string& msg) {
        if (!err.empty()) return;
        int line = 1, col = 1;
        for (size_t k = 0; k < i && k < s.size(); ++k) {
            if (s[k] == '\n') { ++line; col = 1; } else { ++col; }
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), " (dòng %d, cột %d)", line, col);
        err = msg + buf;
    }

    void skipWs() {
        while (i < s.size() && (unsigned char)s[i] <= ' ') ++i;
    }

    bool startsWith(const char* lit) const {
        size_t n = std::strlen(lit);
        return s.compare(i, n, lit) == 0;
    }

    // Skips a construct that may contain nested '<' and ends with `terminator`.
    void skipUntil(const char* terminator) {
        size_t n = std::strlen(terminator);
        size_t p = s.find(terminator, i);
        i = (p == std::string::npos) ? s.size() : p + n;
    }

    bool readName(std::string& out) {
        size_t start = i;
        while (i < s.size()) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (isalnum(c) || c == '_' || c == '-' || c == '.' || c == ':' || c >= 0x80) ++i;
            else break;
        }
        if (i == start) return false;
        out.assign(s, start, i - start);
        return true;
    }

    bool parseElement(Node& node, int depth) {
        if (depth > 400) {
            fail("Lồng quá sâu");
            return false;
        }
        // at '<'
        ++i;
        if (!readName(node.name)) {
            fail("Tên thẻ không hợp lệ");
            return false;
        }
        // attributes
        while (true) {
            skipWs();
            if (eof()) {
                fail("Thẻ chưa đóng");
                return false;
            }
            if (startsWith("/>")) {
                i += 2;
                return true;
            }
            if (s[i] == '>') {
                ++i;
                break;
            }
            std::string aname;
            if (!readName(aname)) {
                fail("Thuộc tính không hợp lệ");
                return false;
            }
            skipWs();
            std::string avalue;
            if (i < s.size() && s[i] == '=') {
                ++i;
                skipWs();
                if (i >= s.size() || (s[i] != '"' && s[i] != '\'')) {
                    fail("Giá trị thuộc tính cần dấu nháy");
                    return false;
                }
                char quote = s[i++];
                size_t start = i;
                while (i < s.size() && s[i] != quote) ++i;
                if (i >= s.size()) {
                    fail("Giá trị thuộc tính chưa đóng");
                    return false;
                }
                avalue = decodeEntities(s.substr(start, i - start));
                ++i;
            }
            node.attrs.emplace_back(aname, avalue);
        }
        // content
        std::string textAcc;
        while (true) {
            if (eof()) {
                fail("Thiếu thẻ đóng </" + node.name + ">");
                return false;
            }
            if (startsWith("</")) {
                i += 2;
                std::string closeName;
                if (!readName(closeName)) {
                    fail("Tên thẻ đóng không hợp lệ");
                    return false;
                }
                skipWs();
                if (i < s.size() && s[i] == '>') ++i;
                if (closeName != node.name) {
                    fail("Thẻ đóng </" + closeName + "> không khớp với <" + node.name + ">");
                    return false;
                }
                break;
            }
            if (startsWith("<!--")) {
                skipUntil("-->");
                continue;
            }
            if (startsWith("<![CDATA[")) {
                i += 9;
                size_t p = s.find("]]>", i);
                if (p == std::string::npos) {
                    fail("CDATA chưa đóng");
                    return false;
                }
                textAcc += s.substr(i, p - i);
                i = p + 3;
                continue;
            }
            if (startsWith("<?")) {
                skipUntil("?>");
                continue;
            }
            if (startsWith("<!")) {
                // DOCTYPE or other declaration
                int bracket = 0;
                while (i < s.size()) {
                    char c = s[i++];
                    if (c == '[') ++bracket;
                    else if (c == ']') --bracket;
                    else if (c == '>' && bracket <= 0) break;
                }
                continue;
            }
            if (s[i] == '<') {
                Node child;
                if (!parseElement(child, depth + 1)) return false;
                node.children.push_back(std::move(child));
                continue;
            }
            size_t start = i;
            while (i < s.size() && s[i] != '<') ++i;
            textAcc += decodeEntities(s.substr(start, i - start));
        }
        std::string collapsed = util::collapseWhitespace(textAcc);
        if (!collapsed.empty()) {
            node.text = collapsed;
            node.hasText = true;
        }
        return true;
    }
};

void sortAttrs(std::vector<std::pair<std::string, std::string>>& a) {
    std::stable_sort(a.begin(), a.end(),
                     [](const std::pair<std::string, std::string>& x,
                        const std::pair<std::string, std::string>& y) { return util::naturalLess(x.first, y.first); });
}

void sortChildren(std::vector<Node>& c) {
    std::stable_sort(c.begin(), c.end(), [](const Node& x, const Node& y) {
        if (x.name != y.name) return util::naturalLess(x.name, y.name);
        return util::naturalLess(compact(x), compact(y));
    });
}

void openTag(const Node& n, const FormatOptions& opt, std::string& out) {
    out += '<';
    out += n.name;
    auto attrs = n.attrs;
    if (opt.sortKeys) sortAttrs(attrs);
    for (size_t k = 0; k < attrs.size(); ++k) {
        out += ' ';
        out += attrs[k].first;
        out += "=\"";
        out += escapeAttr(attrs[k].second);
        out += '"';
    }
}

void prettyInto(const Node& n, const FormatOptions& opt, int level, std::string& out) {
    const std::string pad(size_t(level) * size_t(opt.indent), ' ');
    const std::string pad2(size_t(level + 1) * size_t(opt.indent), ' ');
    openTag(n, opt, out);
    if (n.children.empty()) {
        if (n.hasText) {
            out += '>';
            out += escapeText(n.text);
            out += "</";
            out += n.name;
            out += '>';
        } else {
            out += "/>";
        }
        return;
    }
    out += ">\n";
    if (n.hasText) {
        out += pad2;
        out += escapeText(n.text);
        out += '\n';
    }
    auto children = n.children;
    if (opt.sortArrays) sortChildren(children);
    for (size_t k = 0; k < children.size(); ++k) {
        out += pad2;
        prettyInto(children[k], opt, level + 1, out);
        out += '\n';
    }
    out += pad;
    out += "</";
    out += n.name;
    out += '>';
}

}  // namespace

std::string compact(const Node& n) {
    std::string out;
    openTag(n, FormatOptions{true, false, 0}, out);
    if (n.children.empty()) {
        if (n.hasText) {
            out += '>';
            out += escapeText(n.text);
            out += "</" + n.name + ">";
        } else {
            out += "/>";
        }
        return out;
    }
    out += '>';
    for (size_t k = 0; k < n.children.size(); ++k) out += compact(n.children[k]);
    out += "</" + n.name + ">";
    return out;
}

std::string pretty(const Node& n, const FormatOptions& opt) {
    std::string out;
    prettyInto(n, opt, 0, out);
    return out;
}

bool parse(const std::string& src, Node& root, std::string& error) {
    Parser p(src);
    if (src.size() >= 3 && static_cast<unsigned char>(src[0]) == 0xEF &&
        static_cast<unsigned char>(src[1]) == 0xBB && static_cast<unsigned char>(src[2]) == 0xBF) {
        p.i = 3;
    }
    bool found = false;
    while (!p.eof()) {
        p.skipWs();
        if (p.eof()) break;
        if (p.startsWith("<?")) { p.skipUntil("?>"); continue; }
        if (p.startsWith("<!--")) { p.skipUntil("-->"); continue; }
        if (p.startsWith("<!")) {
            int bracket = 0;
            while (!p.eof()) {
                char c = src[p.i++];
                if (c == '[') ++bracket;
                else if (c == ']') --bracket;
                else if (c == '>' && bracket <= 0) break;
            }
            continue;
        }
        if (src[p.i] != '<') {
            // Stray text outside the root element: ignore.
            while (!p.eof() && src[p.i] != '<') ++p.i;
            continue;
        }
        if (found) {
            error = "Tài liệu XML có nhiều hơn một phần tử gốc";
            return false;
        }
        if (!p.parseElement(root, 0)) {
            error = p.err.empty() ? "XML không hợp lệ" : p.err;
            return false;
        }
        found = true;
    }
    if (!found) {
        error = "Không tìm thấy phần tử gốc của XML";
        return false;
    }
    return true;
}

}  // namespace xmlx
