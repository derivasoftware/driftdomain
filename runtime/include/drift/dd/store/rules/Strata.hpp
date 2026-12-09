#ifndef DRIFTDOMAIN_DD_STORE_RULES_STRATA_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_STRATA_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// The order definitions are computed in, as ds's check::Strata gives it: a definition one stratum above each it
/// negates, at least at the stratum of each it applies; one that negates itself through recursion has none.
class Strata {
 public:
  Strata(const std::map<std::string, Formula>& formulas, const Resolver& resolver) : formulas_(formulas), resolver_(resolver) {}

  /// The definition a formula applies by the name it writes; "" when it names none.
  std::string definitionOf(const std::string& owner, const std::string& name) const {
    const std::string d = resolver_.resolve(name, Names::outer(owner));
    const auto f = formulas_.find(d);
    return f != formulas_.end() && !f->second.rule ? d : std::string();
  }

  /// Places every definition; returns those with no stratum. What rests on an invalid definition becomes invalid too:
  /// a definition applying one, and a rule whose where or claim does.
  std::vector<std::string> stratify(std::set<std::string>& invalid) {
    std::vector<std::string> definitions;
    for (const auto& [id, f] : formulas_)
      if (!f.rule) {
        definitions.push_back(id);
        stratum_[id] = 0;
      }
    const int ceiling = static_cast<int>(definitions.size());
    while (pass(definitions, ceiling, invalid)) {
    }
    std::vector<std::string> unstratified;
    for (const std::string& d : definitions)
      if (stratum_[d] > ceiling) {
        unstratified.push_back(d);
        invalid.insert(d);
      }
    for (const auto& [id, f] : formulas_) {
      bool rests = rests_(id, f.where, invalid);
      for (const auto& c : f.claims) rests = rests || rests_(id, c, invalid);
      if (rests) invalid.insert(id);
    }
    return unstratified;
  }

  /// A stratum's definitions in an order where each comes after those of the stratum it applies, as ds's
  /// check::Strata orders them (DS-1015); none when one reaches itself through the others: recursion.
  std::vector<std::string> dependencyOrder(const std::vector<std::string>& definitions) const {
    const std::set<std::string> level(definitions.begin(), definitions.end());
    std::map<std::string, std::vector<std::string>> applies;  // what each definition applies within the stratum
    for (const std::string& d : definitions)
      for (const auto& c : formulas_.at(d).cases)
        for (const Literal& l : c) {
          const std::string callee = l.form == Literal::Form::Call ? definitionOf(d, l.word) : std::string();
          if (level.count(callee)) applies[d].push_back(callee);
        }
    std::vector<std::string> order;
    std::map<std::string, int> state;  // 1 while its callees are visited, 2 once placed
    bool cycle = false;
    for (const std::string& d : definitions) visit(d, applies, state, order, cycle);
    return cycle ? std::vector<std::string>{} : order;
  }

  /// The valid definitions by stratum, lowest first, each stratum's in the order of their ids.
  std::map<int, std::vector<std::string>> levels(const std::set<std::string>& invalid) const {
    std::map<int, std::vector<std::string>> out;
    for (const auto& s : stratum_)
      if (!invalid.count(s.first)) out[s.second].push_back(s.first);
    return out;
  }

 private:
  // a definition placed after what it applies; a definition met again while its callees are visited is recursion
  static void visit(const std::string& d, std::map<std::string, std::vector<std::string>>& applies, std::map<std::string, int>& state,
                    std::vector<std::string>& order, bool& cycle) {
    if (state[d] == 2 || cycle) return;
    if (state[d] == 1) {
      cycle = true;
      return;
    }
    state[d] = 1;
    for (const std::string& callee : applies[d]) visit(callee, applies, state, order, cycle);
    state[d] = 2;
    order.push_back(d);
  }

  // one pass over every case's calls: invalidity spread, strata raised; whether anything changed
  bool pass(const std::vector<std::string>& definitions, int ceiling, std::set<std::string>& invalid) {
    bool changed = false;
    for (const std::string& d : definitions)
      for (const auto& c : formulas_.at(d).cases)
        for (const Literal& l : c) {
          const std::string callee = l.form == Literal::Form::Call ? definitionOf(d, l.word) : std::string();
          if (callee.empty()) continue;
          if (invalid.count(callee) && !invalid.count(d)) {
            invalid.insert(d);  // what rests on an invalid definition is not evaluated either
            changed = true;
          }
          const int need = stratum_[callee] + (l.negated ? 1 : 0);
          if (stratum_[d] < need && stratum_[d] <= ceiling) {
            stratum_[d] = need;
            changed = true;
          }
        }
    return changed;
  }

  bool rests_(const std::string& owner, const std::vector<Literal>& body, const std::set<std::string>& invalid) const {
    for (const Literal& l : body)
      if (l.form == Literal::Form::Call && invalid.count(definitionOf(owner, l.word))) return true;
    return false;
  }

  const std::map<std::string, Formula>& formulas_;
  const Resolver& resolver_;
  std::map<std::string, int> stratum_;
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_STRATA_HPP
