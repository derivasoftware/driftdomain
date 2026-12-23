#include "drift/dd/ExpressionTyper.hpp"

#include <algorithm>

#include "drift/dd/CallTyper.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

void ExpressionTyper::checkModel() const {
  for (const RuleDecl& rule : model_.rules()) check(rule);
  for (const CheckDecl& one : model_.checks()) check(one);
  for (const auto& entry : model_.predicates()) check(entry.second);
}

void ExpressionTyper::check(const PredicateDecl& predicate) const {
  TypingScope scope;
  scope.vars = &predicate.params;
  typeOf(predicate.expr, scope, "predicate " + predicate.name);
}

void ExpressionTyper::check(const RuleDecl& rule) const {
  TypingScope scope;
  std::vector<int> heirs;
  if (rule.scopeKind >= 0) {
    scope.kind = rule.scopeKind;
  } else {
    scope.attributes = &model_.trait(rule.scopeTrait).attributes;
    for (int k = 0; unknown_ && k < model_.kindCount(); ++k) {
      const std::vector<int>& rules = model_.kind(k).rules;
      if (std::find(rules.begin(), rules.end(), rule.id) != rules.end()) heirs.push_back(k);
    }
    scope.heirs = &heirs;
  }
  typeOf(rule.expr, scope, "rule " + rule.owner + "." + (rule.name.empty() ? rule.code : rule.name));
}

void ExpressionTyper::check(const CheckDecl& check) const {
  TypingScope scope;
  scope.vars = &check.vars;
  scope.through = &check.through;
  const std::string where = "diagnostic " + check.code;
  for (const Json& in : check.ins)
    if (!in.is_null() && !in.contains("cycles") && !in.contains("groups")) typeOf(in, scope, where + " for");  // a cycle or a group: no expression
  if (check.hasWhere) typeOf(check.where, scope, where + " where");
  if (check.hasAssert) typeOf(check.expr, scope, where);
  for (const auto& value : check.values) typeOf(value.second, scope, where + " values " + value.first);
  if (check.hasSubject) typeOf(check.subject, scope, where + " report at");
  if (check.hasPlace) place(check, scope, where + " place at");
  binds(check, scope, where + " binds");
}

// binds E, ...: each a variable the check binds, typed as an entity (DS-1126); one holding no entity binds nothing when run
void ExpressionTyper::binds(const CheckDecl& check, const TypingScope& scope, const std::string& where) const {
  for (const std::string& name : check.binds) {
    bool bound = false;
    for (const auto& var : check.vars) bound = bound || var.first == name;
    if (!bound || typeOf(Json::object({{"path", Json::array({name})}}), scope, where).form != StaticType::Form::Entity)
      throw LoadError(where + " " + name + ": a variable the check binds");
  }
}

// place at P: an entity, or closing(c) of a cycle binding c, the one place that call is written (DS-1048)
void ExpressionTyper::place(const CheckDecl& check, const TypingScope& scope, const std::string& where) const {
  const Json& at = check.place;
  if (!at.is_object() || at.value("call", "") != "closing") {
    if (typeOf(at, scope, where).form != StaticType::Form::Entity) throw LoadError(where + ": an entity, or closing(c) of a cycle");
    return;
  }
  const Json& args = at.at("args");
  const bool one = args.is_array() && args.size() == 1 && args[0].contains("path") && args[0].at("path").size() == 1;
  for (std::size_t k = 0; one && k < check.vars.size(); ++k)
    if (check.vars[k].first == args[0].at("path")[0] && !check.ins[k].is_null() && check.ins[k].contains("cycles")) return;
  throw LoadError(where + ": closing takes a cycle binding");
}

StaticType ExpressionTyper::typeOf(const Json& expr, const TypingScope& scope, const std::string& where) const {
  if (!expr.is_object()) throw LoadError(where + ": an expression is not an object");
  if (expr.contains("lit")) return literal(expr, where);
  if (expr.contains("enum")) {
    if (!expr.at("enum").is_string()) throw LoadError(where + ": bad enum literal");
    return {StaticType::Form::Unknown, StaticType::kEnumLiteral};
  }
  if (expr.contains("path")) return path(expr, scope, where);
  if (expr.contains("quant")) return quantifier(expr, scope, where);
  if (expr.contains("call")) return CallTyper(*this).typeOf(expr, scope, where);
  if (expr.contains("op")) return operation(expr, scope, where);
  throw LoadError(where + ": unknown expression node");
}

