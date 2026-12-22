#ifndef DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP
#define DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP

#include <map>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// The severities a domain has and the codes it declares.
struct DeclaredCodes {
  std::set<std::string> severities;
  std::set<std::string> codes;
};

/// DS-1379: the severities a domain has and the codes its diagnostics declare, over all its files, and where it writes
/// one it does not have. Refused, each where it is written: a severity the domain does not declare (error, warning and
/// info when it declares none), and a case of a code no diagnostic nor code declares.
class DiagnosticUses {
 public:
  /// Every refusal of `trees`, in the order read; the document's reader says them with its others, at once.
  static std::vector<std::string> refused(const std::vector<SyntaxTree>& trees);

 private:
  /// Every item of a domain or a module, those of its modules among them.
  static void items(TSNode holder, const std::function<void(TSNode)>& visit);
  void declared(const SyntaxTree& tree, TSNode domain, DeclaredCodes& into);
  void used(const SyntaxTree& tree, TSNode domain, const std::string& name, const DeclaredCodes& has);
  void severity(const SyntaxTree& tree, TSNode written, const std::string& domain, const DeclaredCodes& has);

  std::vector<std::string> errors_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DIAGNOSTICUSES_HPP
