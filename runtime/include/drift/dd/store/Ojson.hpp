#ifndef DRIFTDOMAIN_DD_STORE_OJSON_HPP
#define DRIFTDOMAIN_DD_STORE_OJSON_HPP

#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <cstdio>
// Windows' C library makes these three names macros of a call, and a domain may have a field called so (ds's operation has
// stdout and stderr): here they are what they stand for (DS-1370)
#if defined(stdin) && defined(stdout) && defined(stderr)
#undef stdin
#undef stdout
#undef stderr
inline FILE* const stdin = __acrt_iob_func(0);
inline FILE* const stdout = __acrt_iob_func(1);
inline FILE* const stderr = __acrt_iob_func(2);
#endif
#endif

namespace drift {
namespace dd {
namespace store {

/// The JSON every generated store reads and writes: keys kept in the order written.
using Ojson = nlohmann::ordered_json;

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_OJSON_HPP
