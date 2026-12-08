#ifndef DRIFTDOMAIN_DD_READERROR_HPP
#define DRIFTDOMAIN_DD_READERROR_HPP

#include <stdexcept>

namespace drift {
namespace dd {

/// What stops a domain being read: a file that cannot be read or does not parse, a name declared twice, an order
/// naming no entity. Its message is every place, one per line, `file:line:column: what`, as the PoC's reader says it.
class ReadError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_READERROR_HPP
