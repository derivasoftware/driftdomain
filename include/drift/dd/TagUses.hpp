#ifndef DRIFTDOMAIN_DD_TAGUSES_HPP
#define DRIFTDOMAIN_DD_TAGUSES_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// DS-1376: the semantic groups a domain declares with `tag` and the ones its entities say they are in with `tags`. A
/// domain is one over all its files, so a group declared in one is used in another. Refused, each where it is written:
/// a group an entity names and no `tag` of its domain declares, one it names twice, and a `tag` named as a word dd
/// itself writes in its scene, which a style's rule could not tell apart.
class TagUses {
 public:
  /// Every refusal of `trees`, in the order read; the document's reader says them with its others, at once.
  static std::vector<std::string> refused(const std::vector<SyntaxTree>& trees);

 private:
  void declared(const SyntaxTree& tree, TSNode node, const std::string& domain);
  void used(const SyntaxTree& tree, TSNode node, const std::string& domain);
  void entity(const SyntaxTree& tree, TSNode node, const std::string& domain);

  std::map<std::string, std::set<std::string>> tags_;  // domain -> its groups
  std::vector<std::string> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TAGUSES_HPP
