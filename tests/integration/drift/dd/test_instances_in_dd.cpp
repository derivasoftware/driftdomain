// Instances written in .dd files (DS-963): the C++ InstanceReader writes the instance document the PoC's reader writes
// of the same files, byte for byte, and dd check reads a folder of them as it reads that document.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/Reader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestInstancesInDd : public ::testing::TestWithParam<std::string> {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
  static fs::path dir() { return fs::path(DD_INSTANCE_FIXTURES); }
};

TEST_P(TestInstancesInDd, WritesTheInstanceDocumentThePocsReaderWritesByteForByte) {
  const drift::dd::Json read = drift::dd::InstanceReader::document((dir() / GetParam()).string(), "driftspec");
  EXPECT_EQ(drift::dd::Reader::written(read), text(dir() / (GetParam() + ".instances.json")));
}

TEST_P(TestInstancesInDd, DdCheckReadsAFolderOfInstancesAsItReadsTheirDocument) {
  std::ostringstream out, err;
  const int code = support::EngineCheck::run({(dir() / "domain").string(), (dir() / GetParam()).string()}, out, err);
  EXPECT_TRUE(err.str().empty()) << err.str();
  EXPECT_EQ(code, GetParam() == "broken" ? 1 : 0);  // broken holds errors
  EXPECT_EQ(out.str(), text(dir() / (GetParam() + ".findings.json")));  // as dd check gives of the PoC's document
}

INSTANTIATE_TEST_SUITE_P(Cases, TestInstancesInDd, ::testing::Values("project", "broken"));

TEST(TestInstancesInDdOne, NamesAFileReadAloneByItsNameAndRefusesABareKindWhenSeveralDomainsAreLoaded) {
  const fs::path file = fs::path(DD_INSTANCE_FIXTURES) / "project" / "finding.dd";
  const drift::dd::Json read = drift::dd::InstanceReader::document(file.string(), "driftspec");
  EXPECT_EQ(read["workspace"], "finding.dd");
  ASSERT_FALSE(read["instances"].empty());
  EXPECT_EQ(read["instances"][0]["location"]["file"], "finding.dd");
  EXPECT_EQ(read["instances"][0]["kind"], "driftspec:requirement");
  try {
    drift::dd::InstanceReader::document(file.string(), "");
    FAIL() << "a bare kind was read with no domain to read it in";
  } catch (const drift::dd::LoadError& refused) {
    EXPECT_NE(std::string(refused.what()).find("finding.dd:3:"), std::string::npos) << refused.what();
    EXPECT_NE(std::string(refused.what()).find("write it domain:requirement"), std::string::npos) << refused.what();
  }
}

TEST(TestInstancesInDdOne, DdCheckRefusesInstancesItCannotReadWithTwoNotOne) {
  // 1 says a finding fails the check; a document it cannot read is refused (DS-963, w2:p23 on !37)
  const fs::path dir = fs::temp_directory_path() / ("dd-unreadable-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()));
  fs::remove_all(dir);
  fs::create_directories(dir);
  std::ofstream(dir / "x.dd") << "requirement REQ-00001-1 {\n  title: \n";
  const std::string domain = (fs::path(DD_INSTANCE_FIXTURES) / "domain").string();
  std::ostringstream out, err;
  EXPECT_EQ(support::EngineCheck::run({domain, dir.string()}, out, err), 2);
  EXPECT_NE(err.str().find("x.dd:"), std::string::npos) << err.str();
  EXPECT_EQ(support::EngineCheck::run({domain, (dir / "none.dd").string()}, out, err), 2);
  fs::remove_all(dir);
}
