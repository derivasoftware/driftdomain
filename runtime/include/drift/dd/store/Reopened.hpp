#ifndef DRIFTDOMAIN_DD_STORE_REOPENED_HPP
#define DRIFTDOMAIN_DD_STORE_REOPENED_HPP

#include <string>

namespace drift {
namespace dd {
namespace store {

/// A value an instance writes twice differently that cannot add up: W-ATTR-REOPENED's instance, attribute and message.
struct Reopened {
  int id;  ///< the instance's place among the document's, read as one each; in a store, its id
  std::string attribute;
  std::string message;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_REOPENED_HPP
