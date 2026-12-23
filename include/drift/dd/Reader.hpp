#ifndef DRIFTDOMAIN_DD_READER_HPP
#define DRIFTDOMAIN_DD_READER_HPP

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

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
  /// The domains of `paths` as instances of `language`, the document of the domain that describes the .dd language
  /// (DesignInstances); ReadError as document() gives it, and when that domain does not describe what is written.
  static Json instancesOf(const std::vector<std::string>& paths, const Json& language);
  /// The name each file of `texts` has in the document: its path under the deepest folder holding them all (DS-1328).
  static std::vector<std::string> sources(const std::vector<std::pair<std::string, std::string>>& texts);
  /// The document as the PoC writes it: indented by two, UTF-8 as is, a newline at the end.
  static std::string written(const Json& document);

 private:
  static std::vector<std::pair<std::string, std::string>> texts(const std::vector<std::string>& paths);
  /// What `read` makes of the trees of `texts`, which live as long as it.
  static Json parsed(const std::vector<std::pair<std::string, std::string>>& texts, bool clauses,
                     const std::function<Json(const std::vector<SyntaxTree>&)>& read);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_READER_HPP
