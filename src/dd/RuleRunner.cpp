#include "drift/dd/RuleRunner.hpp"

#include "drift/dd/Absent.hpp"
#include "drift/dd/Codes.hpp"
#include "drift/dd/Evaluator.hpp"
#include "drift/dd/Template.hpp"

namespace drift {
namespace dd {

void RuleRunner::run() {
  for (int i = 0; i < workspace_.count(); ++i) {
    const Instance& in = workspace_.instance(i);
    if (in.kind < 0) continue;
    for (const int r : workspace_.model().kind(in.kind).rules) rule(i, workspace_.model().rule(r));
  }
}

void RuleRunner::rule(int instance, const RuleDecl& rule) {
  Evaluator ev(workspace_, inProgress_);
  ev.self = instance;
  try {
    if (ev.eval(rule.expr).holds()) return;
  } catch (const Absent&) {
    return;
  }
  const Instance& in = workspace_.instance(instance);
  const int domain = rule.domain >= 0 ? rule.domain : in.domain;
  const std::string word = rule.name.empty() ? rule.code : rule.name;
  const std::string message = rule.hasMessage ? Template(ev).fill(rule.message, domain, instance) : workspace_.display(instance, domain) + " breaks " + word;
  findings_.emit(Codes::ofRule(rule), in, message);
}

}  // namespace dd
}  // namespace drift
