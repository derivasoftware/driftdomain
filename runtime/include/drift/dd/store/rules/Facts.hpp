#ifndef DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/FieldSpec.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What a rule reads (ds's Metamodel and Facts): the language the domain declares and the model the instances write.
/// Words are the domain's: a kind by its short name, a relation by a ref's name or its inverse's, a flag a bool
/// attribute. dd's engine gives one over its workspace, a generated store one over its tables.
class Facts {
 public:
  virtual ~Facts() = default;

  /// A kind of the language, by its short name.
  virtual bool kind(const std::string& word) const = 0;
  /// Every kind's short name.
  virtual std::vector<std::string> kinds() const = 0;
  /// A flag some kind declares.
  virtual bool flag(const std::string& word) const = 0;
  /// A relation of the language.
  virtual bool relation(const std::string& word) const = 0;
  /// Whether the relation can leave (`from`) or reach an entity of the kind.
  virtual bool joins(const std::string& relation, const std::string& kind, bool from) const = 0;
  /// The field as the kinds declare it.
  virtual FieldSpec field(const std::string& name) const = 0;
  /// Every field a kind declares by one name.
  virtual std::set<std::string> fields() const = 0;

  /// Whether an entity of that id is declared.
  virtual bool declared(const std::string& id) const = 0;
  /// The short name of the declared entity's kind; "" when none is.
  virtual std::string kindOf(const std::string& id) const = 0;
  /// Whether an entity writes the field.
  virtual bool written(const std::string& field) const = 0;
  /// Whether an entity writes the field with that value.
  virtual bool written(const std::string& field, const std::string& value) const = 0;
  /// Every field an entity writes.
  virtual std::set<std::string> writtenFields() const = 0;

  // What a rule is evaluated over (DS-960, phase 2), as ds's check::Facts gives it.
  /// The declared entities of a kind, by its short name, in the order of their names.
  virtual std::vector<std::string> members(const std::string& kind) const = 0;
  /// Each target of `from` by a relation, in the order the document writes them.
  virtual std::vector<std::string> targets(const std::string& relation, const std::string& from) const = 0;
  /// Each source that reaches `to` by a relation, in the order the document writes them.
  virtual std::vector<std::string> sources(const std::string& relation, const std::string& to) const = 0;
  /// Every entity that is a source of the relation, in the order of their names.
  virtual std::vector<std::string> holdersOf(const std::string& relation) const = 0;
  /// What holds an entity (a ref whose base is contains reaches it); "" when nothing does.
  virtual std::string parentOf(const std::string& id) const = 0;
  /// The box an entity is declared in, where a range `in` a box finds it when nothing contains it (DS-1017, ds's
  /// DS-268); "" for none.
  virtual std::string declaredIn(const std::string& id) const {
    static_cast<void>(id);  // no box but what contains it, unless the facts say
    return "";
  }
  /// What an entity holds, in the order written.
  virtual std::vector<std::string> children(const std::string& id) const = 0;
  /// A field of an entity as ds reads it: its name, its id, or the text of an attribute it writes (a list's members
  /// joined by ", "); "" when it writes none.
  virtual std::string fieldOf(const std::string& id, const std::string& field) const = 0;
  /// What an entity is, as name(x), id(x), kind(x) read it; "" when no entity has that id.
  virtual std::string propertyOf(const std::string& id, const std::string& property) const = 0;
  /// Whether an entity carries a flag: a bool attribute it writes true.
  virtual bool flagged(const std::string& id, const std::string& flag) const = 0;
  /// What a call passes, as arg() reads it (phase 3): each parameter of the first thing it calls, by name, with the
  /// argument written in its place, in order; none when it calls nothing.
  virtual std::vector<std::pair<std::string, std::string>> argsTo(const std::string& call) const = 0;

  // What the solver weighs a literal by when the order of its answers is free (DS-1015), as ds's check::Facts counts
  // it: estimates for the solver alone, never part of an answer.
  /// How many entities a kind has.
  virtual std::size_t count(const std::string& kind) const { return members(kind).size(); }
  /// How many pairs a relation holds.
  virtual std::size_t pairs(const std::string& relation) const {
    std::size_t n = 0;
    for (const std::string& from : holdersOf(relation)) n += targets(relation, from).size();
    return n;
  }
  /// How many things an entity holds at any depth; a loop ends the count early.
  virtual std::size_t heldCount(const std::string& id) const {
    std::set<std::string> seen{id};
    std::vector<std::string> stack{id};
    while (!stack.empty()) {
      const std::string box = stack.back();
      stack.pop_back();
      for (const std::string& kid : children(box))
        if (seen.insert(kid).second) stack.push_back(kid);
    }
    return seen.size() - 1;
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP
