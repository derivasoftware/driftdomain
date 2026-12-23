#ifndef DRIFTDOMAIN_DD_STORE_BYTEXT_HPP
#define DRIFTDOMAIN_DD_STORE_BYTEXT_HPP

#include <set>
#include <string_view>

namespace drift {
namespace dd {
namespace store {

/// The order of an enum's values in a set: their texts', whatever the order the domain declares them in, so a set is
/// written, read and joined in one order, the same in every run (DS-1382). By text and not as declared, for that is how a
/// set was written while it held texts: no output changes. The text of a value is given by text(value), which the enum's
/// header defines beside it.
struct ByText {
  template <class E>
  bool operator()(E a, E b) const {
    return of(a) < of(b);
  }
  template <class E>
  static std::string_view of(E value) {
    return text(value);
  }
};

/// A set of an enum's values, as a generated struct holds it.
template <class E>
using EnumSet = std::set<E, ByText>;

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_BYTEXT_HPP
