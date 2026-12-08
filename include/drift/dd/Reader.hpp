#ifndef DRIFTDOMAIN_DD_READER_HPP
#define DRIFTDOMAIN_DD_READER_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace drift {
namespace dd {

using Json = nlohmann::ordered_json;

/// What stops a domain being read: a syntax error, a name declared twice, an order naming no entity. Its message is
/// every place, one per line, `file:line:column: what`.
class ReadError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// The .dd files of a set of domains read through driftcore into one dd-ir/0 domain document (DS-598): the PoC's
/// reader (syntax/reader/dd_read.py, `domain`) in C++, its document key for key and in its order, so the engine and
/// the generator read what they read from the Python reader. A domain reopened in several files is one domain.
class Reader {
 public:
  /// The files named, each a .dd file or a folder standing for every .dd under it, sorted (a path means nothing:
  /// modules are declared in the files).
  static std::vector<std::string> files(const std::vector<std::string>& named);
  /// The domain document of `paths`, read in that order; ReadError when one does not parse or the set does not read.
  static Json document(const std::vector<std::string>& paths);
  /// The document as the PoC writes it: indented by two, UTF-8 as is, a newline at the end.
  static std::string written(const Json& document);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_READER_HPP
