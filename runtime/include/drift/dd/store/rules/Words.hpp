#ifndef DRIFTDOMAIN_DD_STORE_RULES_WORDS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_WORDS_HPP

#include <map>
#include <regex>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a literal names, held to the language and the model (ds's RuleValidator::validateBody and validatePattern): a
/// relation and a kind the language declares, a definition in scope applied to as many arguments as it takes, an entity
/// that exists, a pattern that is a string and compiles. Each that is not is a finding: E-RULE-UNKNOWN, E-RULE-ARITY,
/// E-RULE-PATTERN.
class Words {
 public:
  Words(const Facts& facts, const Resolver& resolver, const std::map<std::string, Formula>& formulas)
      : facts_(facts), resolver_(resolver), formulas_(formulas) {}

  bool check(const std::string& id, const Literal& l, std::vector<RuleFinding>& out) const {
    bool ok = true;
    const auto tell = [&](const std::string& code, const std::string& message) {
      out.push_back({code, id, id + " " + message, "", l.part});
      ok = false;
    };
    if (l.form == Literal::Form::Relation && !facts_.relation(l.word))
      tell("E-RULE-UNKNOWN", "names the relation '" + l.word + "', which the metamodel does not declare");
    else if (l.form == Literal::Form::Kind && !facts_.kind(l.word))
      tell("E-RULE-UNKNOWN", "names the kind '" + l.word + "', which is no kind of the language");
    else if (l.form == Literal::Form::Compare && l.word == "matches")
      pattern(l.terms[1], tell);
    else if (l.form == Literal::Form::Call)
      call(id, l, tell);
    entities(id, l, tell);
    return ok;
  }

 private:
  template <typename Tell>
  static void pattern(const Term& pattern, const Tell& tell) {
    const std::string written = pattern.name();
    if (!pattern.value() || written.size() < 2 || written.front() != '"' || written.back() != '"') {
      tell("E-RULE-PATTERN", "matches against '" + written + "', which is no string: write the pattern in quotes");
      return;
    }
    try {
      std::regex(written.substr(1, written.size() - 2), std::regex::ECMAScript);
    } catch (const std::regex_error& e) {
      tell("E-RULE-PATTERN", "matches against " + written + ", which does not compile: " + e.what());
    }
  }

  template <typename Tell>
  void call(const std::string& id, const Literal& l, const Tell& tell) const {
    const std::string d = resolver_.resolve(l.word, Names::outer(id));
    const auto found = formulas_.find(d);
    if (d.empty() || found == formulas_.end() || found->second.rule) {
      tell("E-RULE-UNKNOWN", "applies '" + l.word + "', which no definition in scope declares");
      return;
    }
    const std::size_t arity = found->second.parameters.size();
    if (arity != l.terms.size())
      tell("E-RULE-ARITY", "applies " + d + " to " + std::to_string(l.terms.size()) + " arguments; it takes " + std::to_string(arity));
  }

  // every entity it names: one that does not resolve, or an artefact's id nothing declares
  template <typename Tell>
  void entities(const std::string& id, const Literal& l, const Tell& tell) const {
    for (const Term& t : l.terms) {
      if (t.variable || t.value()) continue;
      const std::string entity = resolver_.resolve(t.text, Names::outer(id));
      if (entity.empty() || (Names::id(t.text) && !facts_.declared(entity)))
        tell("E-RULE-UNKNOWN", "names '" + t.text + "', which nothing declares");
    }
  }

  const Facts& facts_;
  const Resolver& resolver_;
  const std::map<std::string, Formula>& formulas_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_WORDS_HPP
