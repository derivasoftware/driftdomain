// The engine moved from the PoC (spike/dd-engine f2431da7) gives every one of its goldens byte for byte, and those
// of the domains invented since (DS-1383), and refuses its rejects, with its findings made by driftcore's catalogue (DS-598).
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Engine.hpp"
#include "drift/dd/LoadError.hpp"

namespace fs = std::filesystem;

class TestEngineGoldens : public ::testing::TestWithParam<std::string> {
 public:
  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    for (const auto& entry : fs::directory_iterator(DD_ENGINE_FIXTURES)) {
      const std::string name = entry.path().filename().string();
      const std::string suffix = ".instances.json";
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
  static drift::dd::Json json(const fs::path& path) { return drift::dd::Json::parse(text(path)); }
};

TEST_P(TestEngineGoldens, GivesThePocsFindingsByteForByte) {
  const fs::path dir(DD_ENGINE_FIXTURES);
  const fs::path own = dir / (GetParam() + ".ir.json");
  drift::dd::Engine engine;
  engine.loadIr(json(fs::exists(own) ? own : dir / "parcels.ir.json"));
  engine.loadInstances(json(dir / (GetParam() + ".instances.json")));
  EXPECT_EQ(engine.written(engine.run()), text(dir / (GetParam() + ".findings.json")));
}

INSTANTIATE_TEST_SUITE_P(Cases, TestEngineGoldens, ::testing::ValuesIn(TestEngineGoldens::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                           std::string name = info.param;
                           std::replace(name.begin(), name.end(), '-', '_');
                           return name;
                         });

class TestEngineRefuses : public ::testing::TestWithParam<std::string> {};

TEST_P(TestEngineRefuses, ADocumentThatBreaksTheContract) {
  drift::dd::Engine engine;
  EXPECT_THROW(engine.loadIr(TestEngineGoldens::json(fs::path(DD_ENGINE_FIXTURES) / "reject" / (GetParam() + ".ir.json"))),
               drift::dd::LoadError);
}

INSTANTIATE_TEST_SUITE_P(Rejects, TestEngineRefuses, ::testing::Values("entities-missing", "held-no-tree", "parent-of-nothing", "refs-compared", "value-of-no-enum"),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                           std::string name = info.param;
                           std::replace(name.begin(), name.end(), '-', '_');
                           return name;
                         });
