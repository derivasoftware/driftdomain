#include "drift/dd/Expressions.hpp"

#include <map>

#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

Expressions::Expressions(const SyntaxTree& tree, const Names& names, const Scope& scope, const std::vector<std::string>& bound,
                         bool self, std::vector<std::string>* refused)
    : tree_(tree), names_(names), scope_(scope), paths_(self ? names.paths() : std::set<std::string>{"name"}), self_(self), first_(bound.empty() ? std::string() : bound.front()), refused_(refused) {
  paths_.insert(bound.begin(), bound.end());
}

Json Expressions::of(TSNode node) const {
  using Read = Json (Expressions::*)(TSNode) const;
  static const std::map<std::string, Read> kReads = {{"implies", &Expressions::logical},
                                                     {"or", &Expressions::logical},
                                                     {"and", &Expressions::logical},
                                                     {"not", &Expressions::negation},
                                                     {"comparison", &Expressions::comparison},
                                                     {"call", &Expressions::call},
                                                     {"member", &Expressions::member},
                                                     {"any", &Expressions::quantifier},
                                                     {"all", &Expressions::quantifier},
                                                     {"first", &Expressions::wordOrCall},
                                                     {"count", &Expressions::wordOrCall},
                                                     {"list", &Expressions::list},
                                                     {"parenthesized", &Expressions::parenthesized},
                                                     {"string", &Expressions::literal},
                                                     {"number", &Expressions::literal},
                                                     {"boolean", &Expressions::literal},
                                                     {"name", &Expressions::name}};
  const auto read = kReads.find(SyntaxTree::type(node));
  if (read == kReads.end()) throw ReadError(tree_.place(node) + ": no expression " + SyntaxTree::type(node));
  return (this->*read->second)(node);
}

Json Expressions::logical(TSNode node) const {
  return Json::object(
      {{"op", SyntaxTree::type(node)}, {"l", of(SyntaxTree::field(node, "left"))}, {"r", of(SyntaxTree::field(node, "right"))}});
}

Json Expressions::negation(TSNode node) const { return Json::object({{"op", "not"}, {"e", of(SyntaxTree::field(node, "operand"))}}); }

// `a matches "re"` is the call matches(a, "re"); any other comparison is an operator
Json Expressions::comparison(TSNode node) const {
  const std::string op = tree_.text(SyntaxTree::field(node, "operator"));
  const Json left = of(SyntaxTree::field(node, "left"));
  const Json right = of(SyntaxTree::field(node, "right"));
  if (op == "matches") return Json::object({{"call", "matches"}, {"args", Json::array({left, right})}});
  return Json::object({{"op", op}, {"l", left}, {"r", right}});
}

// first(k in c where e) and count(k in c where e), the quantifiers (DS-973, DS-1052); first(x) and count(x), the calls
// they always were
Json Expressions::wordOrCall(TSNode node) const {
  if (!SyntaxTree::absent(SyntaxTree::field(node, "variable"))) return quantifier(node);
  Json args = Json::array();
  for (const TSNode arg : SyntaxTree::kids(node)) args.push_back(of(arg));
  return Json::object({{"call", SyntaxTree::type(node)}, {"args", args}});
}

Json Expressions::call(TSNode node) const {
  const TSNode function = SyntaxTree::field(node, "function");
  const bool members = tree_.text(function) == "members";
  Json args = Json::array();
  for (const TSNode arg : SyntaxTree::kids(node))
    if (!ts_node_eq(arg, function))  // members(e) names an enum, never an attribute: no variable need bind it
      args.push_back(members && SyntaxTree::type(arg) == "name" ? unbound(arg) : of(arg));
  // members(e): e is an enum, named as an attribute's type names it, from the module the check is in (DS-973)
  if (members && args.size() == 1 && args[0].contains("path") && args[0].at("path").size() == 1)
    args[0]["path"][0] = names_.resolve(args[0].at("path")[0].get<std::string>(), "enum", scope_);
  return Json::object({{"call", tree_.text(function)}, {"args", args}});
}

Json Expressions::member(TSNode node) const { return Json::object({{"path", path(node)}}); }

// some (every) member of a collection, or instance of a kind; its where sees its variable
Json Expressions::quantifier(TSNode node) const {
  const std::string variable = tree_.text(SyntaxTree::field(node, "variable"));
  Json out = Json::object();
  out["quant"] = SyntaxTree::type(node);
  const TSNode collection = SyntaxTree::field(node, "collection");
  if (!SyntaxTree::absent(collection))
    out["in"] = of(collection);
  else
    out["entity"] = names_.resolve(tree_.text(SyntaxTree::field(node, "kind")), "entity", scope_);
  out["var"] = variable;
  const TSNode where = SyntaxTree::field(node, "where");
  if (!SyntaxTree::absent(where)) {
    std::vector<std::string> inner(paths_.begin(), paths_.end());
    inner.push_back(variable);
    Expressions within(tree_, names_, scope_, inner, self_, refused_);
    within.first_ = first_;
    out["where"] = within.of(where);
  }
  return out;
}

Json Expressions::list(TSNode node) const {
  Json items = Json::array();
  for (const TSNode child : SyntaxTree::kids(node)) {
    const Json one = of(child);  // an enum's value is its text, bare or in quotes
    if (!one.contains("lit") && !one.contains("enum"))
      throw ReadError(tree_.place(child) + ": '" + tree_.text(child) + "' in a list is no value of an enum of the domain; a text goes in quotes");
    items.push_back(one.contains("lit") ? one["lit"] : one["enum"]);
  }
  return Json::object({{"lit", items}});
}

Json Expressions::parenthesized(TSNode node) const { return of(SyntaxTree::kids(node)[0]); }

Json Expressions::literal(TSNode node) const { return Json::object({{"lit", tree_.literal(node)}}); }

Json Expressions::name(TSNode node) const {
  Json read = unbound(node);
  if (read.contains("path")) bound(node, tree_.text(node));  // an enum value is no attribute read
  return read;
}

Json Expressions::unbound(TSNode node) const {
  const std::string written = tree_.text(node);
  if (names_.enumValues().count(written) && !paths_.count(written)) return Json::object({{"enum", written}});
  return Json::object({{"path", Json::array({written})}});
}

Json Expressions::path(TSNode node) const {
  if (SyntaxTree::type(node) != "member") {
    bound(node, tree_.text(node));
    return Json::array({tree_.text(node)});
  }
  Json out = path(SyntaxTree::field(node, "object"));
  out.push_back(tree_.text(SyntaxTree::field(node, "member")));
  return out;
}

void Expressions::bound(TSNode node, const std::string& written) const {
  if (self_ || paths_.count(written) || !names_.paths().count(written)) return;
  const std::string refusal = tree_.place(node) + ": '" + written +
                              "' is an attribute or ref, which no variable here binds: a diagnostic has no instance of its own, so read it through one" +
                              (first_.empty() ? std::string() : " (" + first_ + "." + written + ")");
  if (!refused_) throw ReadError(refusal);
  refused_->push_back(refusal);
}

}  // namespace dd
}  // namespace drift
