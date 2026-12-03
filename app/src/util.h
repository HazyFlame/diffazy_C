// util.h - small string helpers shared by the parser / diff modules.
#pragma once

#include <string>
#include <vector>

namespace util {

// Orders strings so that "item2" < "item10" (digit runs compared numerically).
bool naturalLess(const std::string& a, const std::string& b);

std::string trim(const std::string& s);
std::string collapseWhitespace(const std::string& s);
std::string toLower(const std::string& s);

// Applies the "ignore case" / "ignore whitespace" comparison options.
std::string normalizeForCompare(const std::string& s, bool ignoreCase, bool ignoreSpace);

std::vector<std::string> splitLines(const std::string& s);

std::string readFile(const std::string& path, bool& ok);

}  // namespace util
