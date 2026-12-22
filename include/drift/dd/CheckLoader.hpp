#ifndef DRIFTDOMAIN_DD_CHECKLOADER_HPP
#define DRIFTDOMAIN_DD_CHECKLOADER_HPP

#include <string>

#include "drift/dd/CheckDecl.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// A domain's renames, predicates and checks read into the model, once every kind is merged: each kind a binding or
/// a quantifier names is resolved to its id (`_kind`), and each check's severity and assert mode checked.
class CheckLoader {
 public:
  explicit CheckLoader(Model& model) : model_(model) {}

  void load(const Json& domain, int id);
  /// Every quantifier over a kind in `expr` given the kind's id; LoadError when it names none.
  void resolveQuantifiers(Json& expr, int domain, const std::string& where) const;

 private:
  void severity(const Json& written, int domain);
  void predicate(const Json& written, int domain);
  void check(const Json& written, int domain);
  /// A check over a trait as one over each entity of the domain that uses it and descends from none that does, in their
  /// order (DS-1379); any other check, itself.
  std::vector<Json> overTraits(const Json& written, const Json& domain, int id) const;
  void binding(const Json& written, int domain, const std::string& where, CheckDecl& check) const;
  /// A group or cycle binding's kind resolved; the binding as the check keeps it.
  Json overKind(const Json& written, const char* key, int domain, const std::string& where) const;
  void assertion(const Json& written, int domain, const std::string& where, CheckDecl& check) const;
  void values(const Json& written, int domain, const std::string& where, CheckDecl& check) const;

  Model& model_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKLOADER_HPP
