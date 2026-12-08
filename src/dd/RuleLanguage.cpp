#include "drift/dd/RuleLanguage.hpp"

#include <map>
#include <string>

#include "drift/dd/RuleFacts.hpp"

namespace drift {
namespace dd {

void RuleLanguage::run() {
  std::vector<store::rules::Rules::Written> written;
  std::map<std::string, int> about;  // the formula's id -> its instance
  for (int i = 0; i < workspace_.count(); ++i) {
    store::rules::Rules::Written w;
    if (!read(i, w)) continue;
    about.emplace(w.id, i);
    written.push_back(std::move(w));
  }
  if (written.empty()) return;
  const RuleFacts facts(workspace_);
  const store::rules::Rules rules(facts, written);
  for (const store::rules::Finding& f : rules.findings())
    findings_.emit(f.code, workspace_.instance(about.at(f.subject)), f.message);
}

bool RuleLanguage::read(int instance, store::rules::Rules::Written& out) const {
  const Instance& in = workspace_.instance(instance);
  if (in.kind < 0) return false;
  bool rule = false, definition = false;
  for (const AttributeDecl& a : workspace_.model().kind(in.kind).attributes) {
    if (a.clause.empty()) continue;
    rule = rule || a.clause == "for";
    definition = definition || a.clause == "if";
    const auto value = in.values.find(a.name);
    if (value == in.values.end()) continue;
    if (a.clause == "parameters") {
      for (const Json& p : value->second) out.parameters.push_back(RuleFacts::text(p));
    } else {
      out.clauses[a.clause] = RuleFacts::text(value->second);
    }
  }
  out.id = in.name;
  out.rule = rule;
  return rule || definition;
}

}  // namespace dd
}  // namespace drift
