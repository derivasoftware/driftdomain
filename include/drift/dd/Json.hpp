#ifndef DRIFTDOMAIN_DD_JSON_HPP
#define DRIFTDOMAIN_DD_JSON_HPP

#include "nlohmann/json.hpp"

namespace drift {
namespace dd {

/// dd-ir/0 as JSON, its keys in the order written: the PoC's reader writes them in that order, and so does this one.
using Json = nlohmann::ordered_json;

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_JSON_HPP
