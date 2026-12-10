#ifndef DRIFTDOMAIN_DD_VALUE_HPP
#define DRIFTDOMAIN_DD_VALUE_HPP

#include <string>
#include <vector>
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// What an expression gives.
struct Value {
  enum class Form { Bool, Number, Text, Enum, EnumLiteral, Entity, Set, List };

  Form form = Form::Bool;
  bool truth = false;
  double number = 0;
  std::string text;      ///< a text, an enum value's name or an enum literal
  int enumeration = -1;  ///< an enum value's enum
  int index = -1;        ///< an enum value's place
  int entity = -1;       ///< an instance id
  std::vector<int> set;  ///< instance ids, sorted, each once
  std::vector<int> seq;  ///< instance ids in order: a group's members
  Json raw;              ///< as written: a number, a list, a record
  Json place;            ///< a cycle: where the ref that closes it is written, {file, line}; null: unwritten (DS-1048)

  static Value boolean(bool truth);
  static Value ofEntity(int instance);
  static Value ofSet(std::vector<int> instances);
  static Value ofText(std::string text);
  static Value ofList(Json items);
  static Value ofNumber(double number, Json raw);
  /// A literal as written: a bool, a number, a list or record, or a text; null is absent (throws Absent).
  static Value literal(const Json& written);
  /// Whether it holds: a bool's value, a set that is not empty; anything else holds.
  bool holds() const;
  /// A written value as a message reads it: a text as it is, a list joined by ", ", null as nothing.
  static std::string textOf(const Json& written);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_VALUE_HPP
