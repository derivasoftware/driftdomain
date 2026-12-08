#ifndef DRIFTDOMAIN_DD_STORE_RULES_TEXTS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TEXTS_HPP

#include <string>
#include <unordered_set>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// Every text a binding points at, kept once while the evaluation lives (as ds's solver keeps its own texts): a kept
/// text never moves, so a binding copies pointers, and two texts are the same exactly when they are kept at one place.
class Texts {
 public:
  /// Where the text is kept.
  const std::string* text(const std::string& text) { return &*kept_.insert(text).first; }

 private:
  std::unordered_set<std::string> kept_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TEXTS_HPP
