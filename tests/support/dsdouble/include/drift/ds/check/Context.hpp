// A double of ds's model (see model/Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_CHECK_CONTEXT_HPP
#define DRIFTDOMAIN_DSDOUBLE_CHECK_CONTEXT_HPP

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

/// What a check reads: the model and the metamodel that makes its findings.
class Context {
 public:
  explicit Context(const model::Model& model) : model_(model) {}
  const model::Model& model() const { return model_; }
  const model::Metamodel& metamodel() const { return metamodel_; }

 private:
  const model::Model& model_;
  model::Metamodel metamodel_;
};

}  // namespace check
}  // namespace ds
}  // namespace drift

#endif
