#ifndef DRIFTDOMAIN_DD_DOMAINMEANING_HPP
#define DRIFTDOMAIN_DD_DOMAINMEANING_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/delta/Correspondence.hpp"
#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/DomainChange.hpp"
#include "drift/dd/Verdict.hpp"

namespace drift {
namespace dd {

/// The meaning of a domain's change (DS-1045, delta step 11), read from the core's delta between two versions'
/// DomainFacts. Breaking: an entity, trait, attribute, ref, enum or type removed; a required attribute added (not
/// optional, no default; a held one too, refusing an instance nothing above writes it for) or a ref added with a minimum; any semantic field of those changed (a type, an
/// optional mark, a default, a parent, abstract, a name pattern, a target, a bound, an enum's values), but the ordered
/// mark alone; a declaration moved under another name or owner. Checks: a check, a rule, a transition or a code added or changed. Cosmetic: only prose changed (a
/// meaning, a message, a fix), or the words, the notation or the palette. Neutral: the rest (an optional attribute, an
/// entity or a relation added; a check, a rule or a code removed; the ordered mark; an attribute or a ref moved to a
/// kind its owner now derives from, which every instance of the owner still has).
class DomainMeaning {
 public:
  /// Each change of the delta, by key, its verdict beside it; versions paired by identity alone.
  static std::vector<DomainChange> of(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                                      const drift::core::delta::ModelDelta& delta);
  /// As above, a key removed and a key added that the ladder pairs read as one change, moved.
  static std::vector<DomainChange> of(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                                      const drift::core::delta::ModelDelta& delta,
                                      const drift::core::delta::Correspondence& pairs);
  /// breaking, checks, neutral or cosmetic.
  static const char* name(Verdict verdict);

 private:
  static DomainChange change(const std::string& key, const std::string& kind, const std::string& how,
                             std::vector<std::string> fields);
  static Verdict verdict(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                         const drift::core::delta::Correspondence& pairs, const DomainChange& change);
  /// Whether a kind whose place in the hierarchy changed keeps every instance it had valid (DS-1067, Extract
  /// Superclass): it is everything it was (each kind before mapped through the ladder's pairs), gains no required
  /// member, and is no trait it was not; its other semantic fields unchanged.
  static bool kept(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                   const drift::core::delta::Correspondence& pairs, const DomainChange& change);
  /// What a kind is, through its parent and its traits, all the way up: keys of `facts`.
  static std::set<std::string> closure(const drift::core::facts::FactBase& facts, const std::string& key);
  /// A kind's attributes and refs, its own and those of its closure, by name: whether each is required.
  static std::map<std::string, bool> members(const drift::core::facts::FactBase& facts, const std::string& key);
  static bool prose(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                    const std::string& kind, const std::string& field);
  static bool required(const drift::core::facts::FactBase& facts, const std::string& key, const std::string& kind);
  static std::string kindOf(const drift::core::facts::FactBase& facts, const std::string& key);
  /// Whether a member moved from `from` to `to` sits on a kind `from`'s owner now derives from.
  static bool lifted(const drift::core::facts::FactBase& before, const drift::core::facts::FactBase& after,
                     const std::string& from, const std::string& to);
};

}  // namespace dd
}  // namespace drift

#endif
