// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_RELATION_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_RELATION_HPP

#include <string>

#include "drift/core/finding/Location.hpp"

namespace drift {
namespace ds {
namespace model {

/// A relation as the generated checks read it: its kind, its ends and where it is written.
struct Relation {
  std::string kind;
  std::string from;
  std::string to;
  drift::core::finding::Location location;  ///< where it is written, as ds's Relation (a cycle's place, DS-1051)
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
