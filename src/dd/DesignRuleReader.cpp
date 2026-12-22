#include "drift/dd/DesignRuleReader.hpp"

#include "drift/dd/CheckClauses.hpp"

#include <utility>

#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

Json DesignRuleReader::rule(const SyntaxTree& tree, TSNode node, const Scope& scope) {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  Json out = Json::object({{"name", name}, {"modules", scope.modules()}, {"severity", "error"}, {"for", Json::array()}, {"where", Json::array()}});
  int claims = 0;
  for (const TSNode child : SyntaxTree::named(node)) {
    const std::string type = SyntaxTree::type(child);
    if (type == "rule_text") {
      text(tree, child, "rule " + name, out);
    } else if (type == "rule_severity") {
      out["severity"] = tree.text(SyntaxTree::field(child, "severity"));
    } else if (type == "rule_for") {
      for (Json& r : ranges(tree, child)) out["for"].push_back(std::move(r));
    } else if (type == "rule_where") {
      for (Json& l : literals(tree, child)) out["where"].push_back(std::move(l));
    } else if (type == "rule_holds" || type == "rule_never") {
      out[type == "rule_holds" ? "holds" : "never"] = literals(tree, child);
      ++claims;
    }
  }
  if (claims != 1) throw ReadError(tree.place(node) + ": rule " + name + " says " + (claims ? "more than one claim" : "no claim") + ": write one holds or one never");
  if (out["for"].empty()) throw ReadError(tree.place(node) + ": rule " + name + " says nothing it speaks about: write for KIND VARIABLE");
  out["location"] = tree.location(node);
  if (tree.clauses()) out["clauses"] = CheckClauses::of(tree, node);  // as written, when asked, as a check's are (DS-1379)
  return out;
}

Json DesignRuleReader::definition(const SyntaxTree& tree, TSNode node, const Scope& scope) {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  Json out = Json::object({{"name", name}, {"modules", scope.modules()}, {"parameters", Json::array()}, {"if", Json::array()}});
  for (const TSNode p : SyntaxTree::fields(node, "parameter")) out["parameters"].push_back(tree.text(p));
  for (const TSNode child : SyntaxTree::named(node)) {
    if (SyntaxTree::type(child) == std::string("rule_text")) text(tree, child, "definition " + name, out);
    if (SyntaxTree::type(child) == std::string("definition_case")) out["if"].push_back(literals(tree, child));
  }
  if (out["if"].empty()) throw ReadError(tree.place(node) + ": definition " + name + " says no case in which it holds: write if LITERALS");
  out["location"] = tree.location(node);
  return out;
}

void DesignRuleReader::text(const SyntaxTree& tree, TSNode node, const std::string& whole, Json& out) {
  const std::string written = tree.text(SyntaxTree::field(node, "key"));
  const std::string key = written.substr(0, written.size() - 1);  // without its colon
  if (out.contains(key)) throw ReadError(tree.place(node) + ": " + whole + " writes " + key + " twice");
  std::string text = tree.text(SyntaxTree::field(node, "text"));
  text.erase(text.find_last_not_of(" \t\r") + 1);
  out[key] = text;
}

Json DesignRuleReader::ranges(const SyntaxTree& tree, TSNode clause) {
  Json out = Json::array();
  for (const TSNode r : SyntaxTree::named(clause, {"range"})) {
    Json one = Json::object({{"kinds", Json::array()}, {"var", tree.text(SyntaxTree::field(r, "variable"))}});
    for (const TSNode kind : SyntaxTree::fields(r, "kind")) one["kinds"].push_back(tree.text(kind));
    if (!SyntaxTree::absent(SyntaxTree::field(r, "scope"))) one["in"] = tree.text(SyntaxTree::field(r, "scope"));
    out.push_back(std::move(one));
  }
  return out;
}

Json DesignRuleReader::literals(const SyntaxTree& tree, TSNode clause) {
  Json out = Json::array();
  for (const TSNode l : SyntaxTree::named(clause, {"rule_literal"})) out.push_back(literal(tree, l));
  return out;
}

Json DesignRuleReader::literal(const SyntaxTree& tree, TSNode node) {
  const TSNode atom = SyntaxTree::named(node).front();
  const std::string type = SyntaxTree::type(atom);
  Json out = Json::object();
  if (!SyntaxTree::absent(SyntaxTree::field(node, "negated"))) out["not"] = true;
  if (type == "relation_atom") out["relation"] = tree.text(SyntaxTree::field(atom, "relation"));
  if (type == "kind_atom") out["is"] = tree.text(SyntaxTree::field(atom, "kind"));
  if (type == "in_atom") out["in"] = true;
  if (type == "call") {
    const TSNode applied = SyntaxTree::field(atom, "function");
    out["call"] = tree.text(applied);
    out["terms"] = Json::array();
    for (const TSNode a : SyntaxTree::kids(atom))
      if (!ts_node_eq(a, applied)) out["terms"].push_back(term(tree, a));
    out["line"] = ts_node_start_point(node).row + 1;
    return out;
  }
  if (type == "compare_atom") out["op"] = tree.text(SyntaxTree::field(atom, "operator"));
  out["terms"] = Json::array({term(tree, SyntaxTree::field(atom, "left"))});
  if (type != "kind_atom") out["terms"].push_back(term(tree, SyntaxTree::field(atom, "right")));
  out["line"] = ts_node_start_point(node).row + 1;
  return out;
}

Json DesignRuleReader::term(const SyntaxTree& tree, TSNode node) {
  const std::string type = SyntaxTree::type(node);
  if (type == "property_term")
    return Json::object({{"of", tree.text(SyntaxTree::field(node, "of"))}, {"property", tree.text(SyntaxTree::field(node, "property"))}});
  if (type == "boolean") return Json::object({{"value", "\"" + tree.text(node) + "\""}});  // the word a field holds
  if (type == "number" || type == "string") return Json::object({{"value", tree.text(node)}});
  if (type != "name" && type != "dotted_name" && type != "qualified_name")
    throw ReadError(tree.place(node) + ": a rule reads names and values: " + tree.text(node) + " is for diagnostics");
  return Json::object({{"name", tree.text(node)}});
}

}  // namespace dd
}  // namespace drift
