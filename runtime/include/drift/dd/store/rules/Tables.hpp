#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLES_HPP

#include <vector>

#include "drift/dd/store/rules/TableInstance.hpp"
#include "drift/dd/store/rules/TableKind.hpp"
#include "drift/dd/store/rules/TableRef.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the rules a document writes read (DS-960, phase 4), as plain data: the loaded domains' kinds and refs, and the
/// instances. dd's engine fills it from its model and workspace, a generated store from its own tables; both fill it in
/// memory, once a run, and the rules read it through TableFacts, so the two read the facts one way.
struct Tables {
  std::vector<TableKind> kinds;
  std::vector<TableRef> refs;
  std::vector<TableInstance> instances;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLES_HPP
