#ifndef DRIFTDOMAIN_DD_DOMAINDECL_HPP
#define DRIFTDOMAIN_DD_DOMAINDECL_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace drift {
namespace dd {

/// A loaded domain: its enums and traits, the codes it renames and its type families.
struct DomainDecl {
  std::string name;
  std::map<std::string, std::pair<std::string, std::string>> renames;  ///< core code -> (its code, its severity)
  std::map<std::string, std::string> types;                            ///< a field type family -> its base type
  std::vector<int> enums;
  std::vector<int> traits;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOMAINDECL_HPP
