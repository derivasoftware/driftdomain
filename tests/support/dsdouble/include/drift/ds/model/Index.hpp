// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_INDEX_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_INDEX_HPP

#include <functional>
#include <string>
#include <vector>

#include "drift/ds/model/Relation.hpp"

namespace drift {
namespace ds {
namespace model {

/// The model's relations by kind, visited in place, as ds's Index::visitOfKind does.
class Index {
 public:
  explicit Index(const std::vector<Relation>& relations) : relations_(relations) {}

  /// Hands `visit` every relation of `kind`, without copying it.
  void visitOfKind(const std::string& kind, const std::function<void(const Relation&)>& visit) const {
    for (const Relation& relation : relations_)
      if (relation.kind == kind) visit(relation);
  }

 private:
  const std::vector<Relation>& relations_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
