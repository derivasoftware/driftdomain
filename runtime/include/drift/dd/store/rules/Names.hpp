#ifndef DRIFTDOMAIN_DD_STORE_RULES_NAMES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_NAMES_HPP

#include <regex>
#include <string>

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// The rule language's names (ds's Identity, Scope, NameForm, ArtefactName): p@m::C qualified, p@ a package's scope,
/// REQ-00001-2 an artefact's id with its revision.
class Names {
 public:
  /// Written qualified: an @ or a ::.
  static bool qualified(const std::string& name) {
    return name.find('@') != std::string::npos || name.find("::") != std::string::npos;
  }
  /// Absolute: an @.
  static bool absolute(const std::string& name) { return name.find('@') != std::string::npos; }
  /// An artefact's id with its revision (Facts::idShaped).
  static bool id(const std::string& name) {
    static const std::regex kId("[A-Z]+-[0-9]+-[0-9]+");
    return std::regex_match(name, kId);
  }
  /// An artefact's name, with its revision or without: PREFIX(-PART)*-NUMBER[-REVISION].
  static bool artefact(const std::string& name) {
    static const std::regex kArtefact("[A-Z]+(-[A-Z]+)*-[0-9]+(-[0-9]+)?");
    return std::regex_match(name, kArtefact);
  }
  /// An artefact's name without its revision; anything else as it is.
  static std::string stem(const std::string& name) {
    static const std::regex kRevised("([A-Z]+(-[A-Z]+)*-[0-9]+)-[0-9]+");
    std::smatch m;
    return std::regex_match(name, m, kRevised) ? m[1].str() : name;
  }
  /// The scope outside: p@m::C -> p@m, p@m -> p@, p@ -> "", app@core@ -> app@.
  static std::string outer(const std::string& scope) {
    if (!scope.empty() && scope.back() == '@') {
      const std::size_t at = scope.rfind('@', scope.size() - 2);
      return at == std::string::npos ? "" : scope.substr(0, at + 1);
    }
    const std::size_t colons = scope.rfind("::");
    if (colons != std::string::npos) return scope.substr(0, colons);
    const std::size_t at = scope.rfind('@');
    return at == std::string::npos ? "" : scope.substr(0, at + 1);
  }
  /// `name` written in `scope`: p@ + C -> p@C, p@m + C -> p@m::C.
  static std::string qualify(const std::string& scope, const std::string& name) {
    return scope + (scope.back() == '@' ? "" : "::") + name;
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_NAMES_HPP
