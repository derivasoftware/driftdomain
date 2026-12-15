#include "drift/dd/CallTyper.hpp"

#include <map>

#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

using Form = StaticType::Form;

StaticType CallTyper::typeOf(const Json& expr, const TypingScope& scope, const std::string& where) const {
  static const std::map<std::string, Typing> kCalls = {
      {"resolved", &CallTyper::resolvedOrUnknown}, {"unknown", &CallTyper::resolvedOrUnknown}, {"key", &CallTyper::key},
      {"first", &CallTyper::firstOrRest},          {"rest", &CallTyper::firstOrRest},           {"reachable", &CallTyper::reachable},
      {"names", &CallTyper::namesKindPlural},      {"kind", &CallTyper::namesKindPlural},       {"plural", &CallTyper::namesKindPlural},
      {"closure", &CallTyper::closure},            {"join", &CallTyper::join},                  {"changed-keys", &CallTyper::changedKeys},
      {"same", &CallTyper::same},                  {"targets", &CallTyper::targets},            {"empty", &CallTyper::countLike},
      {"count", &CallTyper::countLike},            {"changed", &CallTyper::countLike},          {"no-cycle", &CallTyper::countLike},
      {"matches", &CallTyper::matches},            {"written", &CallTyper::written},            {"intersects", &CallTyper::intersects},
      {"base", &CallTyper::baseOrRevision},        {"revision", &CallTyper::baseOrRevision},    {"folder", &CallTyper::folder},
      {"stem", &CallTyper::spelling},              {"one-edit-apart", &CallTyper::spelling},
      {"split", &CallTyper::split},
      {"split-outside-quotes", &CallTyper::split},                {"unique", &CallTyper::unique},              {"if", &CallTyper::choice},
      {"member", &CallTyper::member},              {"each", &CallTyper::each},                  {"unqualified", &CallTyper::unqualified},
      {"outside", &CallTyper::outside}};
  if (!expr.contains("args") || !expr.at("args").is_array()) throw LoadError(where + ": a call without args");
  const std::string call = name(expr);
  const bool first = call == "resolved" || call == "unknown" || call == "outside";  // they go before a predicate of the same name
  if (!first && typer_.model().predicate(call)) return predicate(expr, scope, where);
  const auto found = kCalls.find(call);
  if (found == kCalls.end()) throw LoadError(where + ": unknown call " + call);
  return (this->*found->second)(expr, scope, where);
}

std::string CallTyper::name(const Json& expr) { return expr.at("call").is_string() ? expr.at("call").get<std::string>() : ""; }

void CallTyper::arguments(const Json& expr, std::size_t count, const std::string& where) {
  if (expr.at("args").size() != count) throw LoadError(where + ": " + name(expr) + " takes " + std::to_string(count) + " argument(s)");
}

void CallTyper::typeAll(const Json& expr, const TypingScope& scope, const std::string& where) const {
  for (const Json& a : expr.at("args")) typer_.typeOf(a, scope, where);
}

StaticType CallTyper::predicate(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, typer_.model().predicate(name(expr))->params.size(), where);
  typeAll(expr, scope, where);
  return {Form::Bool};
}

// a ref's element names an instance; the keys a kind does not declare
StaticType CallTyper::resolvedOrUnknown(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  typer_.typeOf(expr.at("args")[0], scope, where);
  return name(expr) == "resolved" ? StaticType{Form::Bool} : StaticType{Form::List};
}

// a composite key: its parts' texts, in order (group ... by key(a, b))
StaticType CallTyper::key(const Json& expr, const TypingScope& scope, const std::string& where) const {
  typeAll(expr, scope, where);
  return {Form::Text};
}

// a group's first member; the others, in order
StaticType CallTyper::firstOrRest(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Form of = typer_.typeOf(expr.at("args")[0], scope, where).form;
  // a set has no order a reader can see: refused, as the generator refuses it; first(x in S where e) is the ordered form
  if (of == Form::Set)
    throw LoadError(where + ": " + name(expr) + " takes a list, not a set: write " + name(expr) + "(x in S where ...)");
  if (name(expr) == "first" && of == Form::List) return {Form::Unknown};  // the first of a list of values (DS-973)
  return name(expr) == "first" ? StaticType{Form::Entity} : StaticType{Form::List};
}

