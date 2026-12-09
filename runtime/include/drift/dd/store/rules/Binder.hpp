#ifndef DRIFTDOMAIN_DD_STORE_RULES_BINDER_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_BINDER_HPP

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/RuleFinding.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Parser.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A rule's or a definition's clauses, as an instance writes them (each attribute the domain marks syntax(<clause>)),
/// read into its formula as ds's FormulaBinder binds it. ds writes the lines of one clause joined by `;`: the lines of a
/// for and of a where are all of them, each line of a holds or a never is a claim of its own, each line of an if a case.
/// `a is w` with w a flag of the language and no kind of it reads the flag. A clause that does not parse is E-SYNTAX at
/// the rule, and nothing of it is read.
class Binder {
 public:
  explicit Binder(const Facts& facts) : facts_(facts) {}

  std::optional<Formula> bind(const std::string& id, bool rule, const std::map<std::string, std::string>& clauses,
                              const std::vector<std::string>& parameters, std::vector<RuleFinding>& out) const {
    Formula f;
    f.id = id;
    f.rule = rule;
    f.parameters = parameters;
    for (const char* clause : {"for", "where", "holds", "never", "if"}) {
      const auto written = clauses.find(clause);
      if (written == clauses.end() || written->second.empty()) continue;
      try {
        read(clause, written->second, f);
      } catch (const SyntaxError& e) {
        out.push_back({"E-SYNTAX", id, id + " does not parse: " + e.what() + " at column " + std::to_string(e.column) +
                                           " of its " + clause});
        return std::nullopt;
      }
    }
    return f;
  }

 private:
  // each range and literal numbered among its key's parts, every line of the key in the order written, as ds export
  // writes the parts of its clause lines (DS-1019)
  void read(const std::string& clause, const std::string& text, Formula& f) const {
    int part = 0;
    if (clause == "for") {
      for (Range r : Parser::ranges(text)) {
        r.part = {clause, part++};
        f.ranges.push_back(r);
      }
    } else if (clause == "where") {
      for (const Literal& l : Parser::literals(text)) {
        f.where.push_back(flagged(l));
        f.where.back().part = {clause, part++};
      }
    } else {
      std::vector<std::vector<Literal>>& into = clause == "if" ? f.cases : f.claims;
      for (std::vector<Literal>& body : Parser::cases(text)) {
        for (Literal& l : body) {
          l = flagged(l);
          l.part = {clause, part++};
        }
        into.push_back(std::move(body));
      }
      if (clause != "if") f.never = clause == "never";
    }
  }

  Literal flagged(Literal l) const {
    if (l.form == Literal::Form::Kind && !facts_.kind(l.word) && facts_.flag(l.word)) l.form = Literal::Form::Flag;
    return l;
  }

  const Facts& facts_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_BINDER_HPP