StaticType ExpressionTyper::literal(const Json& expr, const std::string& where) {
  const Json& v = expr.at("lit");
  if (v.is_boolean()) return {StaticType::Form::Bool};
  if (v.is_number()) return {StaticType::Form::Number};
  if (v.is_string()) return {StaticType::Form::Text};
  if (!v.is_array()) throw LoadError(where + ": bad literal");
  for (const Json& x : v)  // a list literal: its members are literals
    if (!x.is_string() && !x.is_number() && !x.is_boolean()) throw LoadError(where + ": bad list literal");
  return {StaticType::Form::List};
}

StaticType ExpressionTyper::path(const Json& expr, const TypingScope& scope, const std::string& where) const {
  const Json& p = expr.at("path");
  if (!p.is_array() || p.empty()) throw LoadError(where + ": bad path");
  for (const Json& x : p)
    if (!x.is_string()) throw LoadError(where + ": bad path");
  const std::string first = p[0].get<std::string>();
  if (scope.vars)
    for (std::size_t k = 0; k < scope.vars->size(); ++k) {
      const auto& var = (*scope.vars)[k];
      if (var.first != first) continue;
      if (p.size() == 1) return {StaticType::Form::Entity};
      if (p.size() != 2) return {};
      const int through = scope.through && k < scope.through->size() ? (*scope.through)[k] : -1;
      if (through >= 0) return throughMember(model_.ref(through), p[1].get<std::string>(), where);
      const StaticType of = member(scope, var.second, nullptr, p[1].get<std::string>(), where);
      if (of.form == StaticType::Form::Unknown) unknown(var.second, TypingScope{}, p[1].get<std::string>(), where);
      return of;
    }
  if (p.size() != 1) return {};
  const StaticType of = member(scope, scope.kind, scope.attributes, first, where);
  if (of.form == StaticType::Form::Unknown) unknown(scope.kind, scope, first, where);
  return of;
}

StaticType ExpressionTyper::member(const TypingScope&, int kind, const std::vector<AttributeDecl>* attributes, const std::string& name,
                                   const std::string& where) const {
  if (name == "name") return {StaticType::Form::Text};
  if (attributes)
    for (const AttributeDecl& a : *attributes)
      if (a.name == name) return attributeType(a);
  if (kind < 0) return {};
  if (const AttributeDecl* a = model_.attributeOf(kind, name)) return attributeType(*a);
  if (model_.refOf(kind, name) || model_.hasInverse(kind, name)) return {StaticType::Form::Set};
  return {};
}

bool ExpressionTyper::has(int kind, const std::string& name) const {
  for (int k = 0; k < model_.kindCount(); ++k)
    if (model_.isA(k, kind) && (model_.attributeOf(k, name) || model_.refOf(k, name) || model_.hasInverse(k, name))) return true;
  return false;
}

void ExpressionTyper::unknown(int kind, const TypingScope& scope, const std::string& name, const std::string& where) const {
  if (!unknown_ || (kind < 0 && !scope.heirs)) return;  // of a kind not known there is nothing to say
  if (kind >= 0 && has(kind, name)) return;
  if (scope.heirs) {
    for (const int heir : *scope.heirs)
      if (has(heir, name)) return;
    if (scope.heirs->empty()) return;  // no kind has the trait: its rule reads nothing yet
  }
  const std::string of = kind >= 0 ? model_.kind(kind).qualified + " has" : "no kind with the trait has";
  unknown_->push_back(where + ": " + of + (kind >= 0 ? " no attribute, ref or inverse " : " an attribute, a ref or an inverse ") + name);
}

// read through a ref naming several kinds: a member every loaded named kind has, of one type; through any kind, none
// (no kind to read it against); an open named kind says nothing (DS-956)
StaticType ExpressionTyper::throughMember(const RefDecl& ref, const std::string& name, const std::string& where) const {
  const std::string read = where + ": " + name + " is read through " + ref.name;
  if (ref.anyKind) throw LoadError(read + ", which names any kind: there is no kind to read it against");
  std::string lacking;
  std::string types;
  StaticType type;
  bool first = true;
  bool differs = false;
  for (std::size_t k = 0; k < ref.targets.size(); ++k) {
    const int kind = ref.targets[k].kind;
    if (kind < 0) continue;
    const StaticType of = member(TypingScope{}, kind, nullptr, name, where);
    if (of.form == StaticType::Form::Unknown) {
      lacking += (lacking.empty() ? "" : ", ") + ref.kindText(k);
      continue;
    }
    types += (types.empty() ? "" : ", ") + ref.kindText(k) + " gives " + typeName(of);
    if (first) type = of;
    differs = differs || of.form != type.form || of.enumeration != type.enumeration;
    first = false;
  }
  if (!lacking.empty()) throw LoadError(read + ", and " + lacking + " has no " + name);
  if (differs) throw LoadError(read + ", whose kinds give it different types: " + types);
  return type;
}

