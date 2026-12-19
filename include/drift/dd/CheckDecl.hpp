#ifndef DRIFTDOMAIN_DD_CHECKDECL_HPP
#define DRIFTDOMAIN_DD_CHECKDECL_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A domain's check: its bindings, where it holds, what it asserts and what it says.
struct CheckDecl {
  std::string code;
  std::string severity;
  std::string message;
  int domain = -1;
  std::vector<std::pair<std::string, int>> vars;  ///< (variable, kind id); -1 for an element, group or cycle binding
  std::vector<int> through;  ///< per variable: the ref it ranges through when that ref names several kinds or any; -1 or past the end otherwise
  std::vector<Json> ins;                          ///< per variable: what it ranges over; null for a kind's instances
  bool hasWhere = false;
  Json where;
  bool hasAssert = true;  ///< false: every binding that passes where is a finding
  bool never = false;
  Json expr;
  std::vector<std::pair<std::string, Json>> values;  ///< values { name: expr }: what the message reads as {name}
  bool hasSubject = false;                           ///< report at E: the finding's subject, or a ref's owner
  Json subject;
  bool hasPlace = false;  ///< place at P: where the finding is written, an entity or closing(c) (DS-1048)
  Json place;
  std::vector<std::string> binds;  ///< binds E, ...: the variables the finding binds besides its subject (DS-1126)
  bool located = false;            ///< the document says where the check is written (DS-1328)
  drift::core::finding::Location location;  ///< its file in the domain and its first line, when located
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKDECL_HPP
