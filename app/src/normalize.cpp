#include "normalize.h"

#include "util.h"

namespace cmp {
namespace {

std::string stripBom(const std::string& s) {
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF) {
        return s.substr(3);
    }
    return s;
}

}  // namespace

const char* formatName(Format f) {
    switch (f) {
        case Format::Json: return "JSON";
        case Format::Xml: return "XML";
        default: return "TEXT";
    }
}

Format detect(const std::string& raw) {
    std::string s = stripBom(raw);
    size_t i = 0;
    while (i < s.size() && static_cast<unsigned char>(s[i]) <= ' ') ++i;
    if (i >= s.size()) return Format::Text;
    char c = s[i];
    if (c == '{' || c == '[') {
        jsonx::Value v;
        std::string err;
        if (jsonx::parse(s, v, err)) return Format::Json;
    }
    if (c == '<') {
        xmlx::Node n;
        std::string err;
        if (xmlx::parse(s, n, err)) return Format::Xml;
    }
    return Format::Text;
}

Doc build(const std::string& raw, const Options& opt) {
    Doc doc;
    std::string s = stripBom(raw);

    Format fmt = Format::Text;
    switch (opt.forced) {
        case 1: fmt = Format::Json; break;
        case 2: fmt = Format::Xml; break;
        case 3: fmt = Format::Text; break;
        default: fmt = detect(s); break;
    }

    if (fmt == Format::Json) {
        jsonx::Value v;
        std::string err;
        if (jsonx::parse(s, v, err)) {
            jsonx::FormatOptions fo;
            fo.sortKeys = opt.sortKeys;
            fo.sortArrays = opt.sortArrays;
            doc.format = Format::Json;
            doc.structured = true;
            doc.hasJson = true;
            doc.json = std::move(v);
            doc.canonical = jsonx::pretty(doc.json, fo);
            doc.lines = util::splitLines(doc.canonical);
            doc.docCanonical = jsonx::prettyDiff(doc.json, fo, opt.docWidth);
            doc.docLines = util::splitLines(doc.docCanonical);
            return doc;
        }
        doc.warning = "JSON lỗi: " + err;
    } else if (fmt == Format::Xml) {
        xmlx::Node root;
        std::string err;
        if (xmlx::parse(s, root, err)) {
            xmlx::FormatOptions fo;
            fo.sortKeys = opt.sortKeys;
            fo.sortArrays = opt.sortArrays;
            doc.format = Format::Xml;
            doc.structured = true;
            doc.hasXml = true;
            doc.xml = std::move(root);
            doc.canonical = xmlx::pretty(doc.xml, fo);
            doc.lines = util::splitLines(doc.canonical);
            // The XML layout already keeps a leaf element on one line, so the
            // format-preserving view is the canonical text itself.
            doc.docCanonical = doc.canonical;
            doc.docLines = doc.lines;
            return doc;
        }
        doc.warning = "XML lỗi: " + err;
    }

    doc.format = Format::Text;
    doc.structured = false;
    doc.canonical = s;
    doc.lines = util::splitLines(s);
    doc.docCanonical = doc.canonical;
    doc.docLines = doc.lines;
    return doc;
}

}  // namespace cmp
