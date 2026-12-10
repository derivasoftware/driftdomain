#ifndef DRIFTDOMAIN_DD_FACTSOF_HPP
#define DRIFTDOMAIN_DD_FACTSOF_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/core/facts/Containment.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/core/facts/FieldClass.hpp"
#include "drift/core/facts/Perspective.hpp"
#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// A checked run as driftcore's fact base (DS-1044, delta step 10), filled from what the rules read (RuleTables): each
/// loaded kind by its qualified name, with its perspective (the core base it descends from) and its children ordered
/// when every contains ref it has is marked ordered, else keyed;
/// each ref as a relation kind, written (the .dd language marks no ref derived); each attribute
/// of a kind as a field, derived when the domain says `derived`, prose when it is text, else semantic; each instance by
/// its qualified name inside its container's, with the attributes it writes and the targets of each ref it writes, in
/// the order written, save what it contains, which are its children (one another instance holds first is a relation); each finding with its subject bound; and the frame dd and the caller give. An instance of a kind
/// no loaded domain declares keeps that kind's name as written, and an attribute its kind does not declare is a
/// semantic field of it: the facts hold what the instances write, as the rules' tables do, save a value written null,
/// which is none. A name two instances write
/// is one entity, the first's, as a ref naming it resolves; the second's refs are kept.
class FactsOf {
 public:
  /// The facts of the engine's last run and the findings it gave; `revision` is the domain's repository revision,
  /// "" when the caller gives none.
  static drift::core::facts::FactBase of(const Engine& engine, const std::vector<Reported>& findings,
                                         const std::string& revision);
  /// The base each instance's name revises, by its key, for the instances whose kind's names carry a revision.
  static std::map<std::string, std::string> lineage(const Engine& engine);
  /// How a kind's children are known: by their place when every ref it holds them by is ordered, else by name.
  static drift::core::facts::Containment containment(const Model& model, const KindDecl& kind);
  /// The perspective of a core base: static, dynamic, logic or view; a finding is judged, so logic.
  static drift::core::facts::Perspective perspective(const std::string& base);
  /// The class of an attribute: derived when the domain derives it, prose when it is text, else semantic.
  static drift::core::facts::FieldClass fieldClass(const AttributeDecl& attribute);
  /// A written value as text: a string as it is, anything else as compact JSON.
  static std::string text(const Json& written);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_FACTSOF_HPP
