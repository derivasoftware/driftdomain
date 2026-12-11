#include "drift/dd/DomainMeaning.hpp"

#include "drift/dd/DomainHints.hpp"

#include <algorithm>
#include <set>

namespace drift {
namespace dd {

using drift::core::delta::ModelDelta;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;

std::vector<DomainChange> DomainMeaning::of(const FactBase& before, const FactBase& after, const ModelDelta& delta) {
  return of(before, after, delta, drift::core::delta::Correspondence({}, {}, {}));
}

std::vector<DomainChange> DomainMeaning::of(const FactBase& before, const FactBase& after, const ModelDelta& delta,
                                            const drift::core::delta::Correspondence& pairs) {
  std::vector<DomainChange> out;
  const std::set<std::string> added(delta.added.begin(), delta.added.end());
  std::set<std::string> moved;  // the keys a pair of the ladder reads as one change: removed before, added after
  for (const auto& p : pairs.pairs())
    if (p.before != p.after && added.count(p.after) &&
        std::find(delta.removed.begin(), delta.removed.end(), p.before) != delta.removed.end()) {
      DomainChange c = change(p.after, kindOf(after, p.after), "moved", {});
      c.from = p.before;
      c.rule = std::string(p.ruleName());
      out.push_back(c);
      moved.insert(p.before);
      moved.insert(p.after);
    }
  // a merge (DS-1064): members of several kinds moved up to one they derive from, each read as its own move
  for (const auto& m : pairs.merges())
    for (const std::string& to : m.after) {
      if (!added.count(to)) continue;
      for (const std::string& from : m.before) {
        if (std::find(delta.removed.begin(), delta.removed.end(), from) == delta.removed.end()) continue;
        DomainChange c = change(to, kindOf(after, to), "moved", {});
        c.from = from;
        c.rule = std::string(m.ruleName());
        out.push_back(c);
        moved.insert(from);
        moved.insert(to);
      }
    }
  for (const std::string& key : delta.added)
    if (!moved.count(key)) out.push_back(change(key, kindOf(after, key), "added", {}));
  for (const std::string& key : delta.removed)
    if (!moved.count(key)) out.push_back(change(key, kindOf(before, key), "removed", {}));
  for (const auto& c : delta.changed) out.push_back(change(c.key, c.kind, "changed", c.fields));
  for (DomainChange& c : out) c.verdict = verdict(before, after, c);
  std::sort(out.begin(), out.end(), [](const DomainChange& a, const DomainChange& b) { return a.key < b.key; });
  return out;
}

const char* DomainMeaning::name(Verdict verdict) {
  switch (verdict) {
    case Verdict::Breaking: return "breaking";
    case Verdict::Checks: return "checks";
    case Verdict::Neutral: return "neutral";
    case Verdict::Cosmetic: return "cosmetic";
  }
  return "neutral";
}

DomainChange DomainMeaning::change(const std::string& key, const std::string& kind, const std::string& how,
                                   std::vector<std::string> fields) {
  DomainChange out;
  out.key = key;
  out.kind = kind;
  out.change = how;
  out.fields = std::move(fields);
  if (kind == "check" || kind == "code") {  // keyed d:check:<code>, d:code:<code>, told apart as <code>#2
    const std::string::size_type at = key.find(":" + kind + ":");
    out.code = key.substr(at + kind.size() + 2);
    out.code = out.code.substr(0, out.code.find('#'));
  }
  return out;
}

Verdict DomainMeaning::verdict(const FactBase& before, const FactBase& after, const DomainChange& c) {
  static const std::set<std::string> told = {"words", "notation", "palette"};
  static const std::set<std::string> reported = {"check", "rule", "transition", "code"};
  static const std::set<std::string> declared = {"entity", "trait", "attribute", "ref", "enum", "type"};
  if (told.count(c.kind)) return Verdict::Cosmetic;
  if (c.change == "added") {
    if (reported.count(c.kind)) return Verdict::Checks;
    return (c.kind == "attribute" || c.kind == "ref") && required(after, c.key, c.kind) ? Verdict::Breaking : Verdict::Neutral;
  }
  if (c.change == "removed") return declared.count(c.kind) ? Verdict::Breaking : Verdict::Neutral;
  if (c.change == "moved") {
    if (told.count(c.kind) || !declared.count(c.kind)) return reported.count(c.kind) ? Verdict::Checks : Verdict::Neutral;
    return (c.kind == "attribute" || c.kind == "ref") && lifted(before, after, c.from, c.key) ? Verdict::Neutral
                                                                                             : Verdict::Breaking;
  }
  std::vector<std::string> semantic;
  for (const std::string& f : c.fields)
    if (f == "kind" || f == "parent" || !prose(before, after, c.kind, f)) semantic.push_back(f);
  if (semantic.empty()) return Verdict::Cosmetic;
  if (reported.count(c.kind)) return Verdict::Checks;
  if (!declared.count(c.kind)) return Verdict::Neutral;  // the domain itself (what it uses), a relation
  if (semantic == std::vector<std::string>{"ordered"}) return Verdict::Neutral;
  return Verdict::Breaking;
}

bool DomainMeaning::prose(const FactBase& before, const FactBase& after, const std::string& kind, const std::string& field) {
  for (const FactBase* facts : {&after, &before}) {
    const std::uint32_t f = facts->fieldNamed(kind, field);
    if (f != FactBase::none()) return facts->classOf(f) == FieldClass::Prose;
  }
  return false;
}

bool DomainMeaning::required(const FactBase& facts, const std::string& key, const std::string& kind) {
  const std::uint32_t e = facts.entityOf(key);
  if (kind == "ref") {
    const auto min = facts.valueOf(e, "min");
    return min && *min != "0";
  }
  // held or not: a held one still refuses an instance nothing above writes it for (DS-1061); which, MeaningCount says
  const auto optional = facts.valueOf(e, "optional");
  return !(optional && *optional == "true") && !facts.valueOf(e, "default");
}

bool DomainMeaning::lifted(const FactBase& before, const FactBase& after, const std::string& from, const std::string& to) {
  return DomainHints(after).inheritsFrom(before.parentKey(before.entityOf(from)), after.parentKey(after.entityOf(to)));
}

std::string DomainMeaning::kindOf(const FactBase& facts, const std::string& key) {
  const std::uint32_t e = facts.entityOf(key);
  return e == FactBase::none() ? std::string() : std::string(facts.kindName(facts.kindOf(e)));
}

}  // namespace dd
}  // namespace drift
