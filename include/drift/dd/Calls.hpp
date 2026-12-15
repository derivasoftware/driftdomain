#ifndef DRIFTDOMAIN_DD_CALLS_HPP
#define DRIFTDOMAIN_DD_CALLS_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/dd/Evaluator.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Value.hpp"

namespace drift {
namespace dd {

/// A call evaluated: one of the engine's calls, or a domain's predicate over its arguments. Ten calls (empty, count,
/// matches, changed, no-cycle, written, intersects, base, revision, resolved) go before a predicate of their name;
/// the others after it.
class Calls {
 public:
  explicit Calls(Evaluator& evaluator) : ev_(evaluator) {}

  Value call(const Json& expr);

 private:
  using Call = Value (Calls::*)(const Json& args);

  Value predicate(const Json& args);
  Value emptyOrCount(const Json& args);
  Value matches(const Json& args);
  Value changed(const Json& args);
  Value noCycle(const Json& args);
  Value written(const Json& args);
  Value intersects(const Json& args);
  Value baseOrRevision(const Json& args);
  Value spelling(const Json& args);
  Value split(const Json& args);
  Value unique(const Json& args);
  Value member(const Json& args);
  Value each(const Json& args);
  Value unqualified(const Json& args);
  Value choice(const Json& args);
  Value resolved(const Json& args);
  Value key(const Json& args);
  Value firstOrRest(const Json& args);
  Value reachable(const Json& args);
  Value names(const Json& args);
  Value kind(const Json& args);
  Value plural(const Json& args);
  Value closure(const Json& args);
  Value join(const Json& args);
  Value changedKeys(const Json& args);
  Value same(const Json& args);
  Value targets(const Json& args);
  Value unknown(const Json& args);
  Value outside(const Json& args);
  Value folder(const Json& args);

  /// A set's ids or a list's members as written, comparable as sets.
  static std::set<std::string> members(const Value& value);
  /// The instances `from` reaches through `ref`, at any depth.
  std::set<int> reached(int from, const std::string& ref) const;
  std::string nameOrText(const Value& value) const;

  Evaluator& ev_;
  std::string name_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CALLS_HPP
