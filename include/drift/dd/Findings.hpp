#ifndef DRIFTDOMAIN_DD_FINDINGS_HPP
#define DRIFTDOMAIN_DD_FINDINGS_HPP

#include <string>
#include <vector>

#include "drift/dd/Codes.hpp"
#include "drift/dd/Instance.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// The findings of one run, each made by the catalogue from its code: about an instance (its subject and place, a
/// code its domain renames printed as renamed), or about the workspace (no subject, no place). Written as the PoC's
/// engine writes them: sorted, those with no place first, each once.
class Findings {
 public:
  Findings(const Model& model, const Codes& codes) : model_(model), codes_(codes) {}

  /// `bound`: the other instances the check bound, by key (DS-1083).
  void emit(const std::string& code, const Instance& about, const std::string& message,
            const std::vector<std::string>& bound = {});
  /// A finding about one instance that sits where another is written, when it is (DS-1016); else where `about` is.
  void emitAt(const std::string& code, const Instance& about, const Instance& placed, const std::string& message,
              const std::vector<std::string>& bound = {});
  /// A finding about an instance, placed where something of it is written: a clause line's part (DS-1019).
  void emitAt(const std::string& code, const Instance& about, const drift::core::finding::Location& placed,
              const std::string& message, const std::vector<std::string>& bound = {});
  void emitFree(const std::string& code, const std::string& message);
  /// A finding with no subject at the place of what raised it: a check with no for, where it is written (DS-1328).
  void emitFree(const std::string& code, const std::string& message, const drift::core::finding::Location& placed);
  void clear() { reported_.clear(); }
  /// The findings so far, sorted (no place first, then file, line, code, subject, message, severity, bound keys), each
  /// once.
  std::vector<Reported> sorted() const;
  /// {"findings": [...]} indented by two, a newline at the end, each line it prints once (findings that differ only by
  /// their bound keys print one, DS-1083); a kept-apart severity's findings under "coverage",
  /// after them, when there is one (DS-963).
  /// `not_read` follows the findings when it lists a domain: the domains named and not loaded (DS-1004).
  std::string written(const std::vector<Reported>& findings, const std::vector<std::string>& notRead = {}) const;
  /// Whether a finding's severity fails the check (DS-963).
  bool fails(const std::vector<Reported>& findings) const;

 private:
  bool before(const Reported& a, const Reported& b) const;
  bool same(const Reported& a, const Reported& b) const;
  const std::string& severityName(const Reported& reported) const;

  const Model& model_;
  const Codes& codes_;
  std::vector<Reported> reported_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_FINDINGS_HPP
