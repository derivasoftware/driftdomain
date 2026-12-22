#include "drift/dd/KindReader.hpp"

#include <set>

#include "drift/dd/CheckClauses.hpp"
#include "drift/dd/DrawnReader.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

Expressions KindReader::expressions(const SyntaxTree& tree, const Scope& scope, const std::vector<std::string>& bound,
                                    bool self) const {
  return Expressions(tree, names_, scope, bound, self, &refused_);
}

Json KindReader::entity(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const TSNode base = SyntaxTree::field(node, "base");
  Json out = Json::object();
  out["name"] = scope.canonical(tree.text(SyntaxTree::field(node, "name")));
  out["parent"] = SyntaxTree::absent(base) ? std::string("static") : names_.resolve(tree.text(base), "entity", scope);
  out["traits"] =
      each(node, "uses_trait", [&](TSNode t) { return names_.resolve(tree.text(SyntaxTree::field(t, "trait")), "trait", scope); });
  if (!scope.modules().empty()) out["module"] = scope.modules();               // the modules it sits in, outermost first
  if (!SyntaxTree::absent(SyntaxTree::field(node, "concept"))) out["concept"] = true;  // a main concept of the domain (DS-1376)
  for (const TSNode line : SyntaxTree::named(node, {"tagged"}))  // the semantic groups it is in, as written (DS-1376)
    for (const TSNode tag : SyntaxTree::fields(line, "tag")) out["tags"].push_back(tree.text(tag));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "abstract"))) out["abstract"] = true;  // no instance is of it (DS-974)
  if (!SyntaxTree::absent(SyntaxTree::field(node, "top"))) out["top"] = true;  // PROVISIONAL: it may stand outside any container
  if (!SyntaxTree::absent(SyntaxTree::field(node, "meaning"))) out["meaning"] = tree.meaning(SyntaxTree::field(node, "meaning"));
  const std::vector<TSNode> pattern = SyntaxTree::named(node, {"name_rule"});
  if (!pattern.empty()) out["name_pattern"] = tree.string(SyntaxTree::field(pattern[0], "pattern"));
  const std::vector<TSNode> revision = SyntaxTree::named(node, {"revision_rule"});  // DS-961
  if (!revision.empty()) out["revision"] = tree.string(SyntaxTree::field(revision[0], "pattern"));
  out["attributes"] = each(node, "attribute", [&](TSNode n) { return attribute(tree, n, scope); });
  out["refs"] = each(node, "ref", [&](TSNode n) { return ref(tree, n, scope); });
  const std::string name = out["name"];
  out["rules"] = each(node, "rule", [&](TSNode n) { return rule(tree, n, scope, name, 1); });
  const Json drawn = DrawnReader::block(tree, node, name);  // how its instances are drawn in its tool (DS-1353)
  if (!drawn.is_null()) out["drawn"] = drawn;
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  return out;
}

Json KindReader::trait(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  Json out = Json::object();
  out["name"] = tree.text(SyntaxTree::field(node, "name"));
  out["enums"] = each(node, "enum", [&](TSNode n) { return enumeration(tree, n); });
  out["attributes"] = each(node, "attribute", [&](TSNode n) { return attribute(tree, n, scope); });
  // a trait's refs: declared once, on the trait; every entity using it has them (an inverse gathers all)
  if (!SyntaxTree::named(node, {"ref"}).empty()) out["refs"] = each(node, "ref", [&](TSNode n) { return ref(tree, n, scope); });
  out["transitions"] = each(node, "transitions", [&](TSNode n) { return transitions(tree, n); });
  out["rules"] = each(node, "rule", [&](TSNode n) { return rule(tree, n, scope, "", 1); });
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  return out;
}

Json KindReader::enumeration(const SyntaxTree& tree, TSNode node) const {
  const TSNode family = SyntaxTree::field(node, "family");
  Json values = Json::array();
  std::string name;
  for (const TSNode n : SyntaxTree::named(node, {"name"})) {
    if (!SyntaxTree::absent(family) && ts_node_eq(n, family)) continue;
    if (name.empty())
      name = tree.text(n);
    else
      values.push_back(tree.text(n));
  }
  Json out = Json::object({{"name", name}, {"values", values}});
  if (!SyntaxTree::absent(family)) out["family"] = tree.text(family);  // PROVISIONAL: its field type family
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  return out;
}

