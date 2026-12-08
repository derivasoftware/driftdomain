#ifndef DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP

#include <set>
#include <string>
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
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_FACTS_HPP
