#include "drift/dd/RuleViews.hpp"

#include <algorithm>

#include "drift/dd/CheckText.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/ScenePlacer.hpp"

namespace drift {
namespace dd {

using drift::core::scene::BreachView;
using drift::core::scene::RuleReach;
using drift::core::scene::RuleView;

RuleViews::RuleViews(const Json& ir, bool run) {
  const Lineage lineage(ir);
  const std::vector<DecidedRule> decided = DesignRules::decided(ir);
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    for (const DecidedRule& one : decided) rule(one, SceneFacts::text(domain, "name"));
    checks(domain, lineage, run);
    told(domain, run);
  }
}

void RuleViews::rule(const DecidedRule& decided, const std::string& domain) {
  const auto here = [&](const std::string& id) { return id.compare(0, domain.size() + 1, domain + ":") == 0; };
  const bool own = decided.domain == domain;
  RuleView r;
  for (const std::string& box : decided.speaks)
    if (here(box)) {
      r.applies.push_back({box, ""});
      r.covers.push_back(box);
    }
  if (!own && r.applies.empty()) return;  // another domain's, or the metadomain's with nothing here to speak of
  const std::string name = SceneFacts::text(decided.written, "name");
  r.id = domain + ":rule:" + (own ? "" : decided.domain + ".") + name;
  r.kind = "rule";
  r.name = name;
  r.title = SceneFacts::text(decided.written, "title");
  r.scope = domain;
  for (const Json& m : SceneFacts::list(decided.written, "modules")) r.scope += (r.scope == domain ? ":" : ".") + m.get<std::string>();
  r.level = SceneFacts::text(decided.written, "severity") == "warning" ? "warning" : "error";
  r.lines.emplace_back("severity", r.level);  // a rule that writes none is an error (REQ-01828-1)
  for (const Json& clause : SceneFacts::list(decided.written, "clauses")) r.lines.emplace_back(clause.at(0).get<std::string>(), clause.at(1).get<std::string>());
  r.decided = decided.decided;
  place(decided.written, r);
  if (!own) r.file = decided.domain + ":" + r.file;  // no file of the reader's
  for (const DesignBreach& broken : decided.breaches) {
    if (!here(broken.subject) && broken.subject != domain) continue;
    BreachView b;
    b.node = broken.box;
    b.bindings = broken.bindings;
    b.file = broken.location.file;
    b.line = broken.location.line;
    r.breaches.push_back(std::move(b));
  }
  rules_.push_back(std::move(r));
}

RuleView RuleViews::diagnostic(const Json& domain, const Json& code, const std::string& id) {
  RuleView r;
  r.id = id;
  r.kind = "diagnostic";
  r.name = SceneFacts::text(code, "code");
  r.title = SceneFacts::text(code, "meaning");
  const std::string severity = SceneFacts::text(code, "severity");
  r.level = level(domain, severity);
  if (!severity.empty()) r.lines.emplace_back("severity", severity);
  return r;
}

void RuleViews::told(const Json& domain, bool run) {
  const std::string name = SceneFacts::text(domain, "name");
  for (const Json& code : SceneFacts::list(domain, "codes")) {
    const std::string id = name + ":" + SceneFacts::text(code, "code");
    if (std::any_of(rules_.begin(), rules_.end(), [&](const RuleView& r) { return r.id.compare(0, id.size() + 1, id + "#") == 0; })) continue;
    RuleView r = diagnostic(domain, code, id);
    r.decided = run;
    r.state = "the tool tells it";
    r.scope = name;
    if (code.contains("fix")) r.lines.emplace_back("fix", CheckText::expression({{"lit", code.at("fix")}}));
    place(code, r);
    rules_.push_back(std::move(r));
  }
}

void RuleViews::checks(const Json& domain, const Lineage& lineage, bool run) {
  const std::string name = SceneFacts::text(domain, "name");
  const auto unit = [&](const std::string& kind) { return kind.find(':') == std::string::npos ? ScenePlacer::id(name, kind) : kind; };
  int n = 0;
  for (const Json& check : SceneFacts::list(domain, "checks")) {
    Json code = check;  // what its code means and its fix are the code's, written once for all its cases
    for (const Json& declared : SceneFacts::list(domain, "codes"))
      if (SceneFacts::text(declared, "code") == SceneFacts::text(check, "code")) code.update(declared);
    RuleView r = diagnostic(domain, code, name + ":" + SceneFacts::text(check, "code") + "#" + std::to_string(++n));
    r.decided = run;
    for (auto& line : CheckText::lines(check)) r.lines.push_back(std::move(line));
    if (code.contains("fix")) r.lines.emplace_back("fix", CheckText::expression({{"lit", code.at("fix")}}));
    place(check, r);
    std::vector<std::string> bound;  // the kinds of its bindings, those of a group's members among them
    for (const Json& b : SceneFacts::list(check, "for")) {
      const std::string kind = b.contains("cycles") ? SceneFacts::text(b.at("cycles"), "entity") : SceneFacts::text(b, "entity");
      const std::string node = ScenePlacer::id(name, kind);
      if (!kind.empty() && std::find(r.covers.begin(), r.covers.end(), node) == r.covers.end()) r.covers.push_back(node);
      const std::string grouped = b.contains("groups") ? SceneFacts::text(b.at("groups"), "entity") : kind;
      if (!grouped.empty()) bound.push_back(unit(grouped));
    }
    const std::string first = r.covers.empty() ? std::string() : r.covers.front();
    const std::size_t dot = first.rfind('.');
    r.scope = dot == std::string::npos ? name : first.substr(0, dot);
    r.applies = reach(bound, lineage);
    rules_.push_back(r);
  }
}

std::vector<RuleReach> RuleViews::reach(const std::vector<std::string>& bound, const Lineage& lineage) {
  std::vector<RuleReach> out;
  for (const std::string& unit : lineage.units())
    for (const std::string& above : lineage.of(unit)) {
      if (std::find(bound.begin(), bound.end(), above) == bound.end()) continue;
      out.push_back({unit, above == unit ? std::string() : above});
      break;
    }
  return out;
}

std::string RuleViews::level(const Json& domain, const std::string& severity) {
  for (const Json& s : SceneFacts::list(domain, "severities"))
    if (SceneFacts::text(s, "name") == severity && s.contains("editor")) return SceneFacts::text(s, "editor");
  return severity == "error" || severity == "warning" ? severity : "information";
}

void RuleViews::place(const Json& written, RuleView& out_rule) {
  if (!written.contains("location")) return;
  out_rule.file = SceneFacts::text(written.at("location"), "file");
  out_rule.line = written.at("location").value("line", 0);
}

void RuleViews::breach(const std::vector<Reported>& found, const Json& instances) {
  std::map<std::string, std::string> kindOf;  // an instance -> its kind, as the node of its unit
  for (const Json& i : SceneFacts::list(instances, "instances")) {  // a finding names its subject as its kind does: domain:name
    const std::string kind = SceneFacts::text(i, "kind");
    kindOf[kind.substr(0, kind.find(':') + 1) + SceneFacts::text(i, "name")] = kind;
  }
  for (const Reported& reported : found) {
    const drift::core::finding::Finding& f = reported.finding;
    const auto kind = kindOf.find(f.subject);
    const std::string node = kind == kindOf.end() ? std::string() : kind->second;
    RuleView* rule = of(f.code, node);
    if (!rule) continue;
    BreachView b;
    b.node = node;
    b.bindings = {{"subject", f.subject}};
    if (!f.message.empty()) b.witness = {{"", f.message}};  // what the page says of it, in place of what is bound
    b.file = f.location.file;
    b.line = f.location.line;
    rule->breaches.push_back(b);
  }
}

RuleView* RuleViews::of(const std::string& code, const std::string& node) {
  RuleView* first = nullptr;
  for (std::size_t i = 0; i < rules_.size(); ++i) {
    if (rules_[i].kind != "diagnostic" || rules_[i].name != code) continue;
    const std::vector<std::string>& bound = rules_[i].covers;  // a kind it binds counts though the document lacks it
    const std::vector<RuleReach>& on = rules_[i].applies;
    if (std::find(bound.begin(), bound.end(), node) != bound.end() ||
        std::any_of(on.begin(), on.end(), [&](const RuleReach& a) { return a.node == node; }))
      return &rules_[i];
    if (!first) first = &rules_[i];
  }
  return first;
}

const std::vector<RuleView>& RuleViews::rules() const { return rules_; }

}  // namespace dd
}  // namespace drift
