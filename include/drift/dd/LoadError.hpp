#ifndef DRIFTDOMAIN_DD_LOADERROR_HPP
#define DRIFTDOMAIN_DD_LOADERROR_HPP

#include <stdexcept>

namespace drift {
namespace dd {

/// What stops the engine loading: an IR or an instance document that breaks the dd-ir/0 contract, said where.
class LoadError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_LOADERROR_HPP
