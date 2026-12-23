// The C++ the generator writes for a domain finds, over each instance document of the domain's cases, what the
// engine finds: the findings document byte for byte (DS-966). Built once per generated domain. DD_GENERATED_FIXTURES
// is the folder of the engine's cases (<case>.instances.json, <case>.findings.json) and DD_GENERATED_IR the IR the
// library was generated from: as the engine's own test reads them, a case with its own <case>.ir.json is that IR's,
// any other is the parcels', or, with DD_GENERATED_IR "*", the generated domain's. DD_GENERATED_GOLDEN, when set, names the one golden every case is held to.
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
      if (name.size() <= suffix.size() || name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
      const std::string name_of_case = name.substr(0, name.size() - suffix.size());
      const bool own = fs::exists(fs::path(DD_GENERATED_FIXTURES) / (name_of_case + ".ir.json"));
      // "*": every case of the folder is the one generated domain's (a whole domain's golden, DS-964)
      const std::string ir = DD_GENERATED_IR;
      if (own ? name_of_case == ir : (ir == "parcels" || ir == "*")) out.push_back(name_of_case);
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
  store.load(drift::dd::store::Ojson::parse(text(dir / (GetParam() + ".instances.json"))));
  store.check();
#ifdef DD_GENERATED_GOLDEN
  const std::string golden = DD_GENERATED_GOLDEN;
#else
  const std::string golden = GetParam() + ".findings.json";
#endif
  EXPECT_EQ(store.document(), text(dir / golden));
}

INSTANTIATE_TEST_SUITE_P(Cases, TestGeneratedGoldens, ::testing::ValuesIn(TestGeneratedGoldens::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                           std::string name = info.param;
                           std::replace(name.begin(), name.end(), '-', '_');
                           return name;
                         });
