#ifndef DRIFTDOMAIN_DD_FIELDTYPE_HPP
#define DRIFTDOMAIN_DD_FIELDTYPE_HPP

#include <string>

namespace drift {
namespace dd {

/// The type of an attribute: a primitive, an enum, a quantity, or a list, set or map over primitives.
struct FieldType {
  enum class Form { Primitive, Enumeration, Quantity, List, Set, Map };

  Form form = Form::Primitive;
  std::string primitive;  ///< text, int, float, bool, date or duration (Primitive)
  int enumeration = -1;   ///< the enum's id (Enumeration), or a list's or set's over an enum (DS-971)
  std::string text;       ///< the type as the IR writes it, a type family read as its base: list<text>, label
  std::string element;    ///< a list's or set's element, a map's value; empty for a list of records
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_FIELDTYPE_HPP
