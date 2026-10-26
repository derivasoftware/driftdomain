// driftdomain: a field that does not validate. Pure C++: the generated model uses it with no Python.
#pragma once

#include <string>

namespace dd {

struct FieldError {
  std::string loc;   ///< the field, dotted for nested ones (location.line)
  std::string type;  ///< Pydantic's error type: missing, string_type, int_type, enum, value_error, ...
  std::string msg;   ///< value_error: the message; enum: the expected values
};

}  // namespace dd
