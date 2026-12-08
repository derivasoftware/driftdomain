// The C++ the generator writes for a domain finds, over each instance document of the domain's fixture folder, what
// the engine finds: the findings document byte for byte (DS-966). Built once per generated domain, which the build
// names with DD_GENERATED_FIXTURES (the folder of its cases: <case>.instances.json and <case>.findings.json).
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "dd_store.hpp"

namespace fs = std::filesystem;

class TestGeneratedGoldens : public ::testing::TestWithParam<std::string> {
 public:
  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    const std::string suffix = ".instances.json";
    for (const auto& entry : fs::directory_iterator(DD_GENERATED_FIXTURES)) {
      const std::string name = entry.path().filename().string();
      if (name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
        out.push_back(name.substr(0, name.size() - suffix.size()));
    }
    std::sort(out.begin(), out.end());
    return out;
  }

  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
};

TEST_P(TestGeneratedGoldens, TheGeneratedStoreFindsWhatTheEngineFinds) {
  const fs::path dir(DD_GENERATED_FIXTURES);
  dd_generated::Store store;
  store.load(dd::ojson::parse(text(dir / (GetParam() + ".instances.json"))));
  store.check();
  EXPECT_EQ(store.document(), text(dir / (GetParam() + ".findings.json")));
}

INSTANTIATE_TEST_SUITE_P(Cases, TestGeneratedGoldens, ::testing::ValuesIn(TestGeneratedGoldens::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                           std::string name = info.param;
                           std::replace(name.begin(), name.end(), '-', '_');
                           return name;
                         });
