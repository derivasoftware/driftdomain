#pragma once

#include <string>
#include <vector>

#include "drift/dd/store/rules/Literal.hpp"
#include "drift/dd/store/rules/Range.hpp"

namespace drift::dd::store::rules {

/// A rule or a definition read (ds's model::Formula): a rule's ranges, its where and its claims (each holds or never
/// its own; `never` says the last one's), or a definition's parameters and cases.
struct Formula {
  std::string id;
  bool rule = true;  // else a definition
  std::vector<Range> ranges;
  std::vector<Literal> where;
  std::vector<std::vector<Literal>> claims;
  bool never = false;
  std::vector<std::vector<Literal>> cases;
  std::vector<std::string> parameters;
};

}  // namespace drift::dd::store::rules
