#ifndef DRIFTDOMAIN_DD_RULELANGUAGE_HPP
#define DRIFTDOMAIN_DD_RULELANGUAGE_HPP

#include <vector>

#include "drift/dd/Findings.hpp"
#include "drift/dd/Workspace.hpp"
#include "drift/dd/store/rules/Rules.hpp"

namespace drift {
namespace dd {

/// The rules and definitions a document writes (DS-960): every instance of a kind whose attributes the domain marks
/// syntax(<clause>) is a rule when its kind has a for, a definition when it has an if; its clauses are read, held to
/// the language and the model (store::rules::Rules) and what they find reported about it.
class RuleLanguage {
 public:
  RuleLanguage(const Workspace& workspace, Findings& findings) : workspace_(workspace), findings_(findings) {}

  void run();

 private:
  /// The instance as a rule or a definition writes it; false when its kind marks no for and no if.
  bool read(int instance, store::rules::Rules::Written& out) const;

  const Workspace& workspace_;
  Findings& findings_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULELANGUAGE_HPP
