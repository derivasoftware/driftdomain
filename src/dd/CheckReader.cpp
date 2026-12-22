#include "drift/dd/CheckReader.hpp"

#include <map>
#include <utility>

#include "drift/dd/CheckClauses.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

namespace {
constexpr int kFix = 7;  // the place of fix among a check's clauses
}  // namespace

Json CheckReader::check(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  Json out = Json::object();
  out["code"] = tree.text(SyntaxTree::field(node, "code"));
  out["severity"] = tree.text(SyntaxTree::field(node, "severity"));
  return logic(tree, node, scope, std::move(out));
}

Json CheckReader::diagnosticCase(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  if (tree.text(node).back() != '}') return Json();  // no braces, no case
  const TSNode severity = SyntaxTree::field(node, "severity");
  Json out = Json::object();
  out["code"] = tree.text(SyntaxTree::field(node, "code"));
  out["severity"] = SyntaxTree::absent(severity) ? std::string() : tree.text(severity);
  return logic(tree, node, scope, std::move(out));
}

Json CheckReader::logic(const SyntaxTree& tree, TSNode node, const Scope& scope, Json out) const {
  Json bindings = Json::array();
  std::vector<std::string> bound;
  for (const TSNode child : SyntaxTree::named(node)) {
    Json one = binding(tree, child, scope, bound);
    if (one.is_null()) continue;
    bound.push_back(one["var"]);
    bindings.push_back(std::move(one));
  }
  out["for"] = bindings;
  clauses(tree, node);
  if (SyntaxTree::type(node) == "diagnostic") logic_.read(tree, node, scope, out, bound);
  tail(tree, node, kinds_.expressions(tree, scope, bound, false), out);
  out["location"] = tree.location(node);  // where it is written (DS-1328)
  if (tree.clauses()) out["clauses"] = CheckClauses::of(tree, node);  // as written, when asked (DS-1374)
  return out;
}

// the grammar reads a check's clauses after for as a repeat, any order and any number: here they are held to one order,
// each once, so the texts read are those the grammar's seq of optionals read (DS-1054)
void CheckReader::clauses(const SyntaxTree& tree, TSNode node) {
  const bool check = SyntaxTree::type(node) == "check";
  const std::string claim = check ? "never/always" : "holds/never";
  const std::string names[] = {"where", claim, "values", "report at", "place at", "binds", "message", "fix"};
  int last = -1;
  bool inside = false;  // past the brace: a diagnostic's own fix is written before it (DS-1379)
  for (const TSNode child : CheckClauses::tokens(node)) {
    inside = inside || std::string(ts_node_type(child)) == "{";
    if (!inside) continue;
    const int at = ts_node_is_named(child) ? -1 : rank(ts_node_type(child));
    if (at < 0) continue;
    const std::string where = tree.place(child) + ": " + said(tree, node);
    if (at == kFix && !check)
      throw ReadError(where + " writes fix in a case: how to fix it is said once, before the brace");
    if (at == last) throw ReadError(where + " writes " + names[at] + " twice: a " + SyntaxTree::type(node) + " writes each clause once");
    if (at < last)
      throw ReadError(where + " writes " + names[at] + " after " + names[last] + ": a " + SyntaxTree::type(node) + "'s clauses go where, " + claim +
                      ", values, report at, place at, binds, message" + (check ? ", fix" : ""));
    last = at;
  }
}

std::string CheckReader::said(const SyntaxTree& tree, TSNode node) {
  return SyntaxTree::type(node) + (" " + tree.text(SyntaxTree::field(node, "code")));
}

int CheckReader::rank(const std::string& keyword) {
  static const std::map<std::string, int> kRank = {{"where", 0}, {"never", 1}, {"always", 1}, {"holds", 1},  {"values", 2}, {"report", 3},
                                                   {"place", 4}, {"binds", 5}, {"message", 6}, {"fix", kFix}};
  const auto found = kRank.find(keyword);
  return found == kRank.end() ? -1 : found->second;
}

Json CheckReader::predicate(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  Json params = Json::array();
  std::vector<std::string> bound;
  for (const TSNode b : SyntaxTree::named(node, {"binding"})) {
    bound.push_back(tree.text(SyntaxTree::field(b, "variable")));
    params.push_back(Json::object({{"var", bound.back()}, {"entity", kindOf(tree, b, scope)}}));
  }
  Json out = Json::object();
  out["name"] = tree.text(SyntaxTree::field(node, "name"));
  out["params"] = params;
  out["expr"] = kinds_.expressions(tree, scope, bound, false).of(SyntaxTree::field(node, "expression"));
  return out;
}

