#ifndef DRIFTDOMAIN_DD_DESIGNFACTS_HPP
#define DRIFTDOMAIN_DD_DESIGNFACTS_HPP

#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/FactWords.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// One thing a design declares: its kind, its name, where it is written and its place among all of them.
struct PlacedDesign {
  std::string kind;
  std::string name;
  drift::core::finding::Location location;
  std::size_t order = 0;
};

/// DS-1379: the design of a dd-ir/0 document as the facts its rules are evaluated over, in the metadomain's kinds:
/// modules, entities, traits, enums, their attributes and refs, tags and diagnostics, each inside what it is written
/// in; and base, items, target, tagged and about, with what is inherited followed (REQ-01785-1). A base holds what every
/// name names, so a rule's names are resolved here too.
class DesignFacts {
 public:
  explicit DesignFacts(const Json& document);

  /// A rule, inside its module, with its severity, so that the evaluator reads it; before facts() is asked.
  std::string rule(const std::string& domain, const Json& written);
  /// The same of a definition a rule applies.
  std::string definition(const std::string& domain, const Json& written);
  /// The facts, sealed the first time they are asked.
  const drift::core::facts::FactBase& facts();
  /// The words the core's rules read the facts by.
  static drift::core::rules::FactWords words();
  /// The identity a name written in a module of a domain stands for, the module's first, then outwards; `tag`: a tag
  /// before anything else of that name. "" when nothing is named so.
  std::string named(const std::string& name, const std::string& domain, const std::vector<std::string>& modules, bool tag) const;
  bool holds(const std::string& id) const { return placed_.count(id) > 0; }
  /// How a message names it: its name as a reader of `domain` writes it.
  std::string said(const std::string& id, const std::string& domain) const;
  /// What it is, as a message says it: its kind, or concept when the entity is one.
  std::string kindSaid(const std::string& id) const;
  /// The entity, the trait or the enum it is or belongs to; "" for what no box holds: a module, a tag, a diagnostic.
  std::string box(const std::string& id) const;
  drift::core::finding::Location location(const std::string& id) const;
  /// Its place among all that is declared, in the document's order.
  std::size_t order(const std::string& id) const;
  /// Every name an entity, a trait or an enum is declared by, its modules left out.
  const std::set<std::string>& names() const { return names_; }

 private:
  std::string formula(const char* kind, const std::string& domain, const Json& written);

  /// Declares one thing, once: its kind, what it is written in, its name, its flags and its place.
  bool put(const std::string& id, const std::string& kind, const std::string& parent, const std::string& name, const Json& written);
  void value(const std::string& id, const std::string& field, const std::string& text);
  /// The module of a dotted name, declared with those around it; the domain's root when it has none.
  std::string moduleOf(const std::string& domain, const std::string& name);
  void members(const std::string& id, const std::string& domain, const Json& written);
  /// Its members and those of its traits, its ancestors and the layers.
  void items(const std::string& entity, const std::vector<std::string>& up);
  /// Notes an entity under each of its line `up` and of their traits: what a diagnostic over one of them is about.
  void under(const std::string& entity, const std::vector<std::string>& up);
  void targets(const std::string& ref, const std::string& domain, const Json& target);
  void diagnostics(const std::string& domain, const Json& written);
  /// Diagnostic `code` is about a kind and all that descends from it.
  void about(const std::string& code, const std::string& entity);
  void ranged(const std::string& code, const std::string& domain, const Json& expression);
  std::vector<std::string> line(const std::string& entity) const;
  static std::string qualified(const std::string& domain, const std::string& name);
  /// What a name written in a domain names: the domain's own, or a trait written outside every domain.
  std::string named(const std::string& domain, const std::string& name) const;

  drift::core::facts::FactBase base_;
  std::map<std::string, PlacedDesign> placed_;
  std::map<std::string, const Json*> entities_;               ///< by identity, as written
  std::map<std::string, const Json*> traits_;
  std::map<std::string, std::vector<std::string>> held_;      ///< an entity or a trait, to its own members and its layers'
  std::vector<std::array<std::string, 3>> targets_;           ///< a ref, its domain and what it names, as written
  std::map<std::string, std::vector<std::string>> anyKind_;   ///< refs that name any kind, by identity
  std::map<std::string, std::vector<std::string>> below_;     ///< an entity or a trait, to the entities that have it above
  std::set<std::string> names_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNFACTS_HPP
