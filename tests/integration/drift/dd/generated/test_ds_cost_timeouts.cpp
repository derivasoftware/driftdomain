// Every cost test has its hang guard (DS-1029, w2:p23 on !46): ctest's TIMEOUT, since a runaway never reaches the
// test's own bound after the run, and a skip where nothing counts guards nothing. A cost test is any whose name ends in
// _cost (w2:pC), so one added later is held too. Read from ctest's listing of this build (ctest --show-only=json-v1),
// as ctest itself applies it.
#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "support/Shell.hpp"

class TestDsCostTimeouts : public ::testing::Test {
 public:
  /// ctest's listing of the build's tests.
  static nlohmann::json listed() {
    const std::string command = std::string("\"") + DS_CTEST + "\" --show-only=json-v1 --test-dir \"" + DS_BUILD + "\"";
    std::unique_ptr<FILE, int (*)(FILE*)> pipe(Shell::open(command), Shell::close);
    std::string out;
    std::array<char, 4096> chunk{};
    while (pipe && fgets(chunk.data(), static_cast<int>(chunk.size()), pipe.get())) out += chunk.data();
    return nlohmann::json::parse(out);
  }

  /// Whether a test's name ends in _cost.
  static bool cost(const std::string& name) {
    static const std::string kSuffix = "_cost";
    return name.size() > kSuffix.size() && name.compare(name.size() - kSuffix.size(), kSuffix.size(), kSuffix) == 0;
  }

  /// The test's TIMEOUT in seconds, or 0 when it has none.
  static double timeout(const nlohmann::json& test) {
    for (const auto& property : test.value("properties", nlohmann::json::array()))
      if (property["name"] == "TIMEOUT") return property["value"].get<double>();
    return 0;
  }
};

TEST_F(TestDsCostTimeouts, EveryCostTestHasATimeout) {
  const nlohmann::json tests = listed();
  std::size_t costs = 0;
  for (const auto& test : tests["tests"]) {
    const std::string name = test["name"].get<std::string>();
    if (!cost(name)) continue;
    ++costs;
    const double seconds = timeout(test);
    EXPECT_GT(seconds, 0) << name << " has no TIMEOUT: a runaway in it hangs the run";
  }
  EXPECT_GE(costs, 7u);  // test_rules_cost, test_ds_artefact_cost, test_ds_text_cost, test_ds_closure_cost, test_ds_fields_cost,
                         // test_ds_language_cost, test_generated_cost: the listing was read
}
