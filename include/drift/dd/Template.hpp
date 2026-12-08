#ifndef DRIFTDOMAIN_DD_TEMPLATE_HPP
#define DRIFTDOMAIN_DD_TEMPLATE_HPP

#include <string>

#include "drift/dd/Evaluator.hpp"

namespace drift {
namespace dd {

/// A message template filled by an evaluator's bindings: {var}, {var.member}, {name} (the subject), a member of the
/// rule's instance; {{ and }} are literal braces. A placeholder that reads an absent gives nothing; one nothing
/// names is left as written.
class Template {
 public:
  explicit Template(Evaluator& evaluator) : ev_(evaluator) {}

  /// `domain`: where a named instance reads bare; `subject`: what {name} names.
  std::string fill(const std::string& written, int domain, int subject) const;
  /// Text outside a placeholder: }} is a literal brace, as {{ is.
  static std::string plain(const std::string& text);

 private:
  /// The placeholder's text; false when nothing names it.
  bool placeholder(const std::string& key, int domain, int subject, std::string& out) const;
  bool bare(const std::string& key, int domain, int subject, std::string& out) const;
  bool selfMember(const std::string& key) const;

  Evaluator& ev_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TEMPLATE_HPP
