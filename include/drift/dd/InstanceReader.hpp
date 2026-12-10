#ifndef DRIFTDOMAIN_DD_INSTANCEREADER_HPP
#define DRIFTDOMAIN_DD_INSTANCEREADER_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// Instances written in .dd files, in the generic block syntax (`requirement REQ-00001-1 { title: "…" @refines X }`),
/// read into a dd-ir/0 instance document as the PoC's reader reads them (spike/dd-poc-syntax, syntax/reader/dd_read.py,
/// `instances`), key for key and in its order (DS-963): each instance its kind (a bare kind is the domain's), its name,
/// its fields as attributes, its links as refs, and where it is written (the file relative to the folder read, or the
/// file's name, and the line). --before (history) is not read (DS-1022).
class InstanceReader {
 public:
  /// The instance document of a .dd file or of a folder (every .dd under it, by folder then by name; a file whose name
  /// starts with a dot left out, every folder walked, a hidden one too, as the PoC walks them). `domain` is the
  /// domain a bare kind is of; "" when the domains loaded are several, and a bare kind is refused (LoadError) naming
  /// where it is written. ReadError when a file cannot be read or does not parse.
  static Json document(const std::string& path, const std::string& domain);

 private:
  static std::vector<std::pair<std::string, std::string>> files(const std::string& path);
  static void read(const SyntaxTree& tree, const std::string& relative, const std::string& domain, Json& out);
  static std::string name(const SyntaxTree& tree, TSNode node, const std::string& kind);
  static Json value(const SyntaxTree& tree, TSNode node);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_INSTANCEREADER_HPP
