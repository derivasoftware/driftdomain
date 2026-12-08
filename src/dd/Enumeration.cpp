#include "drift/dd/Enumeration.hpp"

namespace drift {
namespace dd {

int Enumeration::indexOf(const std::string& value) const {
  for (std::size_t i = 0; i < values.size(); ++i)
    if (values[i] == value) return static_cast<int>(i);
  return -1;
}

}  // namespace dd
}  // namespace drift
