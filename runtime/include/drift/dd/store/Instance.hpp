#ifndef DRIFTDOMAIN_DD_STORE_INSTANCE_HPP
#define DRIFTDOMAIN_DD_STORE_INSTANCE_HPP

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/KeySet.hpp"
#include "drift/dd/store/Ojson.hpp"

namespace drift {
namespace dd {
namespace store {

/// One instance as the store knows it whatever its kind: where its typed value lives and what was written.
struct Instance {
  int kind = -1;          ///< the generated kind id, -1 when no loaded domain declares it
  std::size_t index = 0;  ///< its place in its kind's typed table
  std::string domain;     ///< its domain
  std::string name;       ///< its bare name
  std::string file;
  std::int64_t line = 0;
  bool located = false;
  bool erased = false;  ///< deleted: its id is no other instance's, and it is of no kind and has no name (DS-1363)
  KeySet present;                                           ///< the attributes it has a value for (written, or by default)
  std::vector<Ojson> history;                               ///< its past versions, oldest first
  std::map<std::string, std::vector<std::string>> written;  ///< the names each ref writes, until the store resolves them
  std::map<std::string, std::map<std::string, std::pair<std::string, std::int64_t>>> wroteAt;  ///< where each ref writes each target (DS-1048)
  KeySet keys;  ///< every attribute key it writes (any value) and every ref it writes a target for, its kind's: written()
  std::vector<std::string> unknown;  ///< the attributes, then the refs, it writes and its kind does not declare: unknown()
  std::map<std::string, std::vector<std::string>> outside;  ///< per attribute typed an enum (or a list or set of one) refused, the
                                                            ///< values it writes the enum does not hold: outside() (DS-1109)
  std::string qname() const { return domain + ":" + name; }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_INSTANCE_HPP
