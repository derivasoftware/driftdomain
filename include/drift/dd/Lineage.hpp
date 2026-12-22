#ifndef DRIFTDOMAIN_DD_LINEAGE_HPP
#define DRIFTDOMAIN_DD_LINEAGE_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// What each kind of a document descends from (DS-1375): a rule written on a base or a trait, or a check over one, is
/// also a rule of every kind that has it above. Each entity and trait is named as the scene names its unit, domain:name.
class Lineage {
 public:
  explicit Lineage(const Json& ir);
  /// A kind and what it has its rules from, the nearest first and each once: itself, its traits, then its base's.
  std::vector<std::string> of(const std::string& unit) const;
  /// Every entity and trait of the document, in the order it holds them.
  const std::vector<std::string>& units() const;

 private:
  std::vector<std::string> units_;
  std::map<std::string, std::vector<std::string>> traits_;  ///< an entity -> the traits it uses
  std::map<std::string, std::string> base_;                 ///< an entity -> its base, when a kind of the document
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_LINEAGE_HPP
