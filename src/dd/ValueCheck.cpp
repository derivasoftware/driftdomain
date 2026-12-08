#include "drift/dd/ValueCheck.hpp"

#include <regex>

namespace drift {
namespace dd {

bool ValueCheck::fits(const Model& model, const FieldType& type, const Json& value) {
  switch (type.form) {
    case FieldType::Form::Enumeration: return value.is_string() && model.enumAt(type.enumeration).indexOf(value.get<std::string>()) >= 0;
    case FieldType::Form::Primitive: return primitive(type.primitive, value);
    case FieldType::Form::Quantity: return value.is_number();
    case FieldType::Form::List:
    case FieldType::Form::Set: return collection(model, type, value);
    case FieldType::Form::Map: return map(type, value);
  }
  return false;
}

bool ValueCheck::primitive(const std::string& name, const Json& value) {
  static const std::regex kDate("^\\d{4}-\\d{2}-\\d{2}$");
  if (name == "text" || name == "duration") return value.is_string();
  if (name == "int") return value.is_number_integer();
  if (name == "float") return value.is_number();
  if (name == "bool") return value.is_boolean();
  return name == "date" && value.is_string() && std::regex_search(value.get<std::string>(), kDate);
}

bool ValueCheck::collection(const Model& model, const FieldType& type, const Json& value) {
  if (!value.is_array()) return false;
  if (type.element.empty()) return true;  // records
  if (type.enumeration >= 0) {  // over an enum: each member one of its values (DS-971)
    const Enumeration& values = model.enumAt(type.enumeration);
    for (const Json& x : value)
      if (!x.is_string() || values.indexOf(x.get<std::string>()) < 0) return false;
    return true;
  }
  for (const Json& x : value)
    if (!primitive(type.element, x)) return false;
  return true;
}

bool ValueCheck::map(const FieldType& type, const Json& value) {
  if (!value.is_object()) return false;
  for (const auto& entry : value.items())
    if (!primitive(type.element, entry.value())) return false;
  return true;
}

}  // namespace dd
}  // namespace drift
