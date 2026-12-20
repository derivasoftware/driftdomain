#include "drift/dd/DomainMeaning.hpp"

#include "drift/dd/DomainHints.hpp"

#include <algorithm>
#include <optional>
#include <set>

#include "drift/dd/Json.hpp"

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
  for (DomainChange& c : out) c.verdict = verdict(before, after, pairs, c);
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

Verdict DomainMeaning::verdict(const FactBase& before, const FactBase& after,
                               const drift::core::delta::Correspondence& pairs, const DomainChange& c) {
  static const std::set<std::string> told = {"words", "notation", "palette", "drawn"};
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
  // a ref's marks alone, ordered (DS-1044) and derived (DS-1084): how the facts know it, no instance it holds changed
  static const std::set<std::string> marks = {"ordered", "derived"};
  if (c.kind == "ref" && std::all_of(semantic.begin(), semantic.end(), [](const std::string& f) { return marks.count(f) > 0; }))
    return Verdict::Neutral;
  if ((c.kind == "entity" || c.kind == "trait") && kept(before, after, pairs, c)) return Verdict::Neutral;
  return Verdict::Breaking;
}

bool DomainMeaning::kept(const FactBase& before, const FactBase& after, const drift::core::delta::Correspondence& pairs,
                         const DomainChange& c) {
  static const std::set<std::string> hierarchy = {"kind", "parent", "traits", "module", "enums"};
  const std::uint32_t was = before.entityOf(c.key);
  const std::uint32_t is = after.entityOf(c.key);
  if (was == FactBase::none() || is == FactBase::none()) return false;
  const bool wasTrait = before.kindName(before.kindOf(was)) == "trait";
  for (const std::string& f : c.fields) {
    if (hierarchy.count(f) || (f == "abstract" && wasTrait)) continue;  // a trait had no instance to refuse
    if (prose(before, after, c.kind, f)) continue;
    return false;  // another semantic field changed too: judged as before
  }
  // enums: only an empty list going or coming (a trait's, gone when it became an entity)
  auto empty = [](const std::optional<std::string_view>& v) { return !v || v->empty() || *v == "[]"; };
  if (before.valueOf(was, "enums") != after.valueOf(is, "enums") &&
      !(empty(before.valueOf(was, "enums")) && empty(after.valueOf(is, "enums"))))
    return false;
  // module: the block it is written in, which its key already names: where, not what
  const std::string_view kindBefore = before.kindName(before.kindOf(was));
  const std::string_view kindAfter = after.kindName(after.kindOf(is));
  if (kindBefore == "entity" && kindAfter == "trait") {
    const auto abstract = before.valueOf(was, "abstract");
    if (!(abstract && *abstract == "true")) return false;  // its instances are refused
  }
  const std::set<std::string> is_ = closure(after, c.key);
  for (const std::string& k : closure(before, c.key)) {
    const auto followed = pairs.followed(k);  // its pair's key, or its merge's
    if (!is_.count(followed ? std::string(*followed) : k)) return false;  // it is no longer something it was: a ref to that refuses it
  }
  const std::map<std::string, bool> had = members(before, c.key);
  for (const auto& [name, required] : members(after, c.key))
    if (required && !(had.count(name) && had.at(name))) return false;  // a required member gained
  return true;
}

std::set<std::string> DomainMeaning::closure(const FactBase& facts, const std::string& key) {
  const std::string domain = key.substr(0, key.find(':'));
  const std::uint32_t inherits = facts.relationKindNamed("inherits");
  std::set<std::string> out;
  std::vector<std::string> todo = {key};
  while (!todo.empty()) {
    const std::string k = todo.back();
    todo.pop_back();
    const std::uint32_t e = facts.entityOf(k);
    if (e == FactBase::none()) continue;
    std::vector<std::string> up;
    if (inherits != FactBase::none())
      for (const std::uint32_t row : facts.outgoing(inherits, k)) up.emplace_back(facts.to(row));
    if (const auto traits = facts.valueOf(e, "traits")) {
      const Json list = Json::parse(*traits, nullptr, false);
      if (list.is_array())
        for (const Json& t : list)
          if (t.is_string()) {
            const std::string name = t.get<std::string>();
            up.push_back(name.find(':') == std::string::npos ? domain + ":" + name : name);
          }
    }
    for (const std::string& u : up)
      if (out.insert(u).second) todo.push_back(u);
  }
  return out;
}

std::map<std::string, bool> DomainMeaning::members(const FactBase& facts, const std::string& key) {
  std::set<std::string> owners = closure(facts, key);
  owners.insert(key);
  std::map<std::string, bool> out;
  for (std::uint32_t row = 0; row < facts.entities(); ++row) {
    const std::string_view kind = facts.kindName(facts.kindOf(row));
    if ((kind != "attribute" && kind != "ref") || !owners.count(std::string(facts.parentKey(row)))) continue;
    const std::string k(facts.key(row));
    const std::string name = k.substr(k.rfind('.') + 1);
    out[name] = out[name] || required(facts, k, std::string(kind));
  }
  return out;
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
