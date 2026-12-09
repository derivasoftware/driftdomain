#ifndef DRIFTDOMAIN_DD_STORE_MERGE_SPEC_HPP
#define DRIFTDOMAIN_DD_STORE_MERGE_SPEC_HPP

#include <set>
#include <string>

namespace drift {
namespace dd {
namespace store {

/// How a kind's attributes add up when an instance is written again (DS-955): those whose value is a text join as ds
/// joins a reopened module's fields, those whose value is a list or a set gather their members; any other is kept as
/// first written.
struct MergeSpec {
  std::set<std::string> joined;  ///< text attributes: "a, b"
  std::set<std::string> listed;  ///< list and set attributes: every member once, first seen first
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_MERGE_SPEC_HPP
