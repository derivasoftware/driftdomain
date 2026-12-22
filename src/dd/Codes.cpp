#include "drift/dd/Codes.hpp"

#include <cctype>
#include <stdexcept>

#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

using drift::core::finding::CodeId;
using drift::core::finding::SeverityId;
using drift::core::finding::SeverityRow;
using drift::core::finding::SeverityTable;

Codes::Codes(const Model& model) {
  // the severities the domains declare, each as written; one declared twice must be declared alike (DS-963)
  for (int d = 0; d < model.domainCount(); ++d)
    for (const SeverityRow& row : model.domain(d).severities) {
      const auto [kept, added] = declared_.emplace(row.name, row);
      const SeverityRow& was = kept->second;
      if (!added && (was.fails != row.fails || was.keptApart != row.keptApart || was.editor != row.editor))
        throw LoadError("severity " + row.name + " is declared twice, differently");
    }
  for (const auto& code : core()) add(code.first, code.second);
  for (const RuleDecl& rule : model.rules()) add(ofRule(rule), rule.severity);
  for (const CheckDecl& check : model.checks()) add(check.code, check.severity);
  for (int d = 0; d < model.domainCount(); ++d)
    for (const auto& rename : model.domain(d).renames) add(rename.second.first, rename.second.second);
  catalogue_ = std::make_unique<Catalogue>(rows_, SeverityTable(severities_));
}

const std::vector<std::pair<std::string, std::string>>& Codes::core() {
  static const std::vector<std::pair<std::string, std::string>> kCore = {
      {"E-KIND-UNKNOWN", "error"}, {"E-NAME-PATTERN", "error"}, {"E-ATTR-UNKNOWN", "error"}, {"E-ATTR-TYPE", "error"}, {"W-ATTR-REOPENED", "warning"},  {"E-ATTR-MISSING", "error"},
      {"E-MULTIPLICITY", "error"}, {"N-REF-OPEN", "note"},      {"E-REF-KIND", "error"},     {"E-TRANSITION", "error"},
      {"E-REF-UNPINNED", "error"}, {"W-REVISION-DRIFT", "warning"},
      // the rule language's (DS-960)
      {"E-SYNTAX", "error"}, {"E-RULE-UNKNOWN", "error"}, {"E-RULE-ARITY", "error"}, {"E-RULE-UNSAFE", "error"},
      {"E-RULE-PATTERN", "error"}, {"E-RULE-RESERVED", "error"}, {"W-RULE-NEVER-MATCHES", "warning"}, {"E-RULE-BROKEN", "error"}, {"E-RULE-UNSTRATIFIED", "error"}};
  return kCore;
}

std::string Codes::ofRule(const RuleDecl& rule) {
  if (!rule.code.empty()) return rule.code;
  return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(rule.severity[0])))) + "-" + upper(rule.owner) + "-" + upper(rule.name);
}

CodeId Codes::of(const std::string& code) const {
  const Row* row = catalogue_->codeOf(code);
  if (!row) throw std::logic_error("the catalogue holds no code " + code);
  return row->id;
}

void Codes::add(const std::string& code, const std::string& severity) {
  for (const Row& row : rows_) {
    if (row.code != code) continue;
    if (severities_[row.severity.index()].name != severity)
      throw LoadError("code " + code + " is declared " + severities_[row.severity.index()].name + " and " + severity);
    return;
  }
  const SeverityId id = this->severity(severity);
  rows_.push_back(Row{CodeId{rows_.size()}, code, id, "", ""});
}

SeverityId Codes::severity(const std::string& name) {
  for (std::size_t i = 0; i < severities_.size(); ++i)
    if (severities_[i].name == name) return SeverityId{i};
  const auto declared = declared_.find(name);
  severities_.push_back(declared != declared_.end() ? declared->second : severityRow(name));
  return SeverityId{severities_.size() - 1};
}

// a severity no domain declares, by its name: an error fails the check, info is kept apart (DS-1379); an editor shows an error, a warning, or else information
SeverityRow Codes::severityRow(const std::string& name) {
  const bool shown = name == "error" || name == "warning";
  return SeverityRow{name, name == "error", name == "info", shown ? name : std::string("information")};
}

std::string Codes::upper(std::string text) {
  for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return text;
}

}  // namespace dd
}  // namespace drift
