#ifndef DRIFTDOMAIN_DD_SCENEFACTS_HPP
#define DRIFTDOMAIN_DD_SCENEFACTS_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/scene/Tag.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ScenePart.hpp"

namespace drift {
namespace dd {

/// What a domain says that the scene writes (DS-1076): a kind's perspective, an attribute's type and source, a ref's
/// target and bounds, a kind's instances counted. A row is given as its parts and its tags, from which driftcore
/// composes its label with the notation dd declares (DS-1335, SceneWords); a kind's perspective is a tag of its unit.
class SceneFacts {
 public:

  /// The facts of a domain of the IR document, and of the instances of `instances`, when it holds any.
  SceneFacts(const Json& domain, const Json& instances);
  /// The base a kind descends from at the top of its domain: static, dynamic, logic, or another root.
  std::string perspective(const std::string& entity) const;
  /// A unit's label: its own name and, when instances are counted, how many of it the document holds: cat · 2.
  std::string unit(const std::string& name) const;
  /// An attribute's row: its name, its type, ? when optional, its default, and its source as a tag when not written.
  static ScenePart attribute(const Json& a);
  /// An attribute's type as written: a word, or the own name of the enum or kind it names.
  static std::string typeName(const Json& type);
  /// An enum's values as rows, several to a row and no row wider than kValuesWide characters: each row's first value
  /// and the row as written.
  static std::vector<std::pair<std::string, std::string>> values(const Json& declared);
  /// A ref's row: its name, its targets, its bounds, its base as the detail, derived as a tag when it is derived.
  static ScenePart ref(const Json& r);
  /// A layer's relation as a row of its from entity (DS-1345): its name, domain:entity, its bounds, its base, the tag
  /// layer NAME.
  static ScenePart relation(const Json& rel, const std::string& layer);
  /// The tag an attribute's source is: none when written, syntax or derived, a layer's (layer NAME) with its value.
  static std::vector<drift::core::scene::Tag> tagsOf(const std::string& source);
  /// A layer's relation's multiplicity at its to end: * when many, as a relation end is unless it says one, else 0..1.
  static std::string reach(const Json& rel);
  /// The entity at a relation's end, "from" or "to", as domain:entity; empty when the relation has no ends.
  static std::string end(const Json& rel, const char* side);
  /// A ref's multiplicity as the scene's links write it: 1, 0..1, * or min..max.
  static std::string multiplicity(const Json& r);
  /// A ref's targets: one, or each of a union.
  static std::vector<std::string> targets(const Json& r);
  /// The list `key` of `holder`, by reference, so that what points into it stays valid; an empty list when it has none.
  static const Json& list(const Json& holder, const char* key);
  /// The text `key` of `holder`; "" when it has none or it is no text.
  static std::string text(const Json& holder, const std::string& key);
  /// The last part of a dotted name.
  static std::string own(const std::string& name);

 private:
  static constexpr std::size_t kValuesWide = 34;
  std::map<std::string, std::string> parent_;  ///< kind -> its base
  std::map<std::string, int> counted_;  ///< kind -> its instances
  bool counting_ = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEFACTS_HPP
