// The C++ reader against the PoC's (DS-598): every example of the grammar and every domain of the PoC read into the
// document the Python reader (spike/dd-poc-syntax, syntax/reader/dd_read.py) wrote for it, re-recorded with each
// declaration's location (DS-1328), byte for byte. The domains invented since (DS-1383) are held to the document this reader wrote, read by hand.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"

using drift::dd::Reader;
using drift::dd::ReadError;

/// The byte-for-byte cases: each a folder with its input files and the document the PoC's reader wrote for them.
class TestReadDomains : public testing::TestWithParam<std::string> {
 protected:
  static std::string readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
  }
};

/// Files written for a refusal, in the system's temporary folder.
class TestReadDomainsRefuses : public testing::Test {
 protected:
  static std::filesystem::path written(const std::string& name, const std::string& text) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / name;
    std::ofstream(path, std::ios::binary) << text;
    return path;
  }
};

TEST_P(TestReadDomains, ReadsTheDocumentThePocsReaderWrites) {
  const std::filesystem::path at = std::filesystem::path(DD_FIXTURES) / GetParam();
  const std::string got = Reader::written(Reader::document(Reader::files({(at / "input").generic_string()})));
  EXPECT_EQ(got, readFile(at / "expected.ir.json"));
}

INSTANTIATE_TEST_SUITE_P(EveryCase, TestReadDomains,
                         testing::Values("example-checks", "example-forms", "example-groups", "example-held", "example-metamodel",
                                         "example-modules", "example-quantifiers", "example-records", "example-sample", "example-sketch", "example-trait-refs", "domain-depots",
                                         "domain-driftspec", "domain-lockers", "domain-parcels"),
                         [](const testing::TestParamInfo<std::string>& info) {
                           std::string name;
                           for (const char c : info.param) name += c == '-' ? '_' : c;
                           return name;
                         });

TEST_F(TestReadDomainsRefuses, AFileThatDoesNotParseByItsPlace) {
  const std::filesystem::path bad = written("dd_bad.dd", "domain d {\n  entity {\n}\n");
  try {
    Reader::document({bad.generic_string()});
    ADD_FAILURE() << "a file that does not parse was read";
  } catch (const ReadError& error) {
    const std::string what = error.what();
    EXPECT_EQ(what.rfind(bad.generic_string() + ":2:", 0), 0u) << what;
    EXPECT_NE(what.find(": syntax error"), std::string::npos) << what;
  }
}

TEST_F(TestReadDomainsRefuses, ANameDeclaredTwiceAtBothPlaces) {
  const std::filesystem::path one = written("dd_one.dd", "domain d {\n  entity a {\n  }\n}\n");
  const std::filesystem::path two = written("dd_two.dd", "domain d {\n  entity a {\n  }\n}\n");
  try {
    Reader::document({one.generic_string(), two.generic_string()});
    ADD_FAILURE() << "a name declared twice was read";
  } catch (const ReadError& error) {
    EXPECT_EQ(std::string(error.what()), two.generic_string() + ":2:10: duplicate entity a in domain d; first declared at " +
                                             one.generic_string() + ":2:10\n" + one.generic_string() +
                                             ":2:10: entity a in domain d declared again at " + two.generic_string() + ":2:10");
  }
}
