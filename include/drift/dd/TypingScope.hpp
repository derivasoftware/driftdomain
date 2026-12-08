#ifndef DRIFTDOMAIN_DD_TYPINGSCOPE_HPP
#define DRIFTDOMAIN_DD_TYPINGSCOPE_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/AttributeDecl.hpp"

namespace drift {
namespace dd {

/// Where an expression is typed: a rule written in an entity, or in a trait (its attributes), or a check or
/// predicate (its variables, each with its kind; -1 for an element).
struct TypingScope {
  int kind = -1;
  const std::vector<AttributeDecl>* attributes = nullptr;
  const std::vector<std::pair<std::string, int>>* vars = nullptr;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TYPINGSCOPE_HPP
