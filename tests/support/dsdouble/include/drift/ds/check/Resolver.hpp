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

/// A type's member by its name, as ds's Resolver::member: the first t::name along its bases, the type first, each level
/// in the order its inherits relations were made (a tie at one level goes to the first base written); else, at the
/// nearest level that has any, the one overload t::name(...), two or more none (overloadsOf, DS-958).
class Resolver {
 public:
  explicit Resolver(const model::Model& model) : model_(model) {}
  const model::Entity* member(const std::string& type, const std::string& name, int argc = -1) const {
    (void)argc;
    const model::Index index = model_.index();
    const auto up = [&index](const std::string& t, std::vector<std::string>& next) {
      index.visitOfKind("inherits", [&](const model::Relation& r) {
        if (r.from == t) next.push_back(r.to);
      });
    };
    std::vector<std::string> level{type};
    std::set<std::string> seen;
    while (!level.empty()) {  // the exact name
      std::vector<std::string> next;
      for (const std::string& t : level) {
        if (!seen.insert(t).second) continue;
        if (const model::Entity* m = model_.find(t + "::" + name)) return m;
        up(t, next);
      }
      level.swap(next);
    }
    level = {type};
    seen.clear();
    while (!level.empty()) {  // the overloads
      std::vector<std::string> next;
      std::vector<const model::Entity*> found;
      for (const std::string& t : level) {
        if (!seen.insert(t).second) continue;
        const std::string bare = t + "::" + name + "(";
        index.visitOfKind("contains", [&](const model::Relation& r) {
          if (r.from == t && r.to.compare(0, bare.size(), bare) == 0 && r.to.back() == ')') found.push_back(model_.find(r.to));
        });
        up(t, next);
      }
      if (!found.empty()) return found.size() == 1 ? found.front() : nullptr;
      level.swap(next);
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
