#pragma once

#include <string>

namespace drift::dd::store::rules {

/// Whether two words are one edit apart (ds's Spelling::oneEditApart): one letter changed, put in or left out, or two
/// neighbours swapped.
class Spelling {
 public:
  static bool oneEditApart(const std::string& a, const std::string& b) {
    if (a == b) return false;
    if (a.size() == b.size()) return sameLength(a, b);
    const std::string& longer = a.size() > b.size() ? a : b;
    const std::string& shorter = a.size() > b.size() ? b : a;
    if (longer.size() != shorter.size() + 1) return false;
    std::size_t i = 0;
    while (i < shorter.size() && shorter[i] == longer[i]) ++i;
    return shorter.compare(i, std::string::npos, longer, i + 1, std::string::npos) == 0;
  }

 private:
  static bool sameLength(const std::string& a, const std::string& b) {
    std::size_t first = a.size(), count = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
      if (a[i] != b[i] && count++ == 0) first = i;
    if (count == 1) return true;
    return count == 2 && first + 1 < a.size() && a[first] == b[first + 1] && a[first + 1] == b[first] &&
           a.compare(first + 2, std::string::npos, b, first + 2, std::string::npos) == 0;
  }
};

}  // namespace drift::dd::store::rules
