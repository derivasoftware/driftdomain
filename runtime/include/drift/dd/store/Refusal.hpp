#ifndef DRIFTDOMAIN_DD_STORE_REFUSAL_HPP
#define DRIFTDOMAIN_DD_STORE_REFUSAL_HPP

#include <cstdint>
#include <stdexcept>
#include <string>

namespace drift {
namespace dd {
namespace store {

/// What a call of a C layer ends in (DS-1363). The numbers are the layer's: one is never given another meaning.
enum class Status : std::int32_t {
  Ok = 0,
  Argument = 1,   ///< a null pointer, a number that names nothing, a name that is empty or no UTF-8
  Gone = 2,       ///< the entity is none of the store's: never made, or deleted
  Member = 3,     ///< its kind has no such field, ref or inverse
  Type = 4,       ///< a value, or an entity, that is not of the type the field or the ref takes
  Absent = 5,     ///< the field has no value
  Exists = 6,     ///< the store holds an entity of that kind and name
  Abstract = 7,   ///< no entity is of the kind, only of one derived from it
  Ambiguous = 8,  ///< the ref's name for the entity names another
  Document = 9,   ///< text that is no dd-ir/0 instance document
  Memory = 10,
  Internal = 11,
};

/// Why a store refuses a call, thrown inside its C layer and never through it: a status and a message.
class Refusal : public std::runtime_error {
 public:
  Refusal(Status status, const std::string& message) : std::runtime_error(message), status(status) {}
  const Status status;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_REFUSAL_HPP
