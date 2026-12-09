#ifndef DRIFTDOMAIN_DD_RULETABLES_HPP
#define DRIFTDOMAIN_DD_RULETABLES_HPP

#include <string>

#include "drift/dd/Json.hpp"
#include "drift/dd/Workspace.hpp"
#include "drift/dd/store/rules/Tables.hpp"

namespace drift {
namespace dd {

/// What the rules a document writes read (DS-960), filled from the loaded model and the workspace's instances, in
/// memory, once a run: the kinds by their short names, the refs, and each instance's written attributes and the targets
/// each ref it writes resolves to, in the order written. The rules read it through store::rules::TableFacts, as a
/// generated store's are.
class RuleTables {
 public:
  static store::rules::Tables of(const Workspace& workspace);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULETABLES_HPP
