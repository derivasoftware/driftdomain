#ifndef DRIFTDOMAIN_DD_STORE_STOREFINDING_HPP
#define DRIFTDOMAIN_DD_STORE_STOREFINDING_HPP

#include <cstdint>
#include <string>
#include <tuple>

namespace drift {
namespace dd {
namespace store {

/// A finding in the IR's form: what a generated store reports, ordered as its document lists them.
struct StoreFinding {
  std::string code;
  std::string severity;
  std::string subject;
  std::string message;
  std::string file;
  std::int64_t line = 0;
  bool located = false;
  int id = -1;  ///< the instance it is about, -1 for none; no part of the document (DS-1363)
  /// The document's order: an unlocated finding first, then by file, line, code, subject and message; of two
  /// that read alike, the one about the instance loaded first.
  static bool before(const StoreFinding& a, const StoreFinding& b) {
    return std::tie(a.located, a.file, a.line, a.code, a.subject, a.message, a.id) <
           std::tie(b.located, b.file, b.line, b.code, b.subject, b.message, b.id);
  }
  bool operator==(const StoreFinding& o) const {
    return std::tie(located, file, line, code, severity, subject, message) ==
           std::tie(o.located, o.file, o.line, o.code, o.severity, o.subject, o.message);
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_STOREFINDING_HPP
