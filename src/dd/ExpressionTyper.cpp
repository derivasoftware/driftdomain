#include "drift/dd/ExpressionTyper.hpp"

#include "drift/dd/CallTyper.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

void ExpressionTyper::checkModel() const {
  checkRules();
  checkChecks();
  for (const auto& entry : model_.predicates()) {
    TypingScope scope;
    scope.vars = &entry.second.params;
    typeOf(entry.second.expr, scope, "predicate " + entry.first);
  }
}

void ExpressionTyper::checkRules() const {
  for (const RuleDecl& rule : model_.rules()) {
    TypingScope scope;
    if (rule.scopeKind >= 0)
      scope.kind = rule.scopeKind;
    else
      scope.attributes = &model_.trait(rule.scopeTrait).attributes;
    typeOf(rule.expr, scope, "rule " + rule.owner + "." + (rule.name.empty() ? rule.code : rule.name));
  }
}

void ExpressionTyper::checkChecks() const {
  for (const CheckDecl& check : model_.checks()) {
    TypingScope scope;
    scope.vars = &check.vars;
    const std::string where = "check " + check.code;
    for (const Json& in : check.ins)
      if (!in.is_null() && !in.contains("cycles") && !in.contains("groups")) typeOf(in, scope, where + " for");  // a cycle or a group: no expression
    if (check.hasWhere) typeOf(check.where, scope, where + " where");
    if (check.hasAssert) typeOf(check.expr, scope, where);
    for (const auto& value : check.values) typeOf(value.second, scope, where + " values " + value.first);
    if (check.hasSubject) typeOf(check.subject, scope, where + " report at");
  }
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
    for (const auto& var : *scope.vars) {
      if (var.first != first) continue;
      if (p.size() == 1) return {StaticType::Form::Entity};
      return p.size() == 2 ? member(scope, var.second, nullptr, p[1].get<std::string>(), where) : StaticType{};
    }
  return p.size() == 1 ? member(scope, scope.kind, scope.attributes, first, where) : StaticType{};
}

StaticType ExpressionTyper::member(const TypingScope&, int kind, const std::vector<AttributeDecl>* attributes, const std::string& name,
                                   const std::string& where) const {
  if (name == "name") return {StaticType::Form::Text};
  if (const RefDecl* r = model_.unionRef(kind)) return unionMember(*r, name, where);
  if (attributes)
    for (const AttributeDecl& a : *attributes)
      if (a.name == name) return attributeType(a);
  if (kind < 0) return {};
  if (const AttributeDecl* a = model_.attributeOf(kind, name)) return attributeType(*a);
  if (model_.refOf(kind, name) || model_.hasInverse(kind, name)) return {StaticType::Form::Set};
  return {};
}

// read through a ref naming several kinds: the member must be every named kind's (DS-956)
StaticType ExpressionTyper::unionMember(const RefDecl& ref, const std::string& name, const std::string& where) const {
  std::string lacking;
  StaticType type;
  for (std::size_t k = 0; k < ref.targets.size(); ++k) {
    const int kind = ref.targets[k].kind;
    const StaticType of = kind < 0 ? StaticType{} : member(TypingScope{}, kind, nullptr, name, where);
    if (kind >= 0 && of.form == StaticType::Form::Unknown) lacking += (lacking.empty() ? "" : ", ") + ref.kindText(k);
    else if (type.form == StaticType::Form::Unknown)
      type = of;
  }
  if (!lacking.empty()) throw LoadError(where + ": " + name + " is read through " + ref.name + ", and " + lacking + " has no " + name);
  return type;
}

// the kind a quantifier's variable has over `in`: a union ref's code when `in` is v.ref of a ref naming several kinds
int ExpressionTyper::boundKind(const Json& in, const TypingScope& scope) const {
  if (!in.is_object() || !in.contains("path") || !in.at("path").is_array() || in.at("path").size() != 2 || !scope.vars) return -1;
  const Json& p = in.at("path");
  if (!p[0].is_string() || !p[1].is_string()) return -1;
  for (const auto& var : *scope.vars)
    if (var.first == p[0].get<std::string>()) return model_.boundOver(var.second, p[1].get<std::string>());
  return -1;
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
  vars.emplace_back(expr.at("var").get<std::string>(), expr.contains("in") ? boundKind(expr.at("in"), scope) : expr.at("_kind").get<int>());
  TypingScope inner = scope;
  inner.vars = &vars;
  if (expr.contains("where")) typeOf(expr.at("where"), inner, where);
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