Json CheckReader::binding(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::vector<std::string>& before) const {
  const std::string t = SyntaxTree::type(node);
  Json out = Json::object();
  if (t == "binding") {  // each instance of a kind
    out["var"] = tree.text(SyntaxTree::field(node, "variable"));
    out["entity"] = kindOf(tree, node, scope);
  } else if (t == "group_binding") {  // each group of a kind's instances by a key, members in instance order
    out["var"] = tree.text(SyntaxTree::field(node, "variable"));
    out["groups"] = groups(tree, node, scope, before);
  } else if (t == "cycle_binding") {  // each cycle of a ref over a kind, as its closed path
    out["var"] = tree.text(SyntaxTree::field(node, "variable"));
    out["cycles"] = Json::object({{"entity", kindOf(tree, node, scope)}, {"ref", tree.text(SyntaxTree::field(node, "ref"))}});
  } else if (t == "element_binding") {  // its collection reads the variables bound before it
    out["var"] = tree.text(SyntaxTree::field(node, "variable"));
    out["in"] = kinds_.expressions(tree, scope, before, false).of(SyntaxTree::field(node, "collection"));
  } else {
    return Json();
  }
  return out;
}

std::string CheckReader::kindOf(const SyntaxTree& tree, TSNode node, const Scope& scope) const {
  const std::string written = tree.text(SyntaxTree::field(node, "kind"));
  const std::string entity = names_.resolve(written, "entity", scope);  // else a trait, for each entity that uses it (DS-1379)
  return entity != written ? entity : names_.resolve(written, "trait", scope);
}

// the key reads the variables bound before it and the member
Json CheckReader::groups(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::vector<std::string>& before) const {
  const std::string member = tree.text(SyntaxTree::field(node, "member"));
  std::vector<std::string> bound = before;
  bound.push_back(member);
  Json out = Json::object();
  out["entity"] = kindOf(tree, node, scope);
  out["member"] = member;
  out["by"] = kinds_.expressions(tree, scope, bound, false).of(SyntaxTree::field(node, "key"));
  return out;
}

void CheckReader::tail(const SyntaxTree& tree, TSNode node, const Expressions& exprs, Json& out) const {
  const TSNode where = SyntaxTree::field(node, "where");
  if (!SyntaxTree::absent(where)) out["where"] = exprs.of(where);
  const TSNode quantifier = SyntaxTree::field(node, "quantifier");
  if (!SyntaxTree::absent(quantifier))  // none: every binding that passes where is a finding
    out["assert"] = Json::object({{"mode", tree.text(quantifier)}, {"expr", exprs.of(SyntaxTree::field(node, "condition"))}});
  const TSNode subject = SyntaxTree::field(node, "subject");
  if (!SyntaxTree::absent(subject)) out["subject"] = exprs.of(subject);  // PROVISIONAL: report at E
  const TSNode place = SyntaxTree::field(node, "place");
  if (!SyntaxTree::absent(place)) out["place"] = exprs.of(place);  // PROVISIONAL: place at P (DS-1048)
  const std::vector<TSNode> binds = SyntaxTree::fields(node, "binds");
  if (!binds.empty()) {  // binds E, ...: the variables the finding binds besides its subject, by name (DS-1126)
    Json names = Json::array();
    for (const TSNode b : binds) names.push_back(tree.text(b));
    out["binds"] = names;
  }
  const std::vector<TSNode> entries = SyntaxTree::named(node, {"value_entry"});
  if (!entries.empty()) {  // values { name: expr }: placeholders for the message
    Json values = Json::object();
    for (const TSNode v : entries) values[tree.key(SyntaxTree::field(v, "key"))] = exprs.of(SyntaxTree::field(v, "value"));
    out["values"] = values;
  }
  if (!SyntaxTree::absent(SyntaxTree::field(node, "message"))) out["message"] = tree.string(SyntaxTree::field(node, "message"));
  if (SyntaxTree::type(node) == "check" && !SyntaxTree::absent(SyntaxTree::field(node, "fix"))) out["fix"] = tree.string(SyntaxTree::field(node, "fix"));
}

}  // namespace dd
}  // namespace drift
