#include "drift/dd/Comparison.hpp"

#include <algorithm>

namespace drift {
namespace dd {

using Form = Value::Form;

bool Comparison::memberOf(const Value& set, const Value& entity) { return std::binary_search(set.set.begin(), set.set.end(), entity.entity); }

bool Comparison::compare(const std::string& op, const Value& l, const Value& r) const {
  if (op == "==") return equal(l, r);
  if (op == "!=") return !equal(l, r);
  const int c = order(l, r);
  if (op == "<") return c < 0;
  if (op == "<=") return c <= 0;
  if (op == ">") return c > 0;  // as the PoC: values in no order (2) read as greater
  return c >= 0;
}

bool Comparison::equal(const Value& l, const Value& r) const {
  if (l.form == Form::Set && r.form == Form::Entity) return memberOf(l, r);
  if (l.form == Form::Entity && r.form == Form::Set) return memberOf(r, l);
  if (l.form == Form::Set && r.form == Form::Set) return l.set == r.set;
  if (l.form == Form::Entity && r.form == Form::Entity) return l.entity == r.entity;
  return order(l, r) == 0;
}

int Comparison::indexIn(const Value& value, const Value& other) const {
  if (other.form == Form::Enum && other.enumeration == value.enumeration) return other.index;
  if (other.form == Form::EnumLiteral || other.form == Form::Text) return model_.enumAt(value.enumeration).indexOf(other.text);
  return -1;
}

int Comparison::enumOrder(const Value& l, const Value& r) const {
  const bool left = l.form == Form::Enum;
  const Value& value = left ? l : r;
  const int other = indexIn(value, left ? r : l);
  if (other < 0) return 2;
  return left ? three(value.index, other) : three(other, value.index);
}

int Comparison::order(const Value& l, const Value& r) const {
  if (l.form == Form::Enum || r.form == Form::Enum) return enumOrder(l, r);
  if (l.form == Form::Number && r.form == Form::Number) return three(l.number, r.number);
  const bool lText = l.form == Form::Text || l.form == Form::EnumLiteral;
  const bool rText = r.form == Form::Text || r.form == Form::EnumLiteral;
  if (lText && rText) return three(l.text, r.text);
  if (l.form == Form::Bool && r.form == Form::Bool) return three(l.truth, r.truth);
  if (l.form == Form::List && r.form == Form::List) return l.raw == r.raw ? 0 : 2;
  return 2;
}

}  // namespace dd
}  // namespace drift
