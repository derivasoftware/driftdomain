// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_ENTITY_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_ENTITY_HPP

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/ds/model/Kind.hpp"

namespace drift {
namespace ds {
namespace model {

/// A parameter as ds reads it once from the syntax: its name, its type and its default, "" when not written (DS-1063).
struct Param {
  std::string name;
  std::string type;
  std::string defaultValue;
};

/// An entity as the generated checks read it: its kind, identity, written fields, place, name, flags and parameters.
struct Entity {
  Kind kind = Kind::Package;
  std::string id;
  std::map<std::string, std::string> fields;
  drift::core::finding::Location location;
  bool expected = false;
  std::string name;  ///< as written: what a message names it by when not its identity (a diagram's, DS-1029)
  std::vector<std::string> flags;  ///< a bool attribute written true, as ds keeps it (R19): dataclass, abstract (DS-1049)
  std::vector<Param> params;  ///< an operation's parameters, as ds's Entity::params (DS-1063)

  /// Whether it carries `flag`, as ds's Entity::has.
  bool has(const std::string& flag) const { return std::find(flags.begin(), flags.end(), flag) != flags.end(); }
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
