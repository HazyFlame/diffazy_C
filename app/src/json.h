// json.h - minimal, dependency free JSON parser + canonical pretty printer.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace jsonx {

enum class Type { Null, Bool, Number, String, Array, Object };

struct Value {
    Type type = Type::Null;
    bool boolean = false;
    std::string text;  // string payload, or the raw number token
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> members;
};

// Parses `src` (UTF-8). On failure returns false and fills `error`
// with a human readable message including the line/column.
bool parse(const std::string& src, Value& out, std::string& error);

struct FormatOptions {
    bool sortKeys = true;
    bool sortArrays = true;
    int indent = 2;
};

// Canonical, human readable rendering.
std::string pretty(const Value& v, const FormatOptions& opt);

// Same as pretty(), but any object or array whose compact form fits in
// `width` columns stays on a single line. Used for the format-preserving
// diff view, where one line per array element keeps the two sides aligned.
std::string prettyDiff(const Value& v, const FormatOptions& opt, int width);

// Single line rendering, used as a sort key and for scalar display.
std::string compact(const Value& v);

}  // namespace jsonx
