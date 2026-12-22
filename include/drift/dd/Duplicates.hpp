#ifndef DRIFTDOMAIN_DD_DUPLICATES_HPP
#define DRIFTDOMAIN_DD_DUPLICATES_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// A name declared twice in a set of files, in one file or across them, reported at both places: a trait or a layer
/// at the top, an entity, enum or trait of a domain by its name through the modules, a words entry, a tag
/// and a code of a domain by its name alone.
class Duplicates {
 public:
  /// ReadError naming every place, the second declaration first, when `trees` declare a name twice.
  static void check(const std::vector<SyntaxTree>& trees);

 private:
  void top(const SyntaxTree& tree, TSNode node);
  void scope(const SyntaxTree& tree, TSNode node, const std::string& domain, const std::vector<std::string>& modules);
  void entries(const SyntaxTree& tree, TSNode item, const std::string& domain, const std::vector<std::string>& modules);
  void declare(const std::string& key, const std::string& what, const SyntaxTree& tree, TSNode node);

  std::map<std::string, std::string> seen_;  // what is declared -> where first
  std::vector<std::string> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DUPLICATES_HPP
