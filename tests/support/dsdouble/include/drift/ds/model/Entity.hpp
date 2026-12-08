// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_ENTITY_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_ENTITY_HPP

#include <map>
#include <string>

#include "drift/core/finding/Location.hpp"
#include "drift/ds/model/Kind.hpp"

namespace drift {
namespace ds {
namespace model {

/// An entity as the generated checks read it: its kind, identity, written fields and place.
struct Entity {
  Kind kind = Kind::Package;
  std::string id;
  std::map<std::string, std::string> fields;
  drift::core::finding::Location location;
  bool expected = false;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
