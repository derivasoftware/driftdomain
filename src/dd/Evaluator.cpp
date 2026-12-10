#include "drift/dd/Evaluator.hpp"

#include <algorithm>

#include "drift/dd/Absent.hpp"
#include "drift/dd/Calls.hpp"
#include "drift/dd/Comparison.hpp"

namespace drift {
namespace dd {

Evaluator Evaluator::with(const std::string& var, const Value& member) const {
  Evaluator inner = *this;
  inner.vals.emplace_back(var, member);
  return inner;
}

Evaluator Evaluator::withInstance(const std::string& var, int instance) const {
  Evaluator inner = *this;
  inner.vars.emplace_back(var, instance);
  return inner;
}

const Value* Evaluator::val(const std::string& name) const {
  for (const auto& bound : vals)
    if (bound.first == name) return &bound.second;
  return nullptr;
}

int Evaluator::var(const std::string& name) const {
  for (const auto& bound : vars)
    if (bound.first == name) return bound.second;
  return -1;
}

std::vector<Value> Evaluator::refTargets(int instance, const std::string& ref) const {
  std::vector<Value> out;
  const Instance& in = workspace_.instance(instance);
  if (!in.refs.contains(ref)) return out;
  const std::vector<int> to = workspace_.navigate(instance, ref);
  for (const Json& written : in.refs.at(ref)) {
    const std::string name = written.get<std::string>();
    int hit = -1;
    for (const int t : to)
      if (workspace_.instance(t).name == name || workspace_.instance(t).qualified == name) hit = t;
    out.push_back(hit >= 0 ? Value::ofEntity(hit) : Value::ofText(name));
  }
  return out;
}

std::vector<Value> Evaluator::elements(const Json& expr) {
  if (expr.contains("path") && expr.at("path").size() == 2) {
    const int i = var(expr.at("path")[0].get<std::string>());
    const std::string member = expr.at("path")[1].get<std::string>();
    const int kind = i >= 0 ? workspace_.instance(i).kind : -1;
    if (kind >= 0 && workspace_.model().refOf(kind, member)) return refTargets(i, member);
  }
  std::vector<Value> out;
  const Value c = eval(expr);
  if (!c.seq.empty())  // an ordered list of entities (a group, its rest)
    for (const int t : c.seq) out.push_back(Value::ofEntity(t));
  else if (c.form == Value::Form::Set)
    for (const int t : c.set) out.push_back(Value::ofEntity(t));
  else if (c.form == Value::Form::List && c.raw.is_array())
    for (const Json& j : c.raw) out.push_back(Value::literal(j));
  return out;
}

Value Evaluator::eval(const Json& expr) {
  if (expr.contains("lit")) return Value::literal(expr.at("lit"));
  if (expr.contains("enum")) {
    Value v = Value::ofText(expr.at("enum").get<std::string>());
    v.form = Value::Form::EnumLiteral;
    return v;
  }
  if (expr.contains("path")) return path(expr.at("path"));
  if (expr.contains("quant") && expr.at("quant") == "all") return all(expr);
  if (expr.contains("quant") && expr.at("quant") == "first") return firstIn(expr);
  if (expr.contains("quant") && expr.at("quant") == "count") return countIn(expr);
  if (expr.contains("quant") && expr.contains("in")) return anyIn(expr);
  if (expr.contains("quant")) return anyOf(expr);
  if (expr.contains("call")) return Calls(*this).call(expr);
  return operation(expr);
}

bool Evaluator::passes(Evaluator& inner, const Json& expr) {
  try {
    return !expr.contains("where") || inner.eval(expr.at("where")).holds();
  } catch (const Absent&) {
    return false;
  }
}

// every instance of the kind, or every member, passes where
Value Evaluator::all(const Json& expr) {
  std::vector<Value> members;
  if (expr.contains("in")) {
    members = elements(expr.at("in"));
  } else {
    const int kind = expr.at("_kind").get<int>();
    for (int i = 0; i < workspace_.count(); ++i)
      if (workspace_.instance(i).kind >= 0 && workspace_.model().isA(workspace_.instance(i).kind, kind)) members.push_back(Value::ofEntity(i));
  }
  const std::string var = expr.at("var").get<std::string>();
  for (const Value& m : members) {
    Evaluator inner = with(var, m);
    if (!passes(inner, expr)) return Value::boolean(false);
  }
  return Value::boolean(true);
}

// any over a collection: some member passes where
Value Evaluator::anyIn(const Json& expr) {
  const std::string var = expr.at("var").get<std::string>();
  for (const Value& m : elements(expr.at("in"))) {
    Evaluator inner = with(var, m);
    if (passes(inner, expr)) return Value::boolean(true);
  }
  return Value::boolean(false);
}

// first over a collection: the first member that passes where, in the collection's order; absent when none (DS-973)
Value Evaluator::firstIn(const Json& expr) {
  const std::string var = expr.at("var").get<std::string>();
  for (const Value& m : elements(expr.at("in"))) {
    Evaluator inner = with(var, m);
    if (passes(inner, expr)) return m;
  }
  throw Absent{};
}

// count over a collection: how many members pass where, a member whose where reads an absent not among them (DS-1052)
Value Evaluator::countIn(const Json& expr) {
  const std::string var = expr.at("var").get<std::string>();
  std::size_t n = 0;
  for (const Value& m : elements(expr.at("in"))) {
    Evaluator inner = with(var, m);
    if (passes(inner, expr)) ++n;
  }
  return Value::ofNumber(static_cast<double>(n), n);
}

// any: some instance of the kind passes where (one that reads an absent: does not)
Value Evaluator::anyOf(const Json& expr) {
  const int kind = expr.at("_kind").get<int>();
  const std::string var = expr.at("var").get<std::string>();
  for (int i = 0; i < workspace_.count(); ++i) {
    if (workspace_.instance(i).kind < 0 || !workspace_.model().isA(workspace_.instance(i).kind, kind)) continue;
    Evaluator inner = withInstance(var, i);
    if (passes(inner, expr)) return Value::boolean(true);
  }
  return Value::boolean(false);
}

Value Evaluator::operation(const Json& expr) {
  const std::string op = expr.at("op").get<std::string>();
  if (op == "not") return Value::boolean(!eval(expr.at("e")).holds());
  // eager: both sides are evaluated, so an absent optional anywhere skips
  const Value l = eval(expr.at("l"));
  const Value r = eval(expr.at("r"));
  if (op == "in") return among(l, r);
  if (op == "and") return Value::boolean(l.holds() && r.holds());
  if (op == "or") return Value::boolean(l.holds() || r.holds());
  if (op == "implies") return Value::boolean(!l.holds() || r.holds());
  return Value::boolean(Comparison(workspace_.model()).compare(op, l, r));
}

// l among r's members: an entity in a set, a value in a list
Value Evaluator::among(const Value& l, const Value& r) const {
  if (r.form == Value::Form::Set) return Value::boolean(l.form == Value::Form::Entity && Comparison::memberOf(r, l));
  if (r.form != Value::Form::List || !r.raw.is_array()) return Value::boolean(false);
  const bool named = l.form == Value::Form::Text || l.form == Value::Form::Enum || l.form == Value::Form::EnumLiteral;
  const Json needle = l.form == Value::Form::Entity ? Json(workspace_.instance(l.entity).name) : named ? Json(l.text) : l.raw;
  for (const Json& x : r.raw)
    if (x == needle) return Value::boolean(true);
  return Value::boolean(false);
}

Value Evaluator::enumValue(const AttributeDecl& attribute, const Json& written) const {
  Value v = Value::ofText(written.get<std::string>());
  v.form = Value::Form::Enum;
  v.enumeration = attribute.type.enumeration;
  v.index = workspace_.model().enumAt(v.enumeration).indexOf(v.text);
  return v;
}

Value Evaluator::attributeValue(int instance, const std::string& member) const {
  const Instance& in = workspace_.instance(instance);
  if (member == "name") return Value::ofText(in.name);
  const Model& model = workspace_.model();
  if (const AttributeDecl* a = model.attributeOf(in.kind, member)) {
    const auto found = in.values.find(member);
    if (found == in.values.end()) throw Absent{};
    if (a->type.form == FieldType::Form::Enumeration) return enumValue(*a, found->second);
    if (found->second.is_array() || found->second.is_object()) return Value::ofList(found->second);
    return Value::literal(found->second);
  }
  if (model.refOf(in.kind, member) || model.hasInverse(in.kind, member)) return Value::ofSet(workspace_.navigate(instance, member));
  throw Absent{};  // nothing declares it: read as absent
}

std::pair<int, std::string> Evaluator::locate(const Json& path) const {
  const std::string first = path[0].get<std::string>();
  const int v = var(first);
  if (v >= 0) return {v, path.size() > 1 ? path[1].get<std::string>() : std::string()};
  if (self < 0) throw Absent{};  // a check has no instance of its own: a name no variable binds reads as absent (DS-987)
  return {self, first};
}

// a member of a bound element: a resolved target's attribute, a record's field; one it does not write is absent
Value Evaluator::elementMember(const Value& bound, const Json& path) const {
  if (path.size() == 1) return bound;
  if (bound.form == Value::Form::Entity) return attributeValue(bound.entity, path[1].get<std::string>());
  if (bound.form == Value::Form::List && bound.raw.is_object()) {
    const std::string member = path[1].get<std::string>();
    if (!bound.raw.contains(member)) throw Absent{};
    return Value::literal(bound.raw.at(member));
  }
  throw Absent{};  // a member of an open target or of a plain value: absent
}

Value Evaluator::path(const Json& path) {
  if (const Value* bound = val(path[0].get<std::string>())) return elementMember(*bound, path);
  const auto located = locate(path);
  if (located.second.empty()) return Value::ofEntity(located.first);
  return attributeValue(located.first, located.second);
}

std::string Evaluator::text(const Value& value, int domain) const {
  switch (value.form) {
    case Value::Form::Bool: return value.truth ? "true" : "false";
    case Value::Form::Number:
    case Value::Form::List: return Value::textOf(value.raw);
    case Value::Form::Text:
    case Value::Form::Enum:
    case Value::Form::EnumLiteral: return value.text;
    case Value::Form::Entity: return workspace_.display(value.entity, domain);
    case Value::Form::Set: break;
  }
  std::vector<std::string> names;
  for (const int i : value.set) names.push_back(workspace_.display(i, domain));
  std::sort(names.begin(), names.end());
  std::string out;
  for (std::size_t k = 0; k < names.size(); ++k) out += (k ? ", " : "") + names[k];
  return out;
}

}  // namespace dd
}  // namespace drift
