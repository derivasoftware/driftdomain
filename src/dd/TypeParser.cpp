#include "drift/dd/TypeParser.hpp"

#include "drift/dd/JsonFields.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

FieldType TypeParser::parse(const Json& written, int trait, int domain) const {
  if (written.is_object()) return enumeration(written, trait, domain);
  if (!written.is_string()) throw LoadError("type: not a string or an enum");
  FieldType type;
  type.text = base(written.get<std::string>(), domain);
  const std::string& s = type.text;
  const bool closed = !s.empty() && s.back() == '>';
  if (JsonFields::isPrimitive(s)) {
    type.form = FieldType::Form::Primitive;
    type.primitive = s;
    return type;
  }
  if (closed && s.rfind("quantity<", 0) == 0) {
    type.form = FieldType::Form::Quantity;
    return type;
  }
  if (closed && (s.rfind("list<", 0) == 0 || s.rfind("set<", 0) == 0)) return collection(type, trait, domain);
  if (closed && s.rfind("map<", 0) == 0) return map(type, domain);
  throw LoadError("type: unknown type " + s);
}

FieldType TypeParser::enumeration(const Json& written, int trait, int domain) const {
  if (!written.contains("enum") || !written.at("enum").is_string()) throw LoadError("type: bad enum type");
  FieldType type;
  type.form = FieldType::Form::Enumeration;
  type.text = written.at("enum").get<std::string>();
  type.enumeration = model_.findEnum(type.text, trait, domain);
  if (type.enumeration < 0) throw LoadError("type: unknown enum " + type.text);
  return type;
}

std::string TypeParser::base(std::string text, int domain) const {
  for (int hop = 0; domain >= 0 && hop < 8; ++hop) {
    const auto& types = model_.domain(domain).types;
    const auto found = types.find(text);
    if (found == types.end()) break;
    text = found->second;
  }
  return text;
}

// a list or set over a primitive or an enum (each member one of its values), or a list of records (maps, which may nest
// lists): checked as a list only. An element that is a type family is read as its base, as a whole type is, and the
// text says the base (DS-971)
FieldType TypeParser::collection(FieldType type, int trait, int domain) const {
  const bool list = type.text[0] == 'l';
  const std::size_t open = list ? 5 : 4;
  type.form = list ? FieldType::Form::List : FieldType::Form::Set;
  const std::string written = trimmed(type.text.substr(open, type.text.size() - open - 1));
  type.element = base(written, domain);
  const std::string s = type.text;
  if (JsonFields::isPrimitive(type.element)) {
    if (type.element != written) type.text = type.text.substr(0, open) + type.element + ">";
    return type;
  }
  if (type.element.rfind("map<", 0) != 0) {
    type.enumeration = model_.findEnum(type.element, trait, domain);
    if (type.enumeration < 0) throw LoadError("type: " + s + " is not over a primitive, an enum or a map");
    return type;
  }
  type.element = "";
  return type;
}

// a map from a primitive to a primitive; a key or value that is a type family is read as its base, and the text says
// the bases (map<text, name> with name : text is map<text, text>, DS-971)
FieldType TypeParser::map(FieldType type, int domain) const {
  const std::string s = type.text;
  type.form = FieldType::Form::Map;
  const std::string inside = s.substr(4, s.size() - 5);
  const auto comma = inside.find(',');
  if (comma == std::string::npos) throw LoadError("type: bad map " + s);
  const std::string writtenKey = trimmed(inside.substr(0, comma));
  const std::string writtenValue = trimmed(inside.substr(comma + 1));
  const std::string key = base(writtenKey, domain);
  const std::string value = base(writtenValue, domain);
  if (!JsonFields::isPrimitive(key) || !JsonFields::isPrimitive(value)) throw LoadError("type: " + s + " is not over primitives");
  if (key != writtenKey || value != writtenValue) type.text = "map<" + key + ", " + value + ">";
  type.element = value;
  return type;
}

std::string TypeParser::trimmed(std::string text) {
  text.erase(0, text.find_first_not_of(' '));
  text.erase(text.find_last_not_of(' ') + 1);
  return text;
}

}  // namespace dd
}  // namespace drift
