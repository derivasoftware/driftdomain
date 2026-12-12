// A double of ds's model (see model/Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_CHECK_CONTEXT_HPP
#define DRIFTDOMAIN_DSDOUBLE_CHECK_CONTEXT_HPP

#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace check {

/// What a check reads: the model and the metamodel that makes its findings.
class Context {
 public:
  explicit Context(const model::Model& model) : model_(model), resolver_(model) {}
  const model::Model& model() const { return model_; }
  const model::Metamodel& metamodel() const { return metamodel_; }
  const Resolver& resolver() const { return resolver_; }
  /// ds binds the declared entities of `reads` to the finding (DS-1121); the double hands the finding back as made, its
  /// tests reading code, subject, message and place only.
  drift::core::finding::Finding bound(drift::core::finding::Finding finding, const std::vector<std::string>& /*reads*/) const {
    return finding;
  }

 private:
  const model::Model& model_;
  model::Metamodel metamodel_;
  Resolver resolver_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
