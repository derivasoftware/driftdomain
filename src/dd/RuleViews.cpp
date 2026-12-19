#include "drift/dd/RuleViews.hpp"

#include <algorithm>

#include "drift/dd/CheckText.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/ScenePlacer.hpp"

namespace drift {
namespace dd {

using drift::core::scene::BreachView;
using drift::core::scene::RuleView;

RuleViews::RuleViews(const Json& ir) {
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    const std::string name = SceneFacts::text(domain, "name");
    int n = 0;
    for (const Json& check : SceneFacts::list(domain, "checks")) {
      RuleView r;
      r.id = name + ":" + SceneFacts::text(check, "code") + "#" + std::to_string(++n);
      r.kind = "rule";
      r.name = SceneFacts::text(check, "code");
      r.title = SceneFacts::text(check, "message");
      r.lines = CheckText::lines(check);
      if (check.contains("location")) {  // where the check is written, as the document says (DS-1328)
        r.file = SceneFacts::text(check.at("location"), "file");
        r.line = check.at("location").value("line", 0);
      }
      for (const Json& b : SceneFacts::list(check, "for")) {
        const std::string kind = b.contains("cycles") ? SceneFacts::text(b.at("cycles"), "entity") : SceneFacts::text(b, "entity");
        const std::string node = ScenePlacer::id(name, kind);
        if (!kind.empty() && std::find(r.covers.begin(), r.covers.end(), node) == r.covers.end()) r.covers.push_back(node);
      }
      const std::string first = r.covers.empty() ? std::string() : r.covers.front();
      const std::size_t dot = first.rfind('.');
      r.scope = dot == std::string::npos ? name : first.substr(0, dot);
      rules_.push_back(r);
    }
  }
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
  for (RuleView& r : rules_) {
    if (r.name != code) continue;
    if (std::find(r.covers.begin(), r.covers.end(), node) != r.covers.end()) return &r;
    if (!first) first = &r;
  }
  return first;
}

const std::vector<RuleView>& RuleViews::rules() const { return rules_; }

}  // namespace dd
}  // namespace drift
