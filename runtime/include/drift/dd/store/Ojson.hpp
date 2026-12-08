#ifndef DRIFTDOMAIN_DD_STORE_OJSON_HPP
#define DRIFTDOMAIN_DD_STORE_OJSON_HPP

#include <nlohmann/json.hpp>

namespace drift {
namespace dd {
namespace store {

/// The JSON every generated store reads and writes: keys kept in the order written.
using Ojson = nlohmann::ordered_json;

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_OJSON_HPP
