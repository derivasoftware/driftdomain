#ifndef DRIFTDOMAIN_DD_CODES_HPP
#define DRIFTDOMAIN_DD_CODES_HPP

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/finding/Catalogue.hpp"
#include "drift/core/finding/CodeId.hpp"
#include "drift/core/finding/CodeRow.hpp"
#include "drift/core/finding/SeverityRow.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/RuleDecl.hpp"

namespace drift {
namespace dd {

/// The codes a loaded model can report, as driftcore's catalogue of codes that are data (DS-598): the core checks'
/// codes, each rule's, each check's and each rename's, one row per printed code, over a severity table of every
/// severity they name. A code printed with two severities is refused when the catalogue is made.
class Codes {
 public:
  using Row = drift::core::finding::CodeRow<drift::core::finding::CodeId>;
  using Catalogue = drift::core::finding::Catalogue<drift::core::finding::CodeId, Row>;

  /// LoadError when two declarations print one code with two severities.
  explicit Codes(const Model& model);

  /// The free checks' codes and severities.
  static const std::vector<std::pair<std::string, std::string>>& core();
  /// The code a failed rule prints: its own, else its severity's initial, its owner and its name, upper-cased.
  static std::string ofRule(const RuleDecl& rule);
  /// The id of a printed code, which the catalogue always holds: ids come from codeOf, never made by hand.
  drift::core::finding::CodeId of(const std::string& code) const;
  const Catalogue& catalogue() const { return *catalogue_; }

 private:
  void add(const std::string& code, const std::string& severity);
  drift::core::finding::SeverityId severity(const std::string& name);
  static drift::core::finding::SeverityRow severityRow(const std::string& name);
  static std::string upper(std::string text);

  std::vector<Row> rows_;
  std::vector<drift::core::finding::SeverityRow> severities_;
  std::map<std::string, drift::core::finding::SeverityRow> declared_;  ///< by name, as the domains declare them
  std::unique_ptr<Catalogue> catalogue_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CODES_HPP
