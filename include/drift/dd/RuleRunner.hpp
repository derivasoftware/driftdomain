#ifndef DRIFTDOMAIN_DD_RULERUNNER_HPP
#define DRIFTDOMAIN_DD_RULERUNNER_HPP

#include <set>
#include <string>

#include "drift/dd/Findings.hpp"
#include "drift/dd/RuleDecl.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// Every rule of each instance's kind evaluated with the instance as context: one that does not hold is a finding,
/// its message filled (or "<name> breaks <rule>"); one that reads an absent is skipped.
class RuleRunner {
 public:
  RuleRunner(const Workspace& workspace, Findings& findings, std::set<std::string>& inProgress)
      : workspace_(workspace), findings_(findings), inProgress_(inProgress) {}

  void run();

 private:
  void rule(int instance, const RuleDecl& rule);

  const Workspace& workspace_;
  Findings& findings_;
  std::set<std::string>& inProgress_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULERUNNER_HPP
