#ifndef DRIFTDOMAIN_DD_SCOPE_HPP
#define DRIFTDOMAIN_DD_SCOPE_HPP

#include <string>
#include <utility>
#include <vector>

namespace drift {
namespace dd {

/// Where a name is read: the domain and the modules around it, outermost first. Outside every domain (a trait or a
/// layer at the top of a file) nothing resolves: a name is kept as written.
class Scope {
 public:
  Scope() = default;
  Scope(std::string domain, std::vector<std::string> modules) : domain_(std::move(domain)), modules_(std::move(modules)), inDomain_(true) {}

  bool inDomain() const { return inDomain_; }
  const std::string& domain() const { return domain_; }
  const std::vector<std::string>& modules() const { return modules_; }
  /// The scope of a module declared here.
  Scope within(const std::string& module) const;
  /// A name declared here, as the IR writes it: its modules and itself, joined by '.'.
  std::string canonical(const std::string& name) const;
  /// The name a scope `depth` modules deep (0: the domain's root) gives `name`.
  std::string at(std::size_t depth, const std::string& name) const;

 private:
  std::string domain_;
  std::vector<std::string> modules_;
  bool inDomain_ = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCOPE_HPP
