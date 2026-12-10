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

  /// A name without its domain and its spec, each a prefix by the same rule (DS-957): what a kind's name pattern and its
  /// revision read. driftspec:alpha:REQ-00001-1 and alpha:REQ-00001-1 are REQ-00001-1; a path keeps its :: (shop@store::Order).
  /// Two prefixes at most, a domain and a spec: a third is the local part's own, so a:b:c:REQ-1 is c:REQ-1, which no
  /// kind's pattern of a bare id matches (w2:pC, !39).
  static std::string local(const std::string& name) {
    std::string rest = name;
    for (int taken = 0; taken < 2; ++taken) {
      const std::string root = of(rest);
      if (root.empty()) break;
      rest = rest.substr(root.size() + 1);
    }
    return rest;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_QUALIFIEDROOT_HPP
