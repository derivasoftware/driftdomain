#include "drift/dd/DiagnosticLogic.hpp"

#include <algorithm>
#include <functional>

#include "drift/dd/Expressions.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

DiagnosticLogic::DiagnosticLogic(const std::vector<SyntaxTree>& trees, const Names& names) : trees_(trees), names_(names) {}

void DiagnosticLogic::index() {
  if (indexed_) return;
  indexed_ = true;
  const std::function<void(const SyntaxTree&, TSNode, const Scope&)> declared = [&](const SyntaxTree& tree, TSNode node, const Scope& scope) {
    for (const TSNode item : SyntaxTree::named(node)) {
      const std::string type = SyntaxTree::type(item);
      const std::string name = SyntaxTree::absent(SyntaxTree::field(item, "name")) ? "" : tree.text(SyntaxTree::field(item, "name"));
      if (type == "module") declared(tree, item, scope.within(name));
      if (type == "definition") definitions_.emplace(scope.domain() + ":" + name, DefinedRelation{&tree, item, scope});
      if (type != "entity" && type != "trait") continue;
      const std::string owner = scope.canonical(name);
      if (type == "entity" && !SyntaxTree::absent(SyntaxTree::field(item, "base")))
        parents_[owner] = names_.resolve(tree.text(SyntaxTree::field(item, "base")), "entity", scope);
      for (const TSNode ref : SyntaxTree::named(item, {"ref"})) {
        const TSNode target = SyntaxTree::field(ref, "target");
        const std::string to = SyntaxTree::type(target) == "union" || SyntaxTree::type(target) == "any_kind"
                                   ? std::string()
                                   : names_.resolve(tree.text(target), "entity", scope);
        relations_[tree.text(SyntaxTree::field(ref, "name"))].emplace(type == "entity" ? owner : "", to);
        const TSNode inverse = SyntaxTree::field(ref, "inverse");
        if (!SyntaxTree::absent(inverse)) relations_[tree.text(inverse)].emplace(to, type == "entity" ? owner : "");
      }
    }
  };
  for (const SyntaxTree& tree : trees_)
    for (const TSNode domain : SyntaxTree::named(tree.root(), {"domain"}))
      declared(tree, domain, Scope(tree.text(SyntaxTree::field(domain, "name")), {}));
}

void DiagnosticLogic::read(const SyntaxTree& tree, TSNode node, const Scope& scope, Json& out, std::vector<std::string>& out_bound) {
  index();
  const LogicReading at{tree, scope, ""};
  Kinds kinds;
  for (const Json& b : out["for"]) {
    std::string kind = b.value("entity", std::string());
    if (b.contains("in") && b["in"].contains("path") && b["in"]["path"].size() == 2) {
      const auto of = kinds.find(b["in"]["path"][0].get<std::string>());
      if (of != kinds.end()) kind = target(of->second, b["in"]["path"][1].get<std::string>());
    }
    kinds[b["var"].get<std::string>()] = kind;
  }
  std::vector<TSNode> where;
  std::vector<TSNode> claim;
  std::string mode;
  std::set<std::string> said;  // the names what the finding says reads: a claim's variable among them is told of each answer
  for (const TSNode child : SyntaxTree::named(node)) {
    const std::string type = SyntaxTree::type(child);
    if (type == "rule_where") where = literals(child);
    if (type == "rule_holds" || type == "rule_never") {
      claim = literals(child);
      mode = type.substr(5);
    }
    if (type == "value_entry") SyntaxTree::walk(child, [&](TSNode n) { if (SyntaxTree::type(n) == "name") said.insert(tree.text(n)); });
  }
  for (const char* clause : {"subject", "place", "binds"})
    for (const TSNode read : SyntaxTree::fields(node, clause))
      SyntaxTree::walk(read, [&](TSNode n) { if (SyntaxTree::type(n) == "name") said.insert(tree.text(n)); });
  if (!SyntaxTree::absent(SyntaxTree::field(node, "message"))) {
    const std::string message = tree.string(SyntaxTree::field(node, "message"));
    for (std::size_t open = message.find('{'); open != std::string::npos; open = message.find('{', open + 1))
      said.insert(message.substr(open + 1, message.find_first_of(".}", open) - open - 1));
  }

  Json condition;
  const auto keep = [&](const std::vector<LogicStep>& read) {
    for (const LogicStep& s : read) {
      if (s.variable.empty()) {
        condition = condition.is_null() ? s.written : joined("and", condition, s.written);
      } else {
        out["for"].push_back(s.written);
        out_bound.push_back(s.variable);
      }
    }
  };
  keep(steps(at, where, kinds));
  const std::vector<LogicStep> claimed = steps(at, claim, kinds);
  const bool told = mode == "never" && std::any_of(claimed.begin(), claimed.end(), [&](const LogicStep& s) { return said.count(s.variable) > 0; });
  if (told) keep(claimed);  // a finding of each answer
  if (!condition.is_null()) out["where"] = condition;
  if (!claimed.empty() && !told) out["assert"] = Json::object({{"mode", mode == "never" ? "never" : "always"}, {"expr", some(claimed, 0)}});
}