Json KindReader::transitions(const SyntaxTree& tree, TSNode node) const {
  Json edges = Json::array();
  for (const TSNode chain : SyntaxTree::named(node, {"chain"})) {
    const std::vector<TSNode> states = SyntaxTree::named(chain, {"name"});
    for (std::size_t i = 0; i + 1 < states.size(); ++i) edges.push_back(Json::array({tree.text(states[i]), tree.text(states[i + 1])}));
  }
  return Json::object({{"attribute", tree.text(SyntaxTree::field(node, "attribute"))}, {"edges", edges}});
}

std::string KindReader::typeText(const SyntaxTree& tree, TSNode node) const {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  const std::vector<TSNode> args = SyntaxTree::named(node, {"type"});
  if (args.empty()) return name;
  std::string inside;
  for (const TSNode arg : args) inside += (inside.empty() ? "" : ", ") + typeText(tree, arg);
  return name + "<" + inside + ">";
}

// a type with arguments as written; an enum, by its name through the modules, by its full path or by its own name;
// else as written. A full path resolves to itself, so it is an enum because the modules declare it so (DS-1159)
std::pair<Json, bool> KindReader::type(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  const bool optional = !SyntaxTree::absent(SyntaxTree::field(node, "optional"));
  if (!SyntaxTree::named(node, {"type"}).empty()) return {typeText(tree, node), optional};
  if (names_.declares(name, "enum", scope) || names_.enumNames().count(name))
    return {Json::object({{"enum", names_.resolve(name, "enum", scope)}}), optional};
  return {name, optional};
}

Json KindReader::attribute(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  const auto typed = type(tree, SyntaxTree::field(node, "type"), scope);
  Json out = Json::object({{"name", name}, {"type", typed.first}, {"optional", typed.second}});
  std::set<std::string> modifiers;
  for (const TSNode m : SyntaxTree::fields(node, "modifier")) modifiers.insert(tree.text(m));
  if (modifiers.count("syntax") || modifiers.count("derived"))
    out["source"] = modifiers.count("syntax") ? "syntax" : "derived";  // PROVISIONAL; absent: written
  if (!SyntaxTree::absent(SyntaxTree::field(node, "clause"))) out["clause"] = clause(tree, node);
  if (modifiers.count("identity")) out["identity"] = true;
  if (modifiers.count("held")) out["held"] = true;  // PROVISIONAL (DS-962): absent: not held
  if (!SyntaxTree::absent(SyntaxTree::field(node, "meaning"))) out["meaning"] = tree.meaning(SyntaxTree::field(node, "meaning"));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "default"))) out["default"] = defaultOf(tree, SyntaxTree::field(node, "default"));
  out["rules"] = rulesOf(tree, node, scope, name);
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  return out;
}

// `syntax(<clause>)`: the clause of the rule language its text is read as (DS-960); a name that is none does not read
std::string KindReader::clause(const SyntaxTree& tree, TSNode node) const {
  static const std::set<std::string> kProductions = {"for", "where", "holds", "never", "if", "parameters"};
  const TSNode named = SyntaxTree::field(node, "clause");
  const std::string written = tree.text(named);
  if (!kProductions.count(written))
    throw ReadError(tree.place(named) + ": syntax(" + written + ") names no clause of the rule language: for, where, holds, never, if or parameters");
  return written;
}

// `= []` or `= [a, b]`: a collection's, its members literals; `= {}` or `= { a: 1 }`: a map's; else one literal
Json KindReader::defaultOf(const SyntaxTree& tree, TSNode node) const {
  const std::string t = SyntaxTree::type(node);
  if (t == "list") {
    Json out = Json::array();
    for (const TSNode child : SyntaxTree::kids(node)) out.push_back(tree.literal(child));
    return out;
  }
  if (t != "map") return tree.literal(node);
  Json out = Json::object();
  const std::vector<TSNode> keys = SyntaxTree::fields(node, "key");
  const std::vector<TSNode> values = SyntaxTree::fields(node, "value");
  for (std::size_t i = 0; i < keys.size() && i < values.size(); ++i) out[tree.key(keys[i])] = tree.literal(values[i]);
  return out;
}

