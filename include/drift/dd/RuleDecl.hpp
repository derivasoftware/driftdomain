#ifndef DRIFTDOMAIN_DD_RULEDECL_HPP
#define DRIFTDOMAIN_DD_RULEDECL_HPP

#include <string>
#include "drift/core/finding/Location.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A rule an entity or a trait declares, on itself or on one of its attributes or refs.
struct RuleDecl {
  int id = -1;
  std::string name;
  std::string code;        ///< empty: made from its severity, its owner and its name
  std::string severity;
  std::string message;
  bool hasMessage = false;
  Json expr;
  std::string owner;       ///< the entity or trait that declares it, by its bare name
  int domain = -1;         ///< the domain whose names it writes bare; -1: the instance's
  int scopeKind = -1;      ///< the entity it is written in: its paths read that entity's attributes
  int scopeTrait = -1;     ///< or the trait
  bool located = false;    ///< the document says where the rule is written (DS-1328)
  drift::core::finding::Location location;  ///< its file in the domain and its first line, when located
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULEDECL_HPP
