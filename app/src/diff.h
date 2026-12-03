// diff.h - line alignment primitives.
//
// alignByLine() runs Myers O(ND) shortest edit script over the normalised
// lines and pairs up adjacent delete/insert runs as "changed", which gives a
// natural side-by-side view for free text.
#pragma once

#include <string>
#include <vector>

namespace diff {

enum class Kind { Same, Added, Removed, Changed, Blank };

struct Row {
    Kind kind = Kind::Same;
    int a = -1;
    int b = -1;
};

struct Edit {
    char op = '=';  // '=' unchanged, '-' removed, '+' added
    int a = -1;
    int b = -1;
};

struct Options {
    bool ignoreCase = false;
    bool ignoreSpace = false;
    bool ignoreBlank = false;
};

struct Result {
    std::vector<Row> rows;
    int same = 0, added = 0, removed = 0, changed = 0;
};

std::vector<Edit> editScript(const std::vector<std::string>& a, const std::vector<std::string>& b);

Result alignByLine(const std::vector<std::string>& a, const std::vector<std::string>& b,
                   const Options& opt);

}  // namespace diff
