#include "drift/dd/RuleViews.hpp"

#include <algorithm>

#include "drift/dd/CheckText.hpp"
#include "drift/dd/Codes.hpp"
#include "drift/dd/RuleDecl.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/ScenePlacer.hpp"

namespace drift {
namespace dd {

using drift::core::scene::BreachView;
using drift::core::scene::RuleReach;
using drift::core::scene::RuleView;

RuleViews::RuleViews(const Json& ir) {
  const Lineage lineage(ir);
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    checks(domain, lineage);
    for (const char* list : {"entities", "traits"})
      for (const Json& declared : SceneFacts::list(domain, list)) members(domain, declared, lineage);
  }
}

void RuleViews::add(const RuleView& rule, const std::string& code) {
  rules_.push_back(rule);
  codes_.push_back(code);
}

void RuleViews::checks(const Json& domain, const Lineage& lineage) {
  const std::string name = SceneFacts::text(domain, "name");
  const auto unit = [&](const std::string& kind) { return kind.find(':') == std::string::npos ? ScenePlacer::id(name, kind) : kind; };
  int n = 0;
  for (const Json& check : SceneFacts::list(domain, "checks")) {
    RuleView r;
    r.id = name + ":" + SceneFacts::text(check, "code") + "#" + std::to_string(++n);
    r.kind = "rule";
    r.name = SceneFacts::text(check, "code");
    r.title = SceneFacts::text(check, "message");
    r.lines = CheckText::lines(check);
    r.level = level(domain, SceneFacts::text(check, "severity"));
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
    add(r, r.name);
  }
}

void RuleViews::members(const Json& domain, const Json& declared, const Lineage& lineage) {
  const std::string name = SceneFacts::text(domain, "name");
  const std::string kind = SceneFacts::text(declared, "name");
  const std::string unit = ScenePlacer::id(name, kind);
  int n = 0;
  const auto each = [&](const Json& holder, const std::string& member) {
    for (const Json& rule : SceneFacts::list(holder, "rules")) {
      RuleView r;
      const std::string own = SceneFacts::text(rule, "name");
      r.id = ScenePlacer::row(unit, "rule", own) + "#" + std::to_string(++n);
      r.kind = "rule";
      r.name = member.empty() ? own : member + "." + own;
      r.title = SceneFacts::text(rule, "message");
      if (rule.contains("expr")) r.lines.emplace_back("holds", CheckText::expression(rule.at("expr")));
      if (rule.contains("message")) r.lines.emplace_back("message", r.title);
      r.level = level(domain, SceneFacts::text(rule, "severity"));
      r.held = true;
      place(rule, r);
      r.covers = {unit};
      const std::size_t dot = kind.rfind('.');
      r.scope = dot == std::string::npos ? name : ScenePlacer::id(name, kind.substr(0, dot));
      r.applies = reach({unit}, lineage);
      RuleDecl decl;  // its findings' code, as the engine composes it
      decl.name = own;
      decl.code = SceneFacts::text(rule, "code");
      decl.severity = SceneFacts::text(rule, "severity");
      decl.owner = kind;
      add(r, Codes::ofRule(decl));
    }
  };
  for (const char* list : {"attributes", "refs"})
    for (const Json& member : SceneFacts::list(declared, list)) each(member, SceneFacts::text(member, "name"));
  each(declared, "");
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
    b.witness = {{"message", f.message}};
    b.file = f.location.file;
    b.line = f.location.line;
    rule->breaches.push_back(b);
  }
}

RuleView* RuleViews::of(const std::string& code, const std::string& node) {
  RuleView* first = nullptr;
  for (std::size_t i = 0; i < rules_.size(); ++i) {
    if (codes_[i] != code) continue;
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
