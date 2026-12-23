#ifndef DRIFTDOMAIN_DD_DESIGNRULES_HPP
#define DRIFTDOMAIN_DD_DESIGNRULES_HPP

#include <array>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/rules/Formula.hpp"
#include "drift/core/finding/Catalogue.hpp"
#include "drift/core/finding/CodeId.hpp"
#include "drift/core/rules/Evaluator.hpp"
#include "drift/dd/DesignFacts.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// One line of what the rules of a design say: FILE:LINE: what is wrong; whether it fails the check.
struct ToldRule {
  bool fails = false;
  std::string text;
};

/// What breaks a rule: the box it is on, an entity, a trait or an enum ("" for a module, a tag or a diagnostic), what the
/// rule binds, named as a reader of the domain writes it, and where it is written.
struct DesignBreach {
  std::string subject;
  std::string box;
  std::vector<std::pair<std::string, std::string>> bindings;
  drift::core::finding::Location location;
};

/// A rule after dd check decided it (DS-1379): the boxes it speaks of, those its for and its where take, and what breaks it.
/// One that cannot be decided says so, and holds nothing.
struct DecidedRule {
  std::string domain;
  Json written;
  bool decided = true;
  std::vector<std::string> speaks;
  std::vector<DesignBreach> breaches;
};

/// A rule or a definition of a domain, with the variables it declares: its ranges' or its parameters.
struct WrittenRule {
  std::string domain;
  const Json* written;
  std::string said;  ///< rule NAME, definition NAME
  std::set<std::string> variables;
};

/// DS-1379: the rules of a dd-ir/0 document decided over its own design by driftcore's evaluator, with no instance: the
/// metadomain's, which every domain is held to, and those the domains write.
class DesignRules {
 public:
  /// What the metadomain's rules say of the document's domains, in the order of what breaks them (REQ-01781-2).
  static std::vector<ToldRule> metadomain(const Json& document);
  /// The warnings among them; one that fails refuses the domain, all of those said at once (ReadError, DS-1204).
  static std::vector<std::string> warned(const Json& document);
  /// What the rules the document's domains write say, those that cannot be decided first.
  static std::vector<ToldRule> own(const Json& document);

  /// Each rule the document's domains write and then each of the metadomain's, decided over the design, for a scene to show.
  static std::vector<DecidedRule> decided(const Json& document);

 private:
  /// The metadomain's own document, its clauses as written.
  static const Json& metadomainRules();
  static void decided(const Json& document, const Json& from, std::vector<DecidedRule>& out);
  /// The rules of `from` over the design of `document`.
  static std::vector<ToldRule> over(const Json& document, const Json& from);
  /// The definitions of `from` that `formula` applies, and those they apply, stated in `design` and in `formulas`.
  static void applied(const Json& from, const std::string& domain, const drift::core::rules::Formula& formula, DesignFacts& design,
                      std::map<std::string, drift::core::rules::Formula>& formulas,
                      std::map<std::string, std::pair<std::size_t, WrittenRule>>& byId, std::vector<ToldRule>& out_told);
  static drift::core::rules::Formula formula(const WrittenRule& rule, const DesignFacts& facts, std::vector<ToldRule>& out_told);
  static std::vector<drift::core::rules::Literal> literals(const Json& written, const WrittenRule& rule, const DesignFacts& facts,
                                                           std::vector<ToldRule>& out_told);
  /// A term with its name read: a variable of the rule or a field of one, else what it names, else a variable.
  static drift::core::rules::Term term(const Json& written, bool tag, const WrittenRule& rule, const DesignFacts& facts, int line,
                                       std::vector<ToldRule>& out_told);
  static std::string place(const drift::core::finding::Location& at);
  /// The core's nine places, in the order of RuleCode: told by a row each, the broken ones read from the breaches.
  static drift::core::finding::Catalogue<drift::core::finding::CodeId> catalogue();
  static std::array<drift::core::finding::CodeId, drift::core::rules::kRuleCodes> codes();
  /// One letter added, dropped or changed.
  static bool nearlyThe(const std::string& a, const std::string& b);
  /// A definition as its reader writes it: its identity without the domain and the word.
  static std::string unprefixed(std::string text);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNRULES_HPP
