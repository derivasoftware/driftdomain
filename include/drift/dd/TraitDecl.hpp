#ifndef DRIFTDOMAIN_DD_TRAITDECL_HPP
#define DRIFTDOMAIN_DD_TRAITDECL_HPP

#include <string>
#include <vector>
#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/Transitions.hpp"

namespace drift {
namespace dd {

/// A trait: what every entity that uses it has.
struct TraitDecl {
  std::string name;
  int domain = -1;  ///< -1: written outside any domain
  std::vector<int> enums;
  std::vector<AttributeDecl> attributes;
  std::vector<Transitions> transitions;
  std::vector<int> rules;  ///< rule ids: its own and its attributes' and refs'
  std::vector<int> refs;   ///< ref ids: one relation table per trait ref, whichever kinds use the trait
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TRAITDECL_HPP
