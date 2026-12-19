#ifndef DRIFTDOMAIN_DD_SCENEFACTS_HPP
#define DRIFTDOMAIN_DD_SCENEFACTS_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// What a domain says that ds's scene document has no field for yet (DS-1076): a kind's perspective, an attribute's
/// type and source, a ref's target and bounds, a kind's instances counted. Written into the document's existing
/// fields (category, label, stereotype) here and nowhere else, so that the core's tags (the delta roadmap's §3.3)
/// replace this one class (w2:p3, code-f3).
class SceneFacts {
 public:
  /// The facts of a domain of the IR document, and of the instances of `instances`, when it holds any.
  SceneFacts(const Json& domain, const Json& instances);
  /// The base a kind descends from at the top of its domain: static, dynamic, logic, or another root.
  std::string perspective(const std::string& entity) const;
  /// Each kind's perspective, a trait's "trait" and an enum's "enum", for the viewer to group by.
  std::vector<std::pair<std::string, std::string>> categories() const;
  /// A unit's label: its own name and, when instances are counted, how many of it the document holds: cat · 2.
  std::string unit(const std::string& name) const;
  /// An attribute's row: name: type, ? when optional, its default, and its source when not written.
  static std::string attribute(const Json& a);
  /// An attribute's type as written: a word, or the own name of the enum or kind it names.
  static std::string typeName(const Json& type);
  /// An enum's values as rows, several to a row and no row wider than kValuesWide characters: each row's first value
  /// and the row as written.
  static std::vector<std::pair<std::string, std::string>> values(const Json& declared);
  /// A ref's row: name -> target [bounds], its base after a colon when it has one, «derived» when it is derived.
  static std::string ref(const Json& r);
  /// A layer's relation as a row of its from entity (DS-1345): name -> domain:entity [bounds] : base «layer NAME».
  static std::string relation(const Json& rel, const std::string& layer);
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
  std::vector<std::string> traits_;
  std::vector<std::string> enums_;
  std::map<std::string, int> counted_;  ///< kind -> its instances
  bool counting_ = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEFACTS_HPP
