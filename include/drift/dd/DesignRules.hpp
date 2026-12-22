#ifndef DRIFTDOMAIN_DD_DESIGNRULES_HPP
#define DRIFTDOMAIN_DD_DESIGNRULES_HPP

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/rules/Formula.hpp"
#include "drift/dd/DesignFacts.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// DS-1379: the rules of a dd-ir/0 document decided over its own design by driftcore's evaluator, with no instance: the
/// metadomain's, which every domain is held to, and those the domains write.
class DesignRules {
 public:
  /// One line of what they say: FILE:LINE: what is wrong; whether it fails the check.
  struct Told {
    bool fails = false;
    std::string text;
  };
  /// What the metadomain's rules say of the document's domains, in the order of what breaks them (REQ-01781-1).
  static std::vector<Told> metadomain(const Json& document);
  /// What the rules the document's domains write say, those that cannot be decided first.
  static std::vector<Told> own(const Json& document);

 private:
  /// A rule or a definition, with the variables it declares: its ranges' or its parameters.
  struct Rule {
    std::string domain;
    const Json* written;
    std::string said;  ///< rule NAME, definition NAME
    std::set<std::string> variables;
  };

  /// The rules of `from` over the design of `document`.
  static std::vector<Told> over(const Json& document, const Json& from);
  /// The definitions of `from` that `formula` applies, and those they apply, stated in `design` and in `formulas`.
  static void applied(const Json& from, const std::string& domain, const drift::core::rules::Formula& formula, DesignFacts& design,
                      std::map<std::string, drift::core::rules::Formula>& formulas,
                      std::map<std::string, std::pair<std::size_t, Rule>>& byId, std::vector<Told>& out_told);
  static drift::core::rules::Formula formula(const Rule& rule, const DesignFacts& facts, std::vector<Told>& out_told);
  static std::vector<drift::core::rules::Literal> literals(const Json& written, const Rule& rule, const DesignFacts& facts,
                                                           std::vector<Told>& out_told);
  /// A term with its name read: a variable of the rule or a field of one, else what it names, else a variable.
  static drift::core::rules::Term term(const Json& written, bool tag, const Rule& rule, const DesignFacts& facts, int line,
                                       std::vector<Told>& out_told);
  static std::string place(const drift::core::finding::Location& at);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNRULES_HPP
