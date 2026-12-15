// The driftspec domain's catalogue, generated at build time as ds's Code.hpp and Codes.cpp (DS-1183), compiled against
// a double of ds's Metamodel (tests/support/dscodes) and handed to driftcore's catalogue as ds hands it: every code of
// the domain, in its order, word for word, and its severity rows.
#include <gtest/gtest.h>

#include <cstddef>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/core/finding/Catalogue.hpp"
#include "drift/core/finding/SeverityTable.hpp"
#include "drift/ds/model/Metamodel.hpp"

using drift::ds::model::Code;
using drift::ds::model::Metamodel;

namespace {

nlohmann::json domain() {
  std::ifstream in(DS_IR);
  const nlohmann::json ir = nlohmann::json::parse(in);
  return ir.at("domains").at(0);
}

}  // namespace

/// REQ-01635-1: every code the domain declares is one Code and one row, in the domain's order, its severity, meaning
/// and fix the domain's word for word; driftcore's catalogue takes the rows as ds's metamodel builds it.
TEST(TestDsCodes, EveryCodeOfTheDomainIsOneRowInItsOrderWordForWordAndDriftcoresCatalogueTakesThem) {
  const nlohmann::json d = domain();
  const auto& codes = d.at("codes");
  const auto rows = Metamodel::buildCodes();
  const auto severities = Metamodel::buildSeverities();
  ASSERT_EQ(rows.size(), codes.size());
  EXPECT_EQ(static_cast<std::size_t>(Code::last_) + 1, codes.size());
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const auto& c = codes.at(i);
    EXPECT_EQ(static_cast<std::size_t>(rows[i].id), i);
    EXPECT_EQ(rows[i].code, c.at("code").get<std::string>());
    EXPECT_EQ(severities.at(rows[i].severity.index()).name, c.at("severity").get<std::string>()) << rows[i].code;
    EXPECT_EQ(rows[i].meaning, c.value("meaning", "")) << rows[i].code;
    EXPECT_EQ(rows[i].fix, c.value("fix", "")) << rows[i].code;
  }
  const drift::core::finding::Catalogue<Code> catalogue(rows, drift::core::finding::SeverityTable(severities));
  EXPECT_EQ(catalogue.rows().size(), codes.size());
}

/// REQ-01635-1: the severity table is the domain's severity rows in its order, each as ds's Severity names it.
TEST(TestDsCodes, TheSeverityTableIsTheDomainsRowsInItsOrder) {
  const nlohmann::json d = domain();
  const auto& written = d.at("severities");
  const auto rows = Metamodel::buildSeverities();
  ASSERT_EQ(rows.size(), written.size());
  for (std::size_t i = 0; i < rows.size(); ++i) {
    EXPECT_EQ(rows[i].name, written.at(i).at("name").get<std::string>());
    EXPECT_EQ(rows[i].fails, written.at(i).value("fails", false));
    EXPECT_EQ(rows[i].keptApart, written.at(i).value("kept_apart", false));
    EXPECT_EQ(rows[i].editor, written.at(i).at("editor").get<std::string>());
  }
  EXPECT_EQ(rows.at(drift::ds::model::Severity::error.index()).name, "error");
  EXPECT_EQ(rows.at(drift::ds::model::Severity::warning.index()).name, "warning");
  EXPECT_EQ(rows.at(drift::ds::model::Severity::coverage.index()).name, "coverage");
}

/// REQ-01634-1, read through the generator: a code's note is its Code value's comment in the generated enum.
TEST(TestDsCodes, ACodesNoteIsItsValuesCommentInTheEnum) {
  std::ifstream in(std::string(DS_CODES) + "/include/drift/ds/model/Code.hpp");
  const std::string header((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::size_t noted = 0;
  const nlohmann::json d = domain();  // named: a range over a temporary's member would read freed memory
  for (const auto& c : d.at("codes")) {
    if (!c.contains("note")) continue;
    ++noted;
    std::string value = c.at("code").get<std::string>();
    for (char& ch : value)
      if (ch == '-') ch = '_';
    const std::size_t at = header.find("  " + value + ",");
    ASSERT_NE(at, std::string::npos) << value;
    const std::string line = header.substr(at, header.find('\n', at) - at);
    EXPECT_NE(line.find("///< " + c.at("note").get<std::string>()), std::string::npos) << line;
  }
  EXPECT_GT(noted, 0u);
}
