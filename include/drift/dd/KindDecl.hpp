#ifndef DRIFTDOMAIN_DD_KINDDECL_HPP
#define DRIFTDOMAIN_DD_KINDDECL_HPP

#include <optional>
#include <string>
#include <vector>
#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Transitions.hpp"

namespace drift {
namespace dd {

/// An entity of a domain, with everything it has from its parent and its traits once merged.
struct KindDecl {
  std::string qualified;  ///< domain:name
  std::string name;
  int domain = -1;
  int parent = -1;        ///< the parent kind's id; -1 when its parent is a core base
  std::string base;       ///< the core base it descends from: static, dynamic, logic, view or finding
  Json source;            ///< the entity as the IR writes it
  bool merged = false;    ///< its parent's, its traits' and its own declarations are gathered
  bool abstract = false;  ///< no instance is of it, only of a kind derived from it (DS-974)
  std::optional<std::string> pattern;
  std::optional<std::string> revision;  ///< the suffix of a name that is its revision (DS-961); none: names carry none
  std::vector<AttributeDecl> attributes;
  std::vector<int> refs;   ///< ref ids
  std::vector<int> rules;  ///< rule ids, each once
  std::vector<Transitions> transitions;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_KINDDECL_HPP
