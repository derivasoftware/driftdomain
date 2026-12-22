#ifndef DRIFTDOMAIN_DD_READER_HPP
#define DRIFTDOMAIN_DD_READER_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// The .dd files of a set of domains read through driftcore into one dd-ir/0 domain document (DS-598): the PoC's
/// reader (spike/dd-poc-syntax, syntax/reader/dd_read.py, `domain`) in C++, its document key for key and in its order.
class Reader {
 public:
  /// The files named, each a .dd file or a folder standing for every .dd under it, sorted (a path means nothing:
  /// modules are declared in the files).
  static std::vector<std::string> files(const std::vector<std::string>& named);
  /// The domain document of `paths`, read in that order; ReadError when one cannot be read or does not parse, or
  /// the set does not read. With `clauses`, each check carries its clauses as written, last among its keys (DS-1374).
  static Json document(const std::vector<std::string>& paths, bool clauses = false);
  /// The document of files given as (path, text), read from memory (DS-1044): nothing touches the disk.
  static Json documentOf(const std::vector<std::pair<std::string, std::string>>& texts, bool clauses = false);
  /// The name each file of `texts` has in the document: its path under the deepest folder holding them all (DS-1328).
  static std::vector<std::string> sources(const std::vector<std::pair<std::string, std::string>>& texts);
  /// The document as the PoC writes it: indented by two, UTF-8 as is, a newline at the end.
  static std::string written(const Json& document);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_READER_HPP
