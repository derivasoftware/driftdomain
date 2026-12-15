#ifndef DRIFTDOMAIN_DD_CALLTYPER_HPP
#define DRIFTDOMAIN_DD_CALLTYPER_HPP

#include <string>

#include "drift/dd/ExpressionTyper.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/StaticType.hpp"
#include "drift/dd/TypingScope.hpp"

namespace drift {
namespace dd {

/// A call typed by its name: a domain's predicate (which `resolved` and `unknown` go before), or one of the calls the
/// engine knows, each with the arguments it takes. A name neither is refused.
class CallTyper {
 public:
  explicit CallTyper(const ExpressionTyper& typer) : typer_(typer) {}

  StaticType typeOf(const Json& expr, const TypingScope& scope, const std::string& where) const;

 private:
  using Typing = StaticType (CallTyper::*)(const Json&, const TypingScope&, const std::string&) const;

  StaticType predicate(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType resolvedOrUnknown(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType key(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType firstOrRest(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType reachable(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType namesKindPlural(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType closure(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType join(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType changedKeys(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType same(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType targets(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType outside(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType countLike(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType matches(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType written(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType intersects(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType baseOrRevision(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType spelling(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType split(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType unique(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType member(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType each(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType unqualified(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType choice(const Json& expr, const TypingScope& scope, const std::string& where) const;
  StaticType folder(const Json& expr, const TypingScope& scope, const std::string& where) const;

  /// LoadError unless the call has `count` arguments.
  static void arguments(const Json& expr, std::size_t count, const std::string& where);
  void typeAll(const Json& expr, const TypingScope& scope, const std::string& where) const;
  static std::string name(const Json& expr);

  const ExpressionTyper& typer_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CALLTYPER_HPP
