#include "drift/dd/JsonFields.hpp"

#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

const Json& JsonFields::member(const Json& object, const char* key, const std::string& where) {
  if (!object.is_object() || !object.contains(key)) throw LoadError(where + ": missing \"" + key + "\"");
  return object.at(key);
}

std::string JsonFields::text(const Json& object, const char* key, const std::string& where) {
  const Json& value = member(object, key, where);
  if (!value.is_string()) throw LoadError(where + ": \"" + key + "\" is not a string");
  return value.get<std::string>();
}

const Json& JsonFields::array(const Json& object, const char* key, const std::string& where) {
  const Json& value = member(object, key, where);
  if (!value.is_array()) throw LoadError(where + ": \"" + key + "\" is not an array");
  return value;
}

const Json& JsonFields::optionalArray(const Json& object, const char* key, const std::string& where) {
  static const Json kEmpty = Json::array();
  return object.contains(key) ? array(object, key, where) : kEmpty;
}

bool JsonFields::isSeverity(const std::string& name) {
  if (name.empty() || name[0] < 'a' || name[0] > 'z') return false;
  for (const char c : name)
    if (!((c >= 'a' && c <= 'z') || c == '-')) return false;
  return true;
}

drift::core::finding::Location JsonFields::location(const Json& declared) {
  drift::core::finding::Location out;
  const auto at = declared.find("location");
  if (at == declared.end() || !at->is_object()) return out;
  const auto file = at->find("file"), line = at->find("line");
  if (file == at->end() || !file->is_string() || line == at->end() || !line->is_number_integer()) return out;
  out.file = file->get<std::string>();
  out.line = line->get<int>();
  return out;
}

bool JsonFields::isPrimitive(const std::string& name) {
  return name == "text" || name == "int" || name == "float" || name == "bool" || name == "date" || name == "duration";
}

}  // namespace dd
}  // namespace drift
