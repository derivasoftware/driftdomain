#include "drift/dd/Lineage.hpp"

#include <algorithm>

#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/ScenePlacer.hpp"

namespace drift {
namespace dd {

Lineage::Lineage(const Json& ir) {
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    const std::string name = SceneFacts::text(domain, "name");
    // a kind of another domain is written with it, domain:kind
    const auto unit = [&](const std::string& written) {
      return written.find(':') == std::string::npos ? ScenePlacer::id(name, written) : written;
    };
    for (const char* list : {"entities", "traits"})
      for (const Json& declared : SceneFacts::list(domain, list)) {
        const std::string own = unit(SceneFacts::text(declared, "name"));
        units_.push_back(own);
        for (const Json& t : SceneFacts::list(declared, "traits")) traits_[own].push_back(unit(t.get<std::string>()));
        const std::string base = SceneFacts::text(declared, "parent");
        if (!base.empty()) base_[own] = unit(base);
      }
  }
}

std::vector<std::string> Lineage::of(const std::string& unit) const {
  std::vector<std::string> out;
  const auto once = [&out](const std::string& u) {
    if (std::find(out.begin(), out.end(), u) != out.end()) return false;
    out.push_back(u);
    return true;
  };
  for (std::string at = unit; once(at);) {  // a base met again ends the walk
    const auto traits = traits_.find(at);
    if (traits != traits_.end())
      for (const std::string& t : traits->second) once(t);
    const auto base = base_.find(at);
    if (base == base_.end()) break;
    at = base->second;
  }
  return out;
}

const std::vector<std::string>& Lineage::units() const { return units_; }

}  // namespace dd
}  // namespace drift
