#include "drift/dd/Scope.hpp"

namespace drift {
namespace dd {

Scope Scope::within(const std::string& module) const {
  std::vector<std::string> modules = modules_;
  modules.push_back(module);
  return Scope(domain_, modules);
}

std::string Scope::canonical(const std::string& name) const { return at(modules_.size(), name); }

std::string Scope::at(std::size_t depth, const std::string& name) const {
  std::string out;
  for (std::size_t i = 0; i < depth && i < modules_.size(); ++i) out += modules_[i] + ".";
  return out + name;
}

}  // namespace dd
}  // namespace drift
