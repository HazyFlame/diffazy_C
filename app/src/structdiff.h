// structdiff.h - order-insensitive structural comparison of JSON / XML trees.
//
// Both documents are walked in parallel instead of being flattened line by
// line. Object members are matched by key, array elements and sibling elements
// are matched by content (LCS over their canonical form), so inserting one
// field or one array item never makes the following entries look different.
#pragma once

#include <string>
#include <vector>

#include "diff.h"
#include "json.h"
#include "xml.h"

namespace sdiff {

struct Row {
    diff::Kind kind = diff::Kind::Same;
    bool hasA = true, hasB = true;
    std::string key;   // full path, identical on both sides
    std::string aVal;  // scalar rendering (empty for containers)
    std::string bVal;
};

struct Result {
    std::vector<Row> rows;
    int same = 0, added = 0, removed = 0, changed = 0;
};

struct Options {
    bool sortKeys = true;
    bool sortArrays = true;
    bool ignoreCase = false;
    bool ignoreSpace = false;
};

Result diffJson(const jsonx::Value& a, const jsonx::Value& b, const Options& opt);
Result diffXml(const xmlx::Node& a, const xmlx::Node& b, const Options& opt);

}  // namespace sdiff
