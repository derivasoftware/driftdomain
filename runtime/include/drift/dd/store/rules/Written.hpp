#ifndef DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/dd/store/rules/WrittenClause.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// One rule or definition as a document writes it: its id, whether it is a rule, its clauses by keyword (each an
/// attribute the domain marks syntax(<clause>)), a definition's parameters.
struct Written {
  std::string id;
  bool rule = true;
  std::map<std::string, std::string> clauses;
  std::vector<std::string> parameters;
  std::vector<WrittenClause> lines;  ///< its clause lines and their parts' places, when the document writes them (DS-1019)
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_WRITTEN_HPP
