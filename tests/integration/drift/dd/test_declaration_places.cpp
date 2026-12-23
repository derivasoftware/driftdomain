// Where each declaration is written (DS-1328): dd read's document gives every unit, attribute, ref, rule and check its
// file, under the folder the domain's files share, and its first and last lines; dd check places a check with no for
// at the check, and dd scene gives each rule the check's file and line.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"
#include "support/EngineCheck.hpp"
#include "support/Shell.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

class TestDeclarationPlaces : public testing::Test {
 protected:
  static fs::path zoo() { return fs::path(DD_FIXTURES) / ".." / "scene" / "zoo.dd"; }
  static fs::path driftspec() { return fs::path(DD_FIXTURES) / "domain-driftspec" / "input"; }

  static Json run(const std::vector<std::string>& args, int expected = 0) {
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(Commands::run(args, out, err), expected) << err.str();
    return Json::parse(out.str());
  }

  static Json check(const std::vector<std::string>& named) {
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_NE(support::EngineCheck::run(named, out, err), 2) << err.str();
    return Json::parse(out.str());
  }

  static Json at(const std::string& file, int line, int end) {
    return Json::object({{"file", file}, {"line", line}, {"end_line", end}});
  }

  static const Json& named(const Json& list, const std::string& key, const std::string& name) {
    for (const Json& item : list)
      if (item.value(key, std::string()) == name) return item;
    static const Json none;
    ADD_FAILURE() << "no " << name;
    return none;
  }

  /// A folder of its own, under the system's temporary folder, holding the files given.
  static fs::path folder(const std::string& name, const std::vector<std::pair<std::string, std::string>>& files) {
    const fs::path root = fs::temp_directory_path() / ("dd-places-" + name + "-" + std::to_string(Shell::process()));
    fs::remove_all(root);
    for (const auto& [path, text] : files) {
      fs::create_directories((root / path).parent_path());
      std::ofstream(root / path) << text;
    }
    return root;
  }

  /// A shop whose one check has no for and always fails, written at line 6, with one instance beside it.
  static fs::path shop(const std::string& name) {
    return folder(name, {{"domain/shop.dd",
                          "domain shop {\n  entity item : static {\n    attribute price: int\n  }\n\n"
                          "  diagnostic W-SHOP-OPEN : warning {\n    holds 1 = 2\n    message \"the shop is open\"\n  }\n}\n"},
                         {"instances/one.dd", "item one {\n  price: 3\n}\n"}});
  }
};

TEST_F(TestDeclarationPlaces, GivesEveryUnitRowAndCheckOfTheZooItsFileAndLines) {
  const Json domain = run({"read", zoo().string()})["domains"][0];
  const Json& animal = named(domain["entities"], "name", "beasts.animal");
  EXPECT_EQ(animal["location"], at("zoo.dd", 11, 15));
  EXPECT_EQ(named(animal["attributes"], "name", "diet")["location"], at("zoo.dd", 13, 13));
  EXPECT_EQ(named(animal["refs"], "name", "mother")["location"], at("zoo.dd", 14, 14));
  EXPECT_EQ(named(domain["traits"], "name", "beasts.named")["location"], at("zoo.dd", 7, 9));
  EXPECT_EQ(named(domain["enums"], "name", "beasts.diet")["location"], at("zoo.dd", 5, 5));
  EXPECT_EQ(named(domain["checks"], "code", "W-EMPTY-ENCLOSURE")["location"], at("zoo.dd", 33, 37));
}

TEST_F(TestDeclarationPlaces, NamesAFolderFileByItsPathInsideTheFolderWhereverTheFolderIsReadFrom) {
  const Json read = run({"read", driftspec().string()});
  const Json& klass = named(read["domains"][0]["entities"], "name", "structure.class");
  EXPECT_EQ(klass["location"], at("structure/class.dd", 3, 24));
  EXPECT_EQ(run({"read", fs::absolute(driftspec()).lexically_normal().string()}), read);
}

TEST_F(TestDeclarationPlaces, NamesEachFileUnderTheDeepestFolderHoldingThemAll) {
  EXPECT_EQ(Reader::sources({{"a/b/x.dd", ""}, {"a/b/c/y.dd", ""}}), (std::vector<std::string>{"x.dd", "c/y.dd"}));
  EXPECT_EQ(Reader::sources({{"a/b/x.dd", ""}, {"a/d/y.dd", ""}}), (std::vector<std::string>{"b/x.dd", "d/y.dd"}));
  EXPECT_EQ(Reader::sources({{"/w/one/zoo.dd", ""}}), (std::vector<std::string>{"zoo.dd"}));
  EXPECT_EQ(Reader::sources({{"zoo.dd", ""}}), (std::vector<std::string>{"zoo.dd"}));
}

TEST_F(TestDeclarationPlaces, PlacesTheFindingOfACheckWithNoForAtTheCheck) {
  const fs::path root = shop("free");
  const Json found = check({(root / "domain").string(), (root / "instances").string()});
  ASSERT_EQ(found["findings"].size(), 1u);
  EXPECT_EQ(found["findings"][0]["subject"], "");
  EXPECT_EQ(found["findings"][0]["location"], Json::object({{"file", "shop.dd"}, {"line", 6}}));
  fs::remove_all(root);
}

TEST_F(TestDeclarationPlaces, LeavesTheFindingOfACheckUnplacedWhenTheDocumentSaysNothingOfWhereItIsWritten) {
  const fs::path root = shop("unplaced");
  Json document = run({"read", (root / "domain").string()});
  document["domains"][0]["checks"][0].erase("location");
  std::ofstream(root / "shop.ir.json") << document.dump();
  const Json found = check({(root / "shop.ir.json").string(), (root / "instances").string()});
  ASSERT_EQ(found["findings"].size(), 1u);
  EXPECT_FALSE(found["findings"][0].contains("location"));
  fs::remove_all(root);
}

TEST_F(TestDeclarationPlaces, GivesEachRuleOfTheSceneTheFileAndLineOfItsCheck) {
  const Json scene = run({"scene", zoo().string()});
  const Json& fields = scene["fields"]["rule"];
  std::size_t file = 0;
  std::size_t line = 0;
  for (std::size_t k = 0; k < fields.size(); ++k) {
    if (fields[k] == "file") file = k;
    if (fields[k] == "line") line = k;
  }
  ASSERT_EQ(scene["rules"].size(), 3u);  // the metadomain's two on its refs and its bases, in no file of the reader's, then its check
  EXPECT_EQ(scene["rules"][0][file], "driftdomain:rules.dd");
  EXPECT_EQ(scene["rules"][1][file], "driftdomain:rules.dd");
  EXPECT_EQ(scene["rules"][2][file], "zoo.dd");
  EXPECT_EQ(scene["rules"][2][line], 33);
}
