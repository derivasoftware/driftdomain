// The driftspec domain's modules other than artefacts, read by dd from domains/driftspec and generated at build time as
// ds's Metamodel tables alone (python -m driftdomain.ir.dsgenerator --only <module>, DS-1026). Each module is written:
// its fields of the domain's types number, patterns, records and set<enum> are the builders ds writes by hand for them
// in src/ds/model/Metamodel.cpp, each module appends its own kinds, and only artefacts defines artefact(). DS_MODULES
// is where the build wrote them.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>

namespace fs = std::filesystem;

class TestDsModules : public ::testing::TestWithParam<std::tuple<std::string, std::string>> {
 public:
  /// The file with its whitespace runs as one space, so a builder reads alike however the formatter breaks it.
  static std::string flat(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    std::string text;
    for (const char c : out.str()) {
      const bool space = c == ' ' || c == '\n' || c == '\t';
      if (!space || (!text.empty() && text.back() != ' ')) text += space ? ' ' : c;
    }
    return text;
  }
};

/// One module's tables (REQ-01329-1): appending its own kinds, leaving artefact() to artefacts, and holding the field
/// ds's Metamodel.cpp writes for one of the four types.
TEST_P(TestDsModules, AModulesTablesHoldItsFieldsAsDsWritesThem) {
  const auto& [module, field] = GetParam();
  const fs::path file = fs::path(DS_MODULES) / ("Metamodel" + module + ".cpp");
  ASSERT_TRUE(fs::exists(file)) << file;
  const std::string text = flat(file);
  EXPECT_NE(text.find("void Metamodel::append" + module + "(std::vector<KindSpec>& k) {"), std::string::npos) << text;
  EXPECT_EQ(text.find("Metamodel::artefact()"), std::string::npos) << text;
  EXPECT_NE(text.find(field), std::string::npos) << field << "\n" << text;
}

INSTANTIATE_TEST_SUITE_P(
    Modules, TestDsModules,
    ::testing::Values(
        std::make_tuple("Structure", R"(derived("stereotypes", FieldType::Names, "what the check reads from the declaration)"),
        std::make_tuple("Behaviour", R"(syntax("argc", FieldType::Number, "how many arguments"))"),
        std::make_tuple("Logic", R"(syntax("transitions", FieldType::Records, "its transitions)"),
        std::make_tuple("Views", R"(writtenField("include", FieldType::Patterns, "what it shows"))"),
        std::make_tuple("Views", R"(closed("hide", FieldType::Names, "the compartments it leaves out", {"fields", "methods"}))")));
