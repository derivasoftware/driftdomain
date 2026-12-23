#ifndef DRIFTDOMAIN_DD_MODEL_HPP
#define DRIFTDOMAIN_DD_MODEL_HPP

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "drift/dd/CheckDecl.hpp"
#include "drift/dd/DomainDecl.hpp"
#include "drift/dd/Enumeration.hpp"
#include "drift/dd/KindDecl.hpp"
#include "drift/dd/PredicateDecl.hpp"
#include "drift/dd/RefDecl.hpp"
#include "drift/dd/RuleDecl.hpp"
#include "drift/dd/TraitDecl.hpp"

namespace drift {
namespace dd {

/// A loaded dd-ir/0 domain document: its domains, enums, traits, kinds, refs, rules, checks and predicates, each by
/// an id in load order, and the lookups the engine reads them through. Names are interned once; ids never leave it.
class Model {
 public:
  /// The core bases an entity descends from at its root: the core's kind table's, never a copy (DS-1203).
  static bool isBase(const std::string& name);
  /// The core's base kinds as the IR carries them: {"entities": [...], "relations": [...]}, in the core's order.
  static Json bases();
  /// A name as written, qualified by `domain` when it names none: domain:name.
  static std::string qualify(const std::string& written, const std::string& domain);

  /// The id of a domain by its name, added the first time it is named.
  int internDomain(const std::string& name);
  /// The id of a domain by its name; -1 when none is loaded.
  int domainId(const std::string& name) const;
  DomainDecl& domain(int id) { return domains_[static_cast<std::size_t>(id)]; }
  const DomainDecl& domain(int id) const { return domains_[static_cast<std::size_t>(id)]; }
  int domainCount() const { return static_cast<int>(domains_.size()); }
  /// Notes a domain a layer's extend names and the document does not load, once, the first named first (DS-1004).
  void nameExternal(const std::string& name);
  /// The domains a layer's extend names and the document does not load: each run lists them as not read.
  const std::vector<std::string>& externals() const { return externals_; }

  int addEnum(Enumeration enumeration);
  int enumCount() const { return static_cast<int>(enums_.size()); }
  const Enumeration& enumAt(int id) const { return enums_[static_cast<std::size_t>(id)]; }

  /// A trait of `domain`, or one outside any domain when it is -1.
  int addTrait(TraitDecl trait);
  TraitDecl& trait(int id) { return traits_[static_cast<std::size_t>(id)]; }
  const TraitDecl& trait(int id) const { return traits_[static_cast<std::size_t>(id)]; }

  /// A kind by its qualified name; LoadError when that name is declared twice.
  int addKind(KindDecl kind);
  KindDecl& kind(int id) { return kinds_[static_cast<std::size_t>(id)]; }
  const KindDecl& kind(int id) const { return kinds_[static_cast<std::size_t>(id)]; }
  int kindCount() const { return static_cast<int>(kinds_.size()); }
  /// The id of a kind by its qualified name; -1 when none.
  int kindId(const std::string& qualified) const;

  int addRef(RefDecl ref);
  RefDecl& ref(int id) { return refs_[static_cast<std::size_t>(id)]; }
  const RefDecl& ref(int id) const { return refs_[static_cast<std::size_t>(id)]; }
  const std::vector<RefDecl>& refs() const { return refs_; }

  int addRule(RuleDecl rule);
  RuleDecl& rule(int id) { return rules_[static_cast<std::size_t>(id)]; }
  const RuleDecl& rule(int id) const { return rules_[static_cast<std::size_t>(id)]; }
  const std::vector<RuleDecl>& rules() const { return rules_; }

  void addCheck(CheckDecl check) { checks_.push_back(std::move(check)); }
  const std::vector<CheckDecl>& checks() const { return checks_; }

  void addPredicate(PredicateDecl predicate);
  /// A predicate of any domain by its name; nullptr when none.
  const PredicateDecl* predicate(const std::string& name) const;
  const std::map<std::string, PredicateDecl>& predicates() const { return predicates_; }

  /// The kind a name written in `domain` names (bare: that domain's); -1 when none.
  int findKind(const std::string& written, int domain) const;
  /// The trait a name written in `domain` names: another domain's when qualified, else the domain's, else one
  /// outside any domain; -1 when none.
  int findTrait(const std::string& written, int domain) const;
  /// The enum `name` names in a trait, else its domain, else a trait outside any domain; -1 when none.
  int findEnum(const std::string& name, int trait, int domain) const;
  /// Whether `kind` is `ancestor` or descends from it.
  bool isA(int kind, int ancestor) const;
  /// Whether `ref` takes an instance of `kind` (written `kindText`): any for `*`; else a loaded named kind takes its own
  /// instances and its descendants', and an open named kind (its domain not loaded) the instances of a kind no loaded
  /// domain declares in its domain. Each named kind answers for itself (DS-956).
  bool accepts(const RefDecl& ref, int kind, const std::string& kindText) const;
  /// Whether `kind` is a named kind of `ref` or descends from one (`*` and open kinds aside).
  bool targets(const RefDecl& ref, int kind) const;
  /// Each named kind of `ref` not yet found, looked up again from `domain`.
  void resolveTargets(RefDecl& ref, int domain) const;
  /// The ref a variable ranging over `in` is bound through, when `in` is v.ref, v one of `vars`, and the ref names
  /// several kinds or any kind: its id, so a member read through the variable is held to them; -1 otherwise.
  int throughRef(const Json& in, const std::vector<std::pair<std::string, int>>& vars) const;
  /// The attribute `name` of a kind, merged; nullptr when it has none.
  const AttributeDecl* attributeOf(int kind, const std::string& name) const;
  /// The ref `name` of a kind; nullptr when it has none.
  const RefDecl* refOf(int kind, const std::string& name) const;
  /// Whether `name` is the inverse of a ref whose target is `kind`, an ancestor or a descendant of it.
  bool hasInverse(int kind, const std::string& name) const;

 private:
  int traitIn(const std::vector<int>& traits, const std::string& name) const;
  int enumIn(const std::vector<int>& enums, const std::string& name) const;

  std::vector<DomainDecl> domains_;
  std::vector<std::string> externals_;
  std::unordered_map<std::string, int> domainIds_;
  std::vector<Enumeration> enums_;
  std::vector<TraitDecl> traits_;
  std::vector<int> globalTraits_;
  std::vector<KindDecl> kinds_;
  std::unordered_map<std::string, int> kindIds_;
  std::vector<RefDecl> refs_;
  std::unordered_map<std::string, bool> refDerived_;  // each ref name: whether its refs are derived (DS-1277)
  std::vector<RuleDecl> rules_;
  std::vector<CheckDecl> checks_;
  std::map<std::string, PredicateDecl> predicates_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_MODEL_HPP
