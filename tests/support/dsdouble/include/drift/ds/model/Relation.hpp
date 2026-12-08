// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_RELATION_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_RELATION_HPP

#include <string>

namespace drift {
namespace ds {
namespace model {

/// A relation as the generated checks read it: its kind and its ends.
struct Relation {
  std::string kind;
  std::string from;
  std::string to;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