std::vector<TSNode> DiagnosticLogic::literals(TSNode clause) { return SyntaxTree::named(clause, {"rule_literal"}); }

std::vector<LogicStep> DiagnosticLogic::steps(const LogicReading& at, std::vector<TSNode> left, Kinds& kinds) {
  std::vector<LogicStep> out;
  while (!left.empty()) {
    // the first that can be read; one that brings no variable before one that does, so an any holds as little as it can
    std::size_t next = left.size();
    LogicStep found;
    for (std::size_t i = 0; i < left.size(); ++i) {
      Kinds grown = kinds;
      LogicStep one;
      if (!step(at, left[i], grown, one) || (next < left.size() && !one.variable.empty())) continue;
      next = i;
      found = one;
      if (one.variable.empty()) break;
    }
    if (next == left.size())
      refuse(at, left.front(), "reads a variable nothing binds: write before it what relates it to one of for, or VARIABLE is KIND");
    if (!found.variable.empty()) {
      std::string& kind = kinds[found.variable];
      kind = found.kind;
      for (const TSNode l : left) {  // what it is said to be elsewhere tells its kind too
        const TSNode atom = SyntaxTree::named(l).front();
        if (kind.empty() && SyntaxTree::type(atom) == "kind_atom" && SyntaxTree::absent(SyntaxTree::field(l, "negated")) &&
            at.tree.text(SyntaxTree::field(atom, "left")) == found.variable)
          kind = names_.resolve(at.tree.text(SyntaxTree::field(atom, "kind")), "entity", at.scope);
      }
    }
    out.push_back(std::move(found));
    left.erase(left.begin() + static_cast<std::ptrdiff_t>(next));
  }
  return out;
}

bool DiagnosticLogic::step(const LogicReading& at, TSNode literal, Kinds& kinds, LogicStep& out) {
  const TSNode atom = SyntaxTree::named(literal).front();
  const std::string type = SyntaxTree::type(atom);
  const bool negated = !SyntaxTree::absent(SyntaxTree::field(literal, "negated"));
  const bool read = type == "relation_atom" ? relation(at, atom, kinds, out)
                    : type == "kind_atom"   ? is(at, atom, kinds, out)
                    : type == "in_atom"     ? among(at, atom, kinds, out)
                    : type == "call"        ? call(at, atom, kinds, negated, out)
                                            : compare(at, atom, kinds, out);
  if (!read || (negated && !out.variable.empty())) return false;  // a not tests what is bound, it binds nothing
  if (negated) out.written = Json::object({{"op", "not"}, {"e", out.written}});
  return true;
}

