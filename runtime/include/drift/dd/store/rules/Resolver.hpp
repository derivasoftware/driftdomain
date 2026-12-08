#ifndef DRIFTDOMAIN_DD_STORE_RULES_RESOLVER_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_RESOLVER_HPP

#include <string>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Names.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A name written in a rule, found as ds's Resolver finds it: a bare name from the innermost scope outward first, else
/// as written (a full id, an artefact, a package), else an artefact by its stem; a qualified one as written first,
/// then from the scope outward. ds's last resort, the one class of the name in the package (W-NAME-AMBIGUOUS when
/// two), is not taken: a bare name in a rule is a variable unless it names a top entity, which is found as written.
class Resolver {
 public:
  explicit Resolver(const Facts& facts) : facts_(facts) {}

  /// The id the name resolves to; "" when nothing declares it.
  std::string resolve(const std::string& name, const std::string& scope) const {
    const bool walkedFirst = !Names::qualified(name) && !Names::artefact(name);
    if (walkedFirst) {
      const std::string found = walk(name, scope, true);
      if (!found.empty()) return found;
    }
    if (facts_.declared(name)) return name;
    const std::string stem = Names::stem(name);
    if (stem != name && facts_.declared(stem)) return stem;
    if (Names::absolute(name) || walkedFirst) return "";
    return walk(name, scope, false);
  }

 private:
  // each level of the scope outward, the name qualified there; `other`: never the name as written itself
  std::string walk(const std::string& name, const std::string& scope, bool other) const {
    for (std::string s = scope; !s.empty(); s = Names::outer(s)) {
      const std::string candidate = Names::qualify(s, name);
      if (facts_.declared(candidate) && (!other || candidate != name)) return candidate;
    }
    return "";
  }

  const Facts& facts_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_RESOLVER_HPP