// reachable(start, records, from-field, to-field)
StaticType CallTyper::reachable(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 4, where);
  typeAll(expr, scope, where);
  return {Form::List};
}

// a set's names; an entity's kind as written; a word by number
StaticType CallTyper::namesKindPlural(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, name(expr) == "plural" ? 3 : 1, where);
  typeAll(expr, scope, where);
  return name(expr) == "names" ? StaticType{Form::List} : StaticType{Form::Text};
}

// everything a ref reaches, through itself, at any depth
StaticType CallTyper::closure(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  if (!expr.at("args")[0].contains("path")) throw LoadError(where + ": closure takes a ref, v.ref");
  typer_.typeOf(expr.at("args")[0], scope, where);
  return {Form::Set};
}

// a list's members as text, the separator between them
StaticType CallTyper::join(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  typer_.typeOf(expr.at("args")[0], scope, where);
  return {Form::Text};
}

// the keys whose values differ between two maps, but the listed ones, sorted
StaticType CallTyper::changedKeys(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 3, where);
  typeAll(expr, scope, where);
  const Json& listed = expr.at("args")[2];
  if (!listed.contains("lit") || !listed.at("lit").is_array()) throw LoadError(where + ": changed-keys takes a list literal last");
  return {Form::List};
}

// two collections with the same members
StaticType CallTyper::same(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  typeAll(expr, scope, where);
  return {Form::Bool};
}

// the names a ref writes, resolved or open
StaticType CallTyper::targets(const Json& expr, const TypingScope&, const std::string& where) const {
  arguments(expr, 1, where);
  const Json& a = expr.at("args")[0];
  if (!a.contains("path") || a.at("path").size() != 2) throw LoadError(where + ": targets takes a ref, v.ref");
  return {Form::List};
}

// the values written to an attribute that its enum does not hold: a, an attribute of the scope's kind, or x.a, x a
// variable the check binds to a kind; the attribute typed an enum or a list or set of one (DS-1109)
StaticType CallTyper::outside(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Json& a = expr.at("args")[0];
  const std::string refused = where + ": outside takes an attribute typed an enum or a list or set of one, a or x.a";
  if (!a.contains("path") || !a.at("path").is_array() || a.at("path").empty() || a.at("path").size() > 2) throw LoadError(refused);
  int kind = a.at("path").size() == 1 ? scope.kind : -1;
  if (a.at("path").size() == 2 && scope.vars)
    for (const auto& bound : *scope.vars)
      if (bound.first == a.at("path")[0].get<std::string>()) kind = bound.second;
  const AttributeDecl* declared = kind < 0 ? nullptr : typer_.model().attributeOf(kind, a.at("path").back().get<std::string>());
  if (!declared || declared->type.enumeration < 0) throw LoadError(refused);
  return {Form::List};
}

StaticType CallTyper::countLike(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  if (name(expr) != "changed") typer_.typeOf(expr.at("args")[0], scope, where);
  return name(expr) == "count" ? StaticType{Form::Number} : StaticType{Form::Bool};
}

StaticType CallTyper::matches(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  typer_.typeOf(expr.at("args")[0], scope, where);
  const Json& re = expr.at("args")[1];
  if (!re.contains("lit") || !re.at("lit").is_string()) throw LoadError(where + ": matches takes a literal regex");
  return {Form::Bool};
}

StaticType CallTyper::written(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Json& a = expr.at("args")[0];
  if (!a.contains("path")) throw LoadError(where + ": written takes a path to an attribute");
  typer_.typeOf(a, scope, where);
  return {Form::Bool};
}

