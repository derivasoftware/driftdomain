#include "drift/dd/RuleLanguage.hpp"

#include <map>
#include <string>

#include "drift/dd/RuleTables.hpp"
#include "drift/dd/store/rules/ClauseLines.hpp"
#include "drift/dd/store/rules/TableValues.hpp"
#include "drift/dd/store/rules/TableFacts.hpp"

namespace drift {
namespace dd {

void RuleLanguage::run() {
  std::vector<store::rules::Written> written;
  std::map<std::string, int> about;  // the formula's id -> its instance
  // each instance by its name, the first of a name: the one TableFacts reads by that name, so a finding is placed on the
  // instance the rule bound (DS-1016)
  std::map<std::string, int> named;
  for (int i = 0; i < workspace_.count(); ++i) {
    named.emplace(workspace_.instance(i).name, i);
    store::rules::Written w;
    if (!read(i, w)) continue;
    about.emplace(w.id, i);
    written.push_back(std::move(w));
  }
  if (written.empty()) return;
  const store::rules::Tables tables = RuleTables::of(workspace_);
  const store::rules::TableFacts facts(tables);
  const store::rules::Rules rules(facts, written);
  for (const store::rules::RuleFinding& f : rules.findings()) {
    const Instance& subject = workspace_.instance(about.at(f.subject));
    if (!f.place.file.empty()) {  // on the part it is about, where the clause lines say it is written (DS-1019)
      drift::core::finding::Location at;
      at.file = f.place.file;
      at.line = f.place.line;
      findings_.emitAt(f.code, subject, at, f.message);
      continue;
    }
    const auto placed = named.find(f.at);
    findings_.emitAt(f.code, subject, placed == named.end() ? subject : workspace_.instance(placed->second), f.message);
  }
}

bool RuleLanguage::read(int instance, store::rules::Written& out) const {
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
      for (const Json& p : value->second) out.parameters.push_back(store::rules::TableValues::text(p));
    } else {
      out.clauses[a.clause] = store::rules::TableValues::text(value->second);
    }
  }
  out.lines = store::rules::ClauseLines::of(in.clauses);
  out.id = in.name;
  out.rule = rule;
  return rule || definition;
}

}  // namespace dd
}  // namespace drift
