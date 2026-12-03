// normalize.h - parses the raw text and produces a canonical representation.
//
// JSON / XML are reformatted with keys, attributes and sibling order sorted so
// that two semantically equal documents become textually equal too.
#pragma once

#include <string>
#include <vector>

#include "json.h"
#include "xml.h"

namespace cmp {

enum class Format { Text, Json, Xml };

struct Doc {
    Format format = Format::Text;
    bool structured = false;  // a JSON or XML tree is available
    bool hasJson = false;
    bool hasXml = false;
    jsonx::Value json;
    xmlx::Node xml;
    std::string canonical;         // formatted text
    std::vector<std::string> lines;
    // Same document, laid out for the format-preserving diff view: short
    // objects/arrays are kept on one line so that one array element is one
    // line and the two sides stay aligned.
    std::string docCanonical;
    std::vector<std::string> docLines;
    std::string warning;           // parse problem, if any
};

struct Options {
    int forced = 0;  // 0 auto, 1 json, 2 xml, 3 text
    bool sortKeys = true;
    bool sortArrays = true;
    bool ignoreCase = false;
    bool ignoreSpace = false;
    bool ignoreBlank = false;
    int docWidth = 100;  // column budget for the format-preserving layout
};

Format detect(const std::string& text);
Doc build(const std::string& text, const Options& opt);
const char* formatName(Format f);

}  // namespace cmp
