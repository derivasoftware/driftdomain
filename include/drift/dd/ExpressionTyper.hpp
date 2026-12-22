#ifndef DRIFTDOMAIN_DD_EXPRESSIONTYPER_HPP
#define DRIFTDOMAIN_DD_EXPRESSIONTYPER_HPP

#include <string>
#include <vector>

#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/StaticType.hpp"
#include "drift/dd/TypingScope.hpp"

namespace drift {
namespace dd {

/// The static typing of a loaded model's expressions: a node the contract does not know, a call with the wrong
/// arguments, an enum value its enum lacks, an order over a set, an entity or a bool are refused as a LoadError.
class ExpressionTyper {
 public:
  /// `unknown`: where to say each name an expression reads that no kind it may stand for has, which types as unknown
  /// (DS-1379); with none, such a name is passed over.
  explicit ExpressionTyper(const Model& model, std::vector<std::string>* unknown = nullptr) : model_(model), unknown_(unknown) {}

  /// Every rule, check and predicate of the model typed.
  void checkModel() const;
  void check(const RuleDecl& rule) const;
  void check(const CheckDecl& check) const;
  void check(const PredicateDecl& predicate) const;
  StaticType typeOf(const Json& expr, const TypingScope& scope, const std::string& where) const;
  const Model& model() const { return model_; }

 private:
  /// Says that `name` is read of a kind and neither it, an ancestor nor a kind that descends from it has it.
  void unknown(int kind, const TypingScope& scope, const std::string& name, const std::string& where) const;
  bool has(int kind, const std::string& name) const;
  /// place at P: an entity, or closing(c) of one of the check's cycle bindings (DS-1048).
  void place(const CheckDecl& check, const TypingScope& scope, const std::string& where) const;
  /// binds E, ...: each a variable the check binds, typed as an entity (DS-1126).
  void binds(const CheckDecl& check, const TypingScope& scope, const std::string& where) const;
  static StaticType literal(const Json& expr, const std::string& where);
  StaticType path(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType member(const TypingScope& scope, int kind, const std::vector<AttributeDecl>* attributes, const std::string& name,
                    const std::string& where) const;
  StaticType throughMember(const RefDecl& ref, const std::string& name, const std::string& where) const;
  std::string typeName(const StaticType& type) const;
  static StaticType attributeType(const AttributeDecl& attribute);
  StaticType quantifier(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType operation(const Json& expr, const TypingScope& scope, const std::string& where) const;
  /// An enum value compared with an enum-valued side must be one of its enum's values.
  void enumValue(const StaticType& side, const Json& other, const std::string& where) const;

  const Model& model_;
  std::vector<std::string>* unknown_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EXPRESSIONTYPER_HPP
