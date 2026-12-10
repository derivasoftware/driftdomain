// Every cost test of the generated checks has its hang guard (DS-1029, w2:p23 on !46): ctest's TIMEOUT, since a
// runaway never reaches the test's own bound after the run, and a skip where nothing counts guards nothing. Read from
// ctest's listing of this build (ctest --show-only=json-v1), as ctest itself applies it.
#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

class TestDsCostTimeouts : public ::testing::Test {
 public:
  /// ctest's listing of the build's tests.
  static nlohmann::json listed() {
    const std::string command = std::string("\"") + DS_CTEST + "\" --show-only=json-v1 --test-dir \"" + DS_BUILD + "\"";
    std::unique_ptr<FILE, int (*)(FILE*)> pipe(popen(command.c_str(), "r"), pclose);
    std::string out;
    std::array<char, 4096> chunk{};
    while (pipe && fgets(chunk.data(), static_cast<int>(chunk.size()), pipe.get())) out += chunk.data();
    return nlohmann::json::parse(out);
  }

  /// The test's TIMEOUT in seconds, or 0 when it has none.
  static double timeout(const nlohmann::json& tests, const std::string& name) {
    for (const auto& test : tests["tests"])
      if (test["name"] == name)
        for (const auto& property : test.value("properties", nlohmann::json::array()))
          if (property["name"] == "TIMEOUT") return property["value"].get<double>();
    return 0;
  }
};

TEST_F(TestDsCostTimeouts, EveryCostTestHasATimeout) {
  const nlohmann::json tests = listed();
  for (const char* name : {"test_ds_artefact_cost", "test_ds_text_cost"}) {
    const double seconds = timeout(tests, name);
    EXPECT_GT(seconds, 0) << name << " has no TIMEOUT: a runaway in it hangs the run";
    EXPECT_LE(seconds, 120) << name;
  }
}
