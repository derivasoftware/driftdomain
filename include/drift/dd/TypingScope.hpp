#ifndef DRIFTDOMAIN_DD_TYPINGSCOPE_HPP
#define DRIFTDOMAIN_DD_TYPINGSCOPE_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/AttributeDecl.hpp"

namespace drift {
namespace dd {

/// Where an expression is typed: a rule written in an entity, or in a trait (its attributes), or a check or
/// predicate (its variables, each with its kind; -1 for an element; and the ref an element ranges through, DS-956).
struct TypingScope {
  int kind = -1;
  const std::vector<AttributeDecl>* attributes = nullptr;
  const std::vector<std::pair<std::string, int>>* vars = nullptr;
  const std::vector<int>* heirs = nullptr;    ///< a trait's rule: the kinds that have it, whose members it may read (DS-1379)
  const std::vector<int>* through = nullptr;  ///< per variable, the ref it ranges through (CheckDecl::through); -1 or past the end: none
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TYPINGSCOPE_HPP
