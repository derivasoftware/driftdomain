#ifndef DRIFTDOMAIN_DD_STORE_RULES_NAMING_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_NAMING_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// An artefact and a top entity have an identity of one word, which reads as a variable: here the word becomes what it
/// names, as ds's Evaluator::nameEntities makes it (REQ-00751-1 of driftspec). An artefact's id is the artefact wherever
/// a relation, an in or a call takes it, or an = or a != compares it with no field or property; a top entity's name only
/// where a relation, an in or a call takes it and in no other literal. ds also takes for an artefact any entity of an
/// artefact kind whose name is no id; here an id is id-shaped.
class Naming {
 public:
  explicit Naming(const Facts& facts) : facts_(facts) {}

  void name(Formula& f) const {
    std::set<std::string> own(f.parameters.begin(), f.parameters.end());  // the formula's own variables
    for (const Range& r : f.ranges) own.insert(r.variable);
    std::map<std::string, int> together;  // in how many literals a word stands: of all but the cases, together
    count(f.where, together);
    for (const auto& c : f.claims) count(c, together);
    name(f.where, own, together);
    for (auto& c : f.claims) name(c, own, together);
    for (auto& c : f.cases) {  // each case alone
      std::map<std::string, int> alone;
      count(c, alone);
      name(c, own, alone);
    }
  }

 private:
  static void count(const std::vector<Literal>& body, std::map<std::string, int>& uses) {
    for (const Literal& l : body) {
      std::set<std::string> here;
      for (const Term& t : l.terms)
        if (t.variable) here.insert(t.name());
      for (const std::string& word : here) ++uses[word];
    }
  }

  void name(std::vector<Literal>& body, const std::set<std::string>& own, const std::map<std::string, int>& uses) const {
    for (Literal& l : body)
      for (Term& t : l.terms)
        if (t.variable && t.form == Term::Form::Name && !own.count(t.text) && names(l, t.text, uses)) t.variable = false;
  }

  bool names(const Literal& l, const std::string& word, const std::map<std::string, int>& uses) const {
    const bool id = Names::id(word);
    const bool takes = l.form == Literal::Form::Relation || l.form == Literal::Form::In || l.form == Literal::Form::Call;
    if (takes) {
      if (id) return true;
      const auto used = uses.find(word);
      return facts_.declared(word) && used != uses.end() && used->second == 1;
    }
    return id && compared(l) && !reads(l);
  }

  static bool compared(const Literal& l) { return l.form == Literal::Form::Compare && (l.word == "=" || l.word == "!="); }

  static bool reads(const Literal& l) {
    for (const Term& t : l.terms)
      if (t.form == Term::Form::Field || t.form == Term::Form::Property) return true;
    return false;
  }

  const Facts& facts_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_NAMING_HPP