StaticType CallTyper::intersects(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  for (const Json& a : expr.at("args")) {
    const Form f = typer_.typeOf(a, scope, where).form;
    if (f != Form::Set && f != Form::List && f != Form::Unknown) throw LoadError(where + ": intersects takes two sets or lists");
  }
  return {Form::Bool};
}

StaticType CallTyper::baseOrRevision(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Form f = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (f != Form::Text && f != Form::Entity && f != Form::Unknown) throw LoadError(where + ": " + name(expr) + " takes a text or an entity");
  return name(expr) == "base" ? StaticType{Form::Text} : StaticType{Form::Number};
}

StaticType CallTyper::spelling(const Json& expr, const TypingScope& scope, const std::string& where) const {
  const bool stem = name(expr) == "stem";
  arguments(expr, stem ? 1 : 2, where);
  for (const Json& arg : expr.at("args")) {
    const Form f = typer_.typeOf(arg, scope, where).form;
    if (f != Form::Text && f != Form::Entity && f != Form::Unknown) throw LoadError(where + ": " + name(expr) + " takes texts or entities");
  }
  return stem ? StaticType{Form::Text} : StaticType{Form::Bool};
}

StaticType CallTyper::split(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  for (const Json& arg : expr.at("args")) {
    const Form f = typer_.typeOf(arg, scope, where).form;
    if (f != Form::Text && f != Form::Entity && f != Form::Unknown)
      throw LoadError(where + ": " + expr.at("call").get<std::string>() + " takes texts");
  }
  return {Form::List};
}

StaticType CallTyper::unique(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Form f = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (f != Form::List && f != Form::Unknown) throw LoadError(where + ": unique takes a list");
  return {Form::List};
}

// member(x.R, name): x and the ref to climb, a text; the member found, a set of none or one (DS-958)
StaticType CallTyper::member(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  const Json& at = expr.at("args")[0];
  if (!at.contains("path") || at.at("path").size() != 2) throw LoadError(where + ": member takes x.R, the instance and the ref to climb");
  typer_.typeOf(at, scope, where);
  const Form f = typer_.typeOf(expr.at("args")[1], scope, where).form;
  if (f != Form::Text && f != Form::Entity && f != Form::Unknown) throw LoadError(where + ": member takes a name, a text or an instance");
  return {Form::Set};
}

// each(records, key): a list of records and a key; the key's texts, a list (DS-958)
StaticType CallTyper::each(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 2, where);
  const Form f = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (f != Form::List && f != Form::Unknown) throw LoadError(where + ": each takes a list of records");
  const Form k = typer_.typeOf(expr.at("args")[1], scope, where).form;
  if (k != Form::Text && k != Form::Unknown) throw LoadError(where + ": each takes a key, a text");
  return {Form::List};
}

// unqualified(x): a text gives a text, a list a list (DS-958)
StaticType CallTyper::unqualified(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Form f = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (f == Form::List) return {Form::List};
  if (f != Form::Text && f != Form::Entity && f != Form::Unknown) throw LoadError(where + ": unqualified takes a text or a list of texts");
  return {Form::Text};
}

// if(c, a, b): c a bool; a and b of one form when both are known
StaticType CallTyper::choice(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 3, where);
  const Form c = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (c != Form::Bool && c != Form::Unknown) throw LoadError(where + ": if takes a condition first");
  const StaticType a = typer_.typeOf(expr.at("args")[1], scope, where);
  const StaticType b = typer_.typeOf(expr.at("args")[2], scope, where);
  if (a.form != Form::Unknown && b.form != Form::Unknown && a.form != b.form) throw LoadError(where + ": if's two sides differ in type");
  return a.form == Form::Unknown ? b : a;
}

StaticType CallTyper::folder(const Json& expr, const TypingScope& scope, const std::string& where) const {
  arguments(expr, 1, where);
  const Form f = typer_.typeOf(expr.at("args")[0], scope, where).form;
  if (f != Form::Entity && f != Form::Unknown) throw LoadError(where + ": folder takes an entity");
  return {Form::Text};
}

}  // namespace dd
}  // namespace drift
