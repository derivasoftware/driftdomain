// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_SPELLING_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_SPELLING_HPP

#include <cstddef>
#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace model {

/// How two names are spelled, one against the other: ds's Spelling::oneEditApart, as ds writes it (driftspec 62456d72,
/// src/ds/model/Spelling.cpp), which a generated W-LANGUAGE-UNKNOWN calls (DS-1033).
class Spelling {
 public:
  /// One letter added, dropped or changed, or two neighbours swapped; a name is not apart from itself.
  static bool oneEditApart(const std::string& a, const std::string& b) {
    if (a == b) return false;
    if (a.size() == b.size()) {
      std::vector<std::size_t> differ;
      for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i]) differ.push_back(i);
      if (differ.size() == 1) return true;
      return differ.size() == 2 && differ[1] == differ[0] + 1 && a[differ[0]] == b[differ[1]] && a[differ[1]] == b[differ[0]];
    }
    const std::string& longer = a.size() > b.size() ? a : b;
    const std::string& shorter = a.size() > b.size() ? b : a;
    if (longer.size() != shorter.size() + 1) return false;
    std::size_t i = 0;
    while (i < shorter.size() && shorter[i] == longer[i]) ++i;
    return shorter.compare(i, std::string::npos, longer, i + 1, std::string::npos) == 0;
  }
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
