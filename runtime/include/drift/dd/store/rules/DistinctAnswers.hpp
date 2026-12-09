#ifndef DRIFTDOMAIN_DD_STORE_RULES_DISTINCT_ANSWERS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_DISTINCT_ANSWERS_HPP

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a solve has answered already, told apart by some slots of a binding, as ds's check::DistinctAnswers tells it: a
/// binding whose slots were answered has nothing new to give, however the others end (DS-1015). A binding's texts are
/// kept once (Texts), so their places tell them apart.
class DistinctAnswers {
 public:
  explicit DistinctAnswers(std::vector<int> slots) : slots_(std::move(slots)) {}

  /// Whether every one of the slots is bound: what is left to find can only end in one answer.
  bool bound(const std::vector<const std::string*>& bindings) const {
    for (const int slot : slots_)
      if (!bindings[static_cast<std::size_t>(slot)]) return false;
    return true;
  }
  /// Whether every one of the slots is bound, and an answer with these has been kept.
  bool answered(const std::vector<const std::string*>& bindings) const {
    return !kept_.empty() && bound(bindings) && kept_.count(key(bindings)) > 0;
  }
  /// Keeps an answer; whether it is the first with its slots.
  bool keep(const std::vector<const std::string*>& bindings) { return kept_.insert(key(bindings)).second; }

 private:
  std::vector<const std::string*> key(const std::vector<const std::string*>& bindings) const {
    std::vector<const std::string*> out;
    for (const int slot : slots_) out.push_back(bindings[static_cast<std::size_t>(slot)]);
    return out;
  }

  std::vector<int> slots_;
  std::set<std::vector<const std::string*>> kept_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_DISTINCT_ANSWERS_HPP
