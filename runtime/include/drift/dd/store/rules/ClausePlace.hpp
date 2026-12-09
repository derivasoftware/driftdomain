#ifndef DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_PLACE_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_PLACE_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// Where something of a formula is written: the file, as the instance document writes it, and the line (DS-1019).
struct ClausePlace {
  std::string file;
  int line = 0;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_PLACE_HPP