Json KindReader::ref(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const TSNode multiplicity = SyntaxTree::field(node, "multiplicity");
  const Json low = tree.number(SyntaxTree::field(multiplicity, "min"));
  const TSNode high = SyntaxTree::field(multiplicity, "max");
  const TSNode base = SyntaxTree::field(node, "base");
  Json out = Json::object();
  out["name"] = tree.text(SyntaxTree::field(node, "name"));
  out["target"] = target(tree, SyntaxTree::field(node, "target"), scope);
  out["min"] = low;
  out["max"] = SyntaxTree::absent(high) ? low : (tree.text(high) == "*" ? Json(nullptr) : tree.number(high));
  out["base"] = SyntaxTree::absent(base) ? std::string("about") : tree.text(base);
  if (!SyntaxTree::absent(SyntaxTree::field(node, "ordered"))) out["ordered"] = true;  // DS-1044
  if (!SyntaxTree::absent(SyntaxTree::field(node, "derived"))) out["derived"] = true;  // DS-1084
  if (!SyntaxTree::absent(SyntaxTree::field(node, "inverse"))) out["inverse"] = tree.text(SyntaxTree::field(node, "inverse"));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "meaning"))) out["meaning"] = tree.meaning(SyntaxTree::field(node, "meaning"));
  out["rules"] = rulesOf(tree, node, scope, out["name"].get<std::string>());
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  return out;
}

Json KindReader::target(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const std::string t = SyntaxTree::type(node);
  if (t == "any_kind") return "*";
  if (t == "union") {
    Json out = Json::array();
    for (const TSNode kind : SyntaxTree::kids(node)) out.push_back(target(tree, kind, scope));
    return out;
  }
  const std::string written = tree.text(node);
  const std::string entity = names_.resolve(written, "entity", scope);
  return entity != written ? entity : names_.resolve(written, "trait", scope);
}

Json KindReader::rulesOf(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& owner) const {
  Json out = Json::array();
  const std::vector<TSNode> block = SyntaxTree::named(node, {"rule_block"});
  if (block.empty()) return out;
  int index = 0;
  for (const TSNode r : SyntaxTree::named(block[0], {"rule"})) out.push_back(rule(tree, r, scope, owner, ++index));
  return out;
}

Json KindReader::rule(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& owner, int index) const {
  const Expressions exprs = expressions(tree, scope);
  const TSNode when = SyntaxTree::field(node, "when");
  const Json expr = SyntaxTree::absent(when)
                        ? exprs.of(SyntaxTree::field(node, "expression"))
                        : Json::object({{"op", "implies"}, {"l", exprs.of(when)}, {"r", exprs.of(SyntaxTree::field(node, "then"))}});
  const TSNode name = SyntaxTree::field(node, "name");
  const TSNode severity = SyntaxTree::field(node, "severity");
  Json out = Json::object();
  if (!SyntaxTree::absent(name))
    out["name"] = tree.text(name);
  else if (expr.contains("call"))
    out["name"] = expr["call"];  // an unnamed rule that is a call is named after it: no-cycle(refines)
  else
    out["name"] = (owner.empty() ? std::string("rule") : owner) + "-" + std::to_string(index);
  out["severity"] = SyntaxTree::absent(severity) ? std::string("error") : tree.text(severity);
  out["expr"] = expr;
  if (!SyntaxTree::absent(SyntaxTree::field(node, "message"))) out["message"] = tree.string(SyntaxTree::field(node, "message"));
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  if (tree.clauses()) out["clauses"] = CheckClauses::ofRule(tree, node);  // as its file writes them (DS-1375)
  return out;
}

}  // namespace dd
}  // namespace drift
