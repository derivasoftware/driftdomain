#ifndef DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_CLAUSE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_CLAUSE_HPP

#include <string>
#include <vector>

#include "drift/dd/store/rules/ClausePlace.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One clause line of a rule or a definition, as ds export writes it (DS-1019): its key (for, where, holds, never, if),
/// where the line is, and where each of its parts is, a range of a for or a literal of the others, in the order written.
struct WrittenClause {
  std::string key;
  ClausePlace location;
  std::vector<ClausePlace> parts;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_CLAUSE_HPP
