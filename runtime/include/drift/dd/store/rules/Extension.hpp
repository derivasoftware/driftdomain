#ifndef DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP

#include <set>
#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a definition holds for, as ds's check::Extension keeps it: each tuple once, read in the order of its names.
class Extension {
 public:
  using Tuple = std::vector<std::string>;

  /// Keeps a tuple; whether it is new.
  bool insert(Tuple tuple) { return tuples_.insert(std::move(tuple)).second; }
  std::size_t size() const { return tuples_.size(); }
  /// How many names a tuple has; 0 before the first.
  std::size_t arity() const { return tuples_.empty() ? 0 : tuples_.begin()->size(); }
  /// The tuples in the order of their names.
  const std::set<Tuple>& rows() const { return tuples_; }

 private:
  std::set<Tuple> tuples_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP
