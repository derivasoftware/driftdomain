// driftdomain: a field that does not validate. Pure C++: the generated model uses it with no Python.
#ifndef DRIFTDOMAIN_FIELD_ERROR_HPP
#define DRIFTDOMAIN_FIELD_ERROR_HPP

#include <string>

namespace dd {

struct FieldError {
  std::string loc;   ///< the field, dotted for nested ones (location.line)
  std::string type;  ///< Pydantic's error type: missing, string_type, int_type, enum, value_error, ...
  std::string msg;   ///< value_error: the message; enum: the expected values
};

}  // namespace dd

#endif  // DRIFTDOMAIN_FIELD_ERROR_HPP
