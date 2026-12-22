#ifndef DRIFTDOMAIN_DD_DOMAINCHECK_HPP
#define DRIFTDOMAIN_DD_DOMAINCHECK_HPP

#include <string>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/dd/ExpressionTyper.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// What is wrong in a domain, at its place.
struct DomainError {
  drift::core::finding::Location location;
  std::string said;
};

/// DS-1379: what is wrong in a domain's own logic, with no data: every rule, diagnostic, check and predicate typed, each
/// name one reads that no kind it may stand for has, and what the typer refuses, all of them and not the first alone.
class DomainCheck {
 public:
  /// The errors of a dd-ir/0 domain document, FILE:LINE: what is wrong, by file and line; LoadError when it cannot be
  /// loaded.
  static std::vector<std::string> of(const Json& document);

 private:
  explicit DomainCheck(const Model& model) : model_(model) {}

  /// What typing one of them says, at the place it is written; `located`: the document says where.
  template <class Typed>
  void typed(const Typed& declared, bool located, const drift::core::finding::Location& location);

  const Model& model_;
  std::vector<DomainError> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOMAINCHECK_HPP
