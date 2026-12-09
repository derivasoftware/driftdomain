#ifndef DRIFTDOMAIN_DD_STORE_QUALIFIEDROOT_HPP
#define DRIFTDOMAIN_DD_STORE_QUALIFIEDROOT_HPP

#include <cstddef>
#include <string>

namespace drift {
namespace dd {
namespace store {

/// The domain prefix of a written name: the one split rule every part of a generated store reads a name by (DS-957),
/// the same as driftcore's QualifiedNames::split, which the engine uses (the runtime links no driftcore). Keep the two
/// in step: tests/fixtures/engine/roots.json is the table both are held to (DS-1004).
class QualifiedRoot {
 public:
  /// The name before the first colon, when that colon is single and followed by something other than `/`, and the
  /// name has no space, tab or @ before it; else empty. A path's `::` (driftcore@drift@core::finding::Location) is no
  /// domain, and neither is a URL's `://`.
  static std::string of(const std::string& name) {
    const std::size_t colon = name.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= name.size()) return "";
    if (name[colon + 1] == ':' || name[colon + 1] == '/') return "";
    const std::string prefix = name.substr(0, colon);
    return prefix.find_first_of(" \t@") == std::string::npos ? prefix : "";
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_QUALIFIEDROOT_HPP
