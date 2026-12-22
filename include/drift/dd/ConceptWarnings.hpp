#ifndef DRIFTDOMAIN_DD_CONCEPTWARNINGS_HPP
#define DRIFTDOMAIN_DD_CONCEPTWARNINGS_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// DS-1376: what a domain leaves unsaid of its concepts, the entities marked `concept`. A concept is told of when it has
/// no meaning written, when an ancestor of it is a concept too, and when no check and no rule reaches it, its own, an
/// ancestor's or a trait's. A check reaches the kinds its `for` binds, alone, in cycles or in groups; one with no `for`,
/// the kinds its any and all range over. They are advice to who writes the domain, no finding: nothing fails by them.
class ConceptWarnings {
 public:
  /// The warnings of a dd-ir/0 document, "FILE:LINE: ..." each, by the document's order of entities.
  static std::vector<std::string> of(const Json& document);

 private:
  explicit ConceptWarnings(const Json& document);
  void entity(const std::string& domain, const Json& written);
  /// The entity and its ancestors, the nearest first, by their qualified names.
  std::vector<std::string> chain(const std::string& qualified) const;
  bool reached(const std::vector<std::string>& chain) const;
  /// Every kind an expression's any and all range over, into the kinds checked.
  void ranged(const std::string& domain, const Json& expression);
  void check(const std::string& domain, const Json& written);
  static bool ruled(const Json& declared);
  static std::string qualified(const std::string& domain, const std::string& name);

  std::map<std::string, const Json*> entities_;  // by domain:name
  std::map<std::string, const Json*> traits_;    // by domain:name, one at the top of a file by its name
  std::set<std::string> checked_;                // the entities and traits a check or a layer's rule reaches
  std::vector<std::string> warnings_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CONCEPTWARNINGS_HPP
