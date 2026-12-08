#ifndef DRIFTDOMAIN_DD_COMPARISON_HPP
#define DRIFTDOMAIN_DD_COMPARISON_HPP

#include <string>

#include "drift/dd/Model.hpp"
#include "drift/dd/Value.hpp"

namespace drift {
namespace dd {

/// Two values compared: an entity with a set as membership, sets and entities by identity, an enum value by its
/// place in its enum (a text or an enum literal read as one of its values), numbers, texts, bools, lists as written.
/// Values of different shape compare unequal and in no order.
class Comparison {
 public:
  explicit Comparison(const Model& model) : model_(model) {}

  bool compare(const std::string& op, const Value& l, const Value& r) const;
  /// -1, 0 or 1; 2 when they are of different shape.
  int order(const Value& l, const Value& r) const;
  static bool memberOf(const Value& set, const Value& entity);

 private:
  bool equal(const Value& l, const Value& r) const;
  int enumOrder(const Value& l, const Value& r) const;
  /// The place `other` has in the enum of `value`; -1 when none.
  int indexIn(const Value& value, const Value& other) const;
  template <typename T>
  static int three(const T& a, const T& b) {
    return a < b ? -1 : (b < a ? 1 : 0);
  }

  const Model& model_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_COMPARISON_HPP
