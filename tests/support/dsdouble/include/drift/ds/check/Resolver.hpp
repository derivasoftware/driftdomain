// A double of ds's model (see model/Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_CHECK_RESOLVER_HPP
#define DRIFTDOMAIN_DSDOUBLE_CHECK_RESOLVER_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// A type's member by its name, as ds's Resolver::member: the type's own, else the nearest base's along inherits, a
/// level at a time; one of that name at the nearest level that has any is the member, two or more none (DS-958).
class Resolver {
 public:
  explicit Resolver(const model::Model& model) : model_(model) {}
  const model::Entity* member(const std::string& type, const std::string& name, int argc = -1) const {
    (void)argc;
    std::vector<std::string> level{type};
    std::set<std::string> seen{type};
    const model::Index index = model_.index();
    while (!level.empty()) {
      std::vector<const model::Entity*> named;
      std::vector<std::string> next;
      for (const std::string& t : level) {
        index.visitOfKind("contains", [&](const model::Relation& r) {
          const model::Entity* held = r.from == t ? model_.find(r.to) : nullptr;
          if (held != nullptr && held->name == name) named.push_back(held);
        });
        index.visitOfKind("inherits", [&](const model::Relation& r) {
          if (r.from == t && seen.insert(r.to).second) next.push_back(r.to);
        });
      }
      if (!named.empty()) return named.size() == 1 ? named.front() : nullptr;
      level = next;
    }
    return nullptr;
  }

 private:
  const model::Model& model_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
