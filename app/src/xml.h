// xml.h - minimal XML parser + canonical pretty printer.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace xmlx {

struct Node {
    std::string name;
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<Node> children;
    std::string text;  // decoded character data, whitespace already collapsed
    bool hasText = false;
};

// Parses `src` (UTF-8). Comments / processing instructions / doctype are
// dropped. On failure returns false and fills `error`.
bool parse(const std::string& src, Node& root, std::string& error);

struct FormatOptions {
    bool sortKeys = true;    // sort attributes by name
    bool sortArrays = true;  // sort sibling elements so order does not matter
    int indent = 2;
};

std::string pretty(const Node& n, const FormatOptions& opt);

// Single line rendering, used as a sort key.
std::string compact(const Node& n);

}  // namespace xmlx
