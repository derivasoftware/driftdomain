// dd check, end to end, on a domain whose attribute is typed by an enum's full path, the enum declared in another file
// and module (DS-1159): the domain loads (it was refused, "unknown type"), a value of the enum passes and one outside
// it is a finding on its instance.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestQualifiedEnumTypes : public ::testing::Test {
 protected:
  void SetUp() override {
    root_ = fs::temp_directory_path() / ("dd-qualified-enum-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) +
                                         "-" + ::testing::UnitTest::GetInstance()->current_test_info()->name());
    fs::remove_all(root_);
    fs::create_directories(root_ / "domain");
    write(root_ / "domain" / "enums.dd", "domain d {\n  module catalogue {\n    module enums {\n      enum mark { red, blue }\n    }\n  }\n}\n");
    write(root_ / "domain" / "shop.dd",
          "domain d {\n  module shop {\n    entity item {\n      attribute m: catalogue.enums.mark\n      attribute o: catalogue.enums.mark?\n"
          "    }\n  }\n}\n");
  }
  void TearDown() override { fs::remove_all(root_); }

  static void write(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
  }

  /// dd check over the domain and one instance of shop.item with `m`; its exit code and its findings.
  std::pair<int, drift::dd::Json> check(const std::string& name, const std::string& m) const {
    const fs::path instances = root_ / (name + ".instances.json");
    write(instances, "{\"ir\": \"dd-ir/0\", \"workspace\": \"w\", \"instances\": [{\"kind\": \"d:shop.item\", \"name\": \"" + name +
                         "\", \"attributes\": {\"m\": \"" + m + "\"}, \"refs\": {}, \"location\": {\"file\": \"w.txt\", \"line\": 1}}]}");
    std::ostringstream out;
    std::ostringstream err;
    const int code = support::EngineCheck::run({(root_ / "domain").string(), instances.string()}, out, err);
    if (code == 2) return {code, drift::dd::Json::object({{"error", err.str()}})};
    return {code, drift::dd::Json::parse(out.str())};
  }

  fs::path root_;
};

TEST_F(TestQualifiedEnumTypes, LoadsTheDomainAndPassesAValueOfTheEnum) {
  const auto [code, found] = check("good", "red");
  ASSERT_NE(code, 2) << found.dump();
  EXPECT_TRUE(found.at("findings").empty()) << found.dump();
}

TEST_F(TestQualifiedEnumTypes, FindsAValueOutsideTheEnumOnItsInstance) {
  const auto [code, found] = check("bad", "green");
  ASSERT_NE(code, 2) << found.dump();
  ASSERT_FALSE(found.at("findings").empty()) << found.dump();
  bool onIt = false;
  for (const auto& f : found.at("findings")) onIt = onIt || f.value("subject", "") == "d:bad";
  EXPECT_TRUE(onIt) << found.dump();
}
