#ifndef DRIFTDOMAIN_DD_ONENAME_HPP
#define DRIFTDOMAIN_DD_ONENAME_HPP

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/dd/DomainError.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// The names of the domains read that would be one in the generated code (REQ-01821-1). A concept is called there by its
/// own name, without its modules and with - as _, so two of the entities and the enums, two members of an entity or two
/// values of an enum may meet. The generator refuses the same, for a document that comes to it without dd check. The
/// words a language keeps, which take a _ there, need no list here: a name and the same with a _ at its end are too alike.
class OneName {
 public:
  /// Each name that meets an earlier one, at its place, naming the other and where it is.
  static std::vector<DomainError> of(const Model& model);

 private:
  /// A name of the domain: what it is (entity orders.item), the name itself, where it is written.
  struct Named {
    std::string what, name;
    drift::core::finding::Location location;
  };

  explicit OneName(const Model& model) : model_(model) {}
  /// Of the entities and the enums, all that are read together. Their case does not count: each has a header, and Windows
  /// has one file for Order.hpp and order.hpp.
  void types();
  /// Of an entity's attributes, refs and inverses, with those it inherits; and of all the attributes, all the refs and all
  /// the inverses, as the C layer has a constant for each name.
  void members();
  void values();
  /// Says each of `named` that meets an earlier one that is something else, a pair once; `of`: whose they are.
  void meet(const std::vector<Named>& named, const std::string& of, bool caseless = false);
  std::vector<Named> membersOf(int kind) const;
  /// An entity's or an enum's name with its domain's when several are read.
  std::string said(int domain, const std::string& name) const;
  /// A name as the generated code has it, the words a language keeps aside.
  static std::string generated(const std::string& name);

  const Model& model_;
  std::set<std::pair<std::string, std::string>> told_;
  std::vector<DomainError> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ONENAME_HPP
