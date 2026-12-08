#ifndef DRIFTDOMAIN_DD_VALUECHECK_HPP
#define DRIFTDOMAIN_DD_VALUECHECK_HPP

#include <string>

#include "drift/dd/FieldType.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// Whether a written value is of an attribute's type: an enum's value, a primitive (a date as YYYY-MM-DD), a number
/// for a quantity, a list or set over its primitive (any list of records), a map over its primitive.
class ValueCheck {
 public:
  static bool fits(const Model& model, const FieldType& type, const Json& value);
  static bool primitive(const std::string& name, const Json& value);

 private:
  static bool collection(const Model& model, const FieldType& type, const Json& value);
  static bool map(const FieldType& type, const Json& value);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_VALUECHECK_HPP