std::string ExpressionTyper::typeName(const StaticType& type) const {
  switch (type.form) {
    case StaticType::Form::Bool: return "bool";
    case StaticType::Form::Number: return "a number";
    case StaticType::Form::Text: return "text";
    case StaticType::Form::Enum: return "enum " + model_.enumAt(type.enumeration).name;
    case StaticType::Form::Entity: return "an entity";
    case StaticType::Form::Set: return "a set";
    case StaticType::Form::List: return "a list";
    case StaticType::Form::Unknown: break;
  }
  return "nothing";
}

StaticType ExpressionTyper::attributeType(const AttributeDecl& attribute) {
  switch (attribute.type.form) {
    case FieldType::Form::Enumeration: return {StaticType::Form::Enum, attribute.type.enumeration};
    case FieldType::Form::Quantity: return {StaticType::Form::Number};
    case FieldType::Form::List:
    case FieldType::Form::Set:
    case FieldType::Form::Map: return {StaticType::Form::List};
    case FieldType::Form::Primitive: break;
  }
  const std::string& p = attribute.type.primitive;
  if (p == "int" || p == "float") return {StaticType::Form::Number};
  return p == "bool" ? StaticType{StaticType::Form::Bool} : StaticType{StaticType::Form::Text};
}

// any(kind var where e) or any(var in collection where e): the variable is bound inside where
StaticType ExpressionTyper::quantifier(const Json& expr, const TypingScope& scope, const std::string& where) const {
  if (expr.contains("in"))
    typeOf(expr.at("in"), scope, where);
  else if (!expr.contains("_kind"))
    throw LoadError(where + ": any is for checks");
  std::vector<std::pair<std::string, int>> vars = scope.vars ? *scope.vars : std::vector<std::pair<std::string, int>>{};
  const int bound = expr.contains("in") ? model_.throughRef(expr.at("in"), vars) : -1;
  std::vector<int> through;
  if (bound >= 0) {  // copied only when this variable ranges through one
    if (scope.through) through = *scope.through;
    through.resize(vars.size(), -1);
    through.push_back(bound);
  }
  vars.emplace_back(expr.at("var").get<std::string>(), expr.contains("in") ? -1 : expr.at("_kind").get<int>());
  TypingScope inner = scope;
  inner.vars = &vars;
  if (bound >= 0) inner.through = &through;
  if (expr.contains("where")) typeOf(expr.at("where"), inner, where);
  if (expr.at("quant") == "first")  // a member: an entity of a set, else a value of a list
    return {typeOf(expr.at("in"), scope, where).form == StaticType::Form::Set ? StaticType::Form::Entity : StaticType::Form::Unknown};
  if (expr.at("quant") == "count") return {StaticType::Form::Number};  // how many members pass (DS-1052)
  return {StaticType::Form::Bool};
}

StaticType ExpressionTyper::operation(const Json& expr, const TypingScope& scope, const std::string& where) const {
  const std::string op = expr.at("op").is_string() ? expr.at("op").get<std::string>() : "";
  if (op == "not") {
    if (!expr.contains("e")) throw LoadError(where + ": not without e");
    typeOf(expr.at("e"), scope, where);
    return {StaticType::Form::Bool};
  }
  if (!expr.contains("l") || !expr.contains("r")) throw LoadError(where + ": " + op + " without l and r");
  const StaticType l = typeOf(expr.at("l"), scope, where);
  const StaticType r = typeOf(expr.at("r"), scope, where);
  if (op == "and" || op == "or" || op == "implies" || op == "in") return {StaticType::Form::Bool};  // in: among a collection's members
  const bool order = op == "<" || op == "<=" || op == ">" || op == ">=";
  if (!order && op != "==" && op != "!=") throw LoadError(where + ": unknown op " + op);
  enumValue(l, expr.at("r"), where);
  enumValue(r, expr.at("l"), where);
  for (const StaticType& side : {l, r}) {
    const bool unordered = side.form == StaticType::Form::Set || side.form == StaticType::Form::Entity ||
                           side.form == StaticType::Form::List || side.form == StaticType::Form::Bool;
    if (order && unordered) throw LoadError(where + ": " + op + " orders a set, an entity or a bool");
  }
  return {StaticType::Form::Bool};
}

void ExpressionTyper::enumValue(const StaticType& side, const Json& other, const std::string& where) const {
  if (side.form != StaticType::Form::Enum || !other.contains("enum")) return;
  const std::string value = other.at("enum").get<std::string>();
  const Enumeration& enumeration = model_.enumAt(side.enumeration);
  if (enumeration.indexOf(value) < 0) throw LoadError(where + ": " + value + " is no value of " + enumeration.name);
}

}  // namespace dd
}  // namespace drift
