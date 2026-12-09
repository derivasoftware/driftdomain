#ifndef DRIFTDOMAIN_DD_STORE_RULES_READS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_READS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Literal.hpp"
#include "drift/dd/store/Values.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a literal reads of an entity, held to the language (ds's RuleValidator::validateRead, REQ-00752-1 of driftspec):
/// a field no kind declares and nothing writes, when it looks like a misspelling of one that exists, and a value that a
/// closed field, or kind(x), never is, compared by = or !=, are E-RULE-UNKNOWN.
class Reads {
 public:
  explicit Reads(const Facts& facts) : facts_(facts) {}

  bool check(const std::string& id, const Literal& l, std::vector<RuleFinding>& out) const {
    bool ok = true;
    for (const Term& t : l.terms) {
      if (!t.variable || (t.field().empty() && t.property() != "kind")) continue;
      const FieldSpec spec = specOf(t);
      if (!spec.declared) {
        ok = misspelling(id, l, t.field(), out) && ok;
      } else if (spec.closed && l.form == Literal::Form::Compare && (l.word == "=" || l.word == "!=")) {
        ok = values(id, l, t, spec, out) && ok;
      }
    }
    return ok;
  }

 private:
  FieldSpec specOf(const Term& t) const {
    if (t.property() == "kind") {
      FieldSpec kinds{true, true, {}};
      for (const std::string& k : facts_.kinds()) kinds.values.insert(k);
      return kinds;
    }
    if (t.field() == "name" || t.field() == "id") return {true, false, {}};
    return facts_.field(t.field());
  }

  // a field nobody writes may come later: it is told only when it looks like a misspelling of one that exists
  bool misspelling(const std::string& id, const Literal& l, const std::string& field, std::vector<RuleFinding>& out) const {
    if (facts_.written(field)) return true;
    const std::string near = misspelt(field);
    if (near.empty()) return true;
    out.push_back({"E-RULE-UNKNOWN", id, id + " reads the field '" + field +
                                             "', which no kind declares and nothing writes: it looks like a misspelling of '" + near + "'",
                  "", l.part});
    return false;
  }

  // the field that exists, declared or written, one letter from `field`; "" when none. Fewer than three letters is too
  // short to tell a misspelling from another word.
  std::string misspelt(const std::string& field) const {
    if (field.size() < 3) return "";
    std::set<std::string> known = facts_.writtenFields();
    known.insert({"name", "id"});
    for (const std::string& f : facts_.fields()) known.insert(f);
    for (const std::string& k : known)
      if (k.size() >= 3 && store::Values::oneEditApart(field, k)) return k;
    return "";
  }

  bool values(const std::string& id, const Literal& l, const Term& t, const FieldSpec& spec, std::vector<RuleFinding>& out) const {
    bool ok = true;
    for (const Term& other : l.terms) {
      const std::string written = other.name();
      if (!other.value() || written.size() < 3 || written.front() != '"') continue;
      const std::string value = written.substr(1, written.size() - 2);
      if (spec.values.count(value) || facts_.written(t.field(), value)) continue;  // a value the design writes can be
      out.push_back({"E-RULE-UNKNOWN", id, id + " compares " + (t.field().empty() ? "kind(" + t.name() + ")" : t.name() + "." + t.field()) +
                                               " with \"" + value + "\", which it never is", "", l.part});
      ok = false;
    }
    return ok;
  }

  const Facts& facts_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_READS_HPP
