#ifndef DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP
#define DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// DS-1379: the severities a domain has and the codes its diagnostics declare, over all its files, and where it writes
/// one it does not have. Refused, each where it is written: a severity the domain does not declare (error, warning and
/// info when it declares none), and a case of a code no diagnostic nor code declares.
class DiagnosticUses {
 public:
  /// Every refusal of `trees`, in the order read; the document's reader says them with its others, at once.
  static std::vector<std::string> refused(const std::vector<SyntaxTree>& trees);

 private:
  struct Declared {
    std::set<std::string> severities;
    std::set<std::string> codes;
  };

  void declared(const SyntaxTree& tree, TSNode domain, Declared& into);
  void used(const SyntaxTree& tree, TSNode domain, const std::string& name, const Declared& has);
  void severity(const SyntaxTree& tree, TSNode written, const std::string& domain, const Declared& has);

  std::vector<std::string> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP
