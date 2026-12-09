#ifndef DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a definition holds for, as ds's check::Extension keeps it: each tuple once, read in the order of its names, or
/// in the order inserted; the tuples that begin with a name found where they begin, and those with a name at a place
/// listed, so that a call with a bound argument does not walk them all (DS-1015).
class Extension {
 public:
  using Tuple = std::vector<std::string>;
  using Rows = std::set<Tuple>;

  /// Keeps a tuple; whether it is new.
  bool insert(Tuple tuple) {
    const auto kept = tuples_.insert(std::move(tuple));
    if (kept.second) inserted_.push_back(&*kept.first);
    return kept.second;
  }
  std::size_t size() const { return tuples_.size(); }
  /// How many names a tuple has; 0 before the first.
  std::size_t arity() const { return tuples_.empty() ? 0 : tuples_.begin()->size(); }
  /// The tuples in the order of their names.
  const Rows& rows() const { return tuples_; }
  /// The k-th tuple in the order inserted.
  const Tuple& inserted(std::size_t k) const { return *inserted_[k]; }
  /// The first tuple, in the order of the names, whose first name is not before `first`.
  Rows::const_iterator lowerBound(const std::string& first) const { return tuples_.lower_bound(Tuple{first}); }
  /// The tuples whose name at `position` is `name`, as places in the order inserted; made on the first ask and brought
  /// up to date on each (ds's REQ-00756-1).
  const std::vector<std::size_t>& with(std::size_t position, const std::string& name) const {
    static const std::vector<std::size_t> kNone;
    if (byName_.size() < arity()) {
      byName_.resize(arity());
      indexed_.resize(arity(), 0);
    }
    if (position >= byName_.size()) return kNone;
    for (; indexed_[position] < inserted_.size(); ++indexed_[position])
      byName_[position][(*inserted_[indexed_[position]])[position]].push_back(indexed_[position]);
    const auto found = byName_[position].find(name);
    return found == byName_[position].end() ? kNone : found->second;
  }

 private:
  Rows tuples_;
  std::vector<const Tuple*> inserted_;  ///< each tuple in the order inserted: a set's nodes stay where they are
  mutable std::vector<std::map<std::string, std::vector<std::size_t>>> byName_;  ///< by position: each name's tuples
  mutable std::vector<std::size_t> indexed_;  ///< by position: how many tuples its index has seen
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_EXTENSION_HPP