// a uses b: b among a.uses, or each b of it
bool DiagnosticLogic::relation(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const {
  const std::string from = at.tree.text(SyntaxTree::field(atom, "left"));
  const std::string to = at.tree.text(SyntaxTree::field(atom, "right"));
  const std::string name = at.tree.text(SyntaxTree::field(atom, "relation"));
  if (!relations_.count(name))
    refuse(at, atom, "names the relation " + name + ", which is no ref nor inverse of the domain: a diagnostic reads its instances");
  if (!kinds.count(from)) return false;
  const Json collection = path(from + "." + name);
  if (kinds.count(to)) {
    out = {"", "", Json::object({{"op", "in"}, {"l", path(to)}, {"r", collection}})};
    return true;
  }
  if (to.find_first_of(".:") != std::string::npos) refuse(at, atom, "relates " + from + " to " + to + ", which is no variable");
  out = {to, target(kinds.at(from), name), Json::object({{"var", to}, {"in", collection}})};
  return true;
}

// x is order: of the kind or one that descends from it, or each instance of it; x is paid: the attribute is true
bool DiagnosticLogic::is(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const {
  const std::string variable = at.tree.text(SyntaxTree::field(atom, "left"));
  const std::string written = at.tree.text(SyntaxTree::field(atom, "kind"));
  if (!names_.declares(written, "entity", at.scope)) {
    if (!names_.paths().count(written)) refuse(at, atom, "says is " + written + ", which is no entity nor attribute of the domain");
    if (!kinds.count(variable)) return false;
    out = {"", "", Json::object({{"op", "=="}, {"l", path(variable + "." + written)}, {"r", Json::object({{"lit", true}})}})};
    return true;
  }
  const std::string kind = names_.resolve(written, "entity", at.scope);
  if (!kinds.count(variable)) {
    out = {variable, kind, Json::object({{"var", variable}, {"entity", kind}})};
    return true;
  }
  if (kinds[variable].empty()) kinds[variable] = kind;
  const std::string one = variable + "-as";
  out = {"", "", Json::object({{"quant", "any"}, {"entity", kind}, {"var", one},
                               {"where", Json::object({{"op", "=="}, {"l", path(one)}, {"r", path(variable)}})}})};
  return true;
}

// k in unknown(x): one of a list, or each of it
bool DiagnosticLogic::among(const LogicReading& at, TSNode atom, Kinds& kinds, LogicStep& out) const {
  const TSNode left = SyntaxTree::field(atom, "left");
  const std::string variable = at.tree.text(left);
  Json collection;
  if (!operand(at, SyntaxTree::field(atom, "right"), kinds, collection)) return false;
  if (collection.contains("path") && collection["path"].size() == 1)
    refuse(at, atom, "asks what is inside " + at.tree.text(SyntaxTree::field(atom, "right")) + ": write the ref that holds it");
  Json value;
  if (operand(at, left, kinds, value)) {
    out = {"", "", Json::object({{"op", "in"}, {"l", value}, {"r", collection}})};
    return true;
  }
  if (SyntaxTree::type(left) != "name") return false;
  std::string kind;
  if (collection.contains("path") && collection["path"].size() == 2) kind = target(kinds.at(collection["path"][0].get<std::string>()), collection["path"][1].get<std::string>());
  out = {variable, kind, Json::object({{"var", variable}, {"in", collection}})};
  return true;
}

bool DiagnosticLogic::compare(const LogicReading& at, TSNode atom, const Kinds& kinds, LogicStep& out) const {
  Json left;
  Json right;
  if (!operand(at, SyntaxTree::field(atom, "left"), kinds, left) || !operand(at, SyntaxTree::field(atom, "right"), kinds, right)) return false;
  std::string op = at.tree.text(SyntaxTree::field(atom, "operator"));
  if (op == "matches") {
    out = {"", "", Json::object({{"call", op}, {"args", Json::array({left, right})}})};
    return true;
  }
  if (op == "=") op = "==";
  out = {"", "", Json::object({{"op", op}, {"l", left}, {"r", right}})};
  return true;
}

bool DiagnosticLogic::call(const LogicReading& at, TSNode atom, const Kinds& kinds, bool negated, LogicStep& out) {
  const std::string name = at.tree.text(SyntaxTree::field(atom, "function"));
  if (!definitions_.count(at.scope.domain() + ":" + name)) {
    out = {};
    return operand(at, atom, kinds, out.written);
  }
  Json arguments = Json::array();
  std::vector<std::string> over;
  for (const TSNode a : SyntaxTree::kids(atom)) {
    if (ts_node_eq(a, SyntaxTree::field(atom, "function"))) continue;
    const auto variable = kinds.find(at.tree.text(a));
    if (variable == kinds.end()) return false;
    if (variable->second.empty()) refuse(at, atom, "applies " + name + " to " + variable->first + ", whose kind nothing says: write " + variable->first + " is KIND");
    arguments.push_back(path(variable->first));
    over.push_back(variable->second);
  }
  out = {"", "", Json::object({{"call", applied(at, atom, name, over, negated)}, {"args", arguments}})};
  return true;
}

std::string DiagnosticLogic::applied(const LogicReading& at, TSNode atom, const std::string& name, const std::vector<std::string>& kinds, bool negated) {
  const std::string id = at.scope.domain() + ":" + name;
  const DefinedRelation& defined = definitions_.at(id);
  if (!at.definition.empty()) applies_[at.definition].emplace_back(id, negated);
  places_.emplace(id, defined.tree->place(defined.node));
  const std::vector<TSNode> parameters = SyntaxTree::fields(defined.node, "parameter");
  if (parameters.size() != kinds.size())
    refuse(at, atom, "applies " + name + " to " + std::to_string(kinds.size()) + " arguments; it takes " + std::to_string(parameters.size()));
  std::string over;
  for (const std::string& k : kinds) over += k + " ";
  std::map<std::string, std::string>& read = named_[id];
  const auto had = read.find(over);
  if (had != read.end()) return had->second;
  const std::string predicate = read.empty() ? name : name + "-" + std::to_string(read.size() + 1);
  read[over] = predicate;  // before its cases, which may apply it

  Json written = Json::object({{"name", predicate}, {"params", Json::array()}, {"expr", Json()}});
  Kinds bound;
  for (std::size_t i = 0; i < parameters.size(); ++i) {
    bound[defined.tree->text(parameters[i])] = kinds[i];
    written["params"].push_back(Json::object({{"var", defined.tree->text(parameters[i])}, {"entity", kinds[i]}}));
  }
  const LogicReading inside{*defined.tree, defined.scope, id};
  for (const TSNode one : SyntaxTree::named(defined.node, {"definition_case"})) {
    Kinds mine = bound;
    Json answer = some(steps(inside, literals(one), mine), 0);
    written["expr"] = written["expr"].is_null() ? answer : joined("or", written["expr"], answer);
  }
  Json& list = predicates_[at.scope.domain()];
  if (list.is_null()) list = Json::array();
  list.push_back(std::move(written));
  return predicate;
}

Json DiagnosticLogic::predicates(const std::string& domain) const {
  for (const auto& [from, applied] : applies_)
    for (const auto& [to, negated] : applied) {
      if (!negated) continue;
      std::set<std::string> seen{to};  // what the negated one rests on
      std::vector<std::string> todo{to};
      while (!todo.empty()) {
        const auto next = applies_.find(todo.back());
        todo.pop_back();
        if (next == applies_.end()) continue;
        for (const auto& one : next->second)
          if (seen.insert(one.first).second) todo.push_back(one.first);
      }
      if (seen.count(from))
        throw ReadError(places_.at(from) + ": definition " + from.substr(from.find(':') + 1) +
                        " negates itself through recursion: no order of evaluation decides it");
    }
  const auto found = predicates_.find(domain);
  return found == predicates_.end() ? Json::array() : found->second;
}

Json DiagnosticLogic::some(const std::vector<LogicStep>& steps, std::size_t first) {
  Json out;
  for (std::size_t i = first; i < steps.size(); ++i) {
    Json one = steps[i].written;
    if (!steps[i].variable.empty()) {
      one["quant"] = "any";
      const Json rest = some(steps, i + 1);
      if (!rest.is_null()) one["where"] = rest;
    }
    out = out.is_null() ? one : joined("and", out, one);
    if (!steps[i].variable.empty()) break;  // the rest is inside it
  }
  return out;
}

Json DiagnosticLogic::joined(const char* op, Json left, Json right) { return Json::object({{"op", op}, {"l", std::move(left)}, {"r", std::move(right)}}); }

bool DiagnosticLogic::operand(const LogicReading& at, TSNode node, const Kinds& kinds, Json& out) const {
  const std::string type = SyntaxTree::type(node);
  const std::string text = at.tree.text(node);
  if (type == "property_term") {
    const std::string of = at.tree.text(SyntaxTree::field(node, "of"));
    const std::string property = at.tree.text(SyntaxTree::field(node, "property"));
    if (!kinds.count(of)) return false;
    out = property == "kind" ? Json::object({{"call", "kind"}, {"args", Json::array({path(of)})}}) : path(property == "name" ? of + ".name" : of);
    return true;
  }
  if (type == "dotted_name" || type == "name") {
    if (kinds.count(text.substr(0, text.find('.')))) {
      out = path(text);
      return true;
    }
    if (type != "name" || !names_.enumValues().count(text)) return false;
    out = Json::object({{"enum", text}});
    return true;
  }
  if (type == "qualified_name") refuse(at, node, "reads " + text + ", another domain's name: a diagnostic reads its variables");
  // a value or a function's call: what it reads bare is bound, or bound inside it
  std::set<std::string> inside;
  bool bound = true;
  SyntaxTree::walk(node, [&](TSNode n) {
    const TSNode variable = SyntaxTree::field(n, "variable");
    if (!SyntaxTree::absent(variable)) inside.insert(at.tree.text(variable));
  });
  SyntaxTree::walk(node, [&](TSNode n) {
    const TSNode object = SyntaxTree::field(n, "object");
    if (!SyntaxTree::absent(object) && SyntaxTree::type(object) == "name")
      bound = bound && (kinds.count(at.tree.text(object)) || inside.count(at.tree.text(object)));
  });
  const bool members = type == "call" && at.tree.text(SyntaxTree::field(node, "function")) == "members";
  for (const TSNode child : SyntaxTree::kids(node))  // f(x), x alone: a variable, or an enum's value or name
    if (type == "call" && !members && SyntaxTree::type(child) == "name" && !ts_node_eq(child, SyntaxTree::field(node, "function")))
      bound = bound && (kinds.count(at.tree.text(child)) || names_.enumValues().count(at.tree.text(child)));
  if (!bound) return false;
  std::vector<std::string> variables;
  for (const auto& k : kinds) variables.push_back(k.first);
  out = Expressions(at.tree, names_, at.scope, variables, false).of(node);
  return true;
}

Json DiagnosticLogic::path(const std::string& dotted) {
  Json out = Json::array();
  std::size_t from = 0;
  for (std::size_t dot = dotted.find('.'); dot != std::string::npos; dot = dotted.find('.', from)) {
    out.push_back(dotted.substr(from, dot - from));
    from = dot + 1;
  }
  out.push_back(dotted.substr(from));
  return Json::object({{"path", out}});
}

std::string DiagnosticLogic::target(const std::string& kind, const std::string& relation) const {
  const auto found = relations_.find(relation);
  if (found == relations_.end()) return "";
  std::set<std::string> any;
  for (const auto& [from, to] : found->second) any.insert(to);
  std::set<std::string> seen;
  for (std::string at = kind; !at.empty() && seen.insert(at).second;) {
    std::set<std::string> own;
    for (const auto& [from, to] : found->second)
      if (from == at) own.insert(to);
    if (!own.empty()) return own.size() == 1 ? *own.begin() : "";
    const auto parent = parents_.find(at);
    at = parent == parents_.end() ? "" : parent->second;
  }
  return any.size() == 1 ? *any.begin() : "";
}

void DiagnosticLogic::refuse(const LogicReading& at, TSNode node, const std::string& what) {
  std::string who = "this diagnostic";
  if (!at.definition.empty()) who = "definition " + at.definition.substr(at.definition.find(':') + 1);
  for (TSNode n = node; !SyntaxTree::absent(n) && at.definition.empty(); n = ts_node_parent(n))
    if (SyntaxTree::type(n) == "diagnostic") who = "diagnostic " + at.tree.text(SyntaxTree::field(n, "code"));
  throw ReadError(at.tree.place(node) + ": " + who + " " + what);
}

}  // namespace dd
}  // namespace drift
