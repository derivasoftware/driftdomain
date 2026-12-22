// dd facts --domain, end to end (DS-1044): the driftspec domain's declarations as the model. Every declaration the
// document `dd read` gives is one entity, none lost to a name declared twice; each ref reaches every kind it names; the
// same files on disk and on stdin give the same facts.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDdFactsDomain : public ::testing::Test {
 public:
  static fs::path domain() { return fs::path(DD_DOMAINS) / "driftspec"; }

  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  static Json facts(const std::vector<std::string>& args, const std::string& stdinText = "") {
    std::istringstream in(stdinText);
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(Commands::run(args, in, out, err), 0) << err.str();
    return Json::parse(out.str());
  }
};

TEST_F(TestDdFactsDomain, HoldsEveryDeclarationOfTheDriftspecDomainAsOneEntity) {
  const Json document = drift::dd::Reader::document(drift::dd::Reader::files({domain().string()}));
  std::map<std::string, std::size_t> expected;  // per kind of declaration, how many the document writes
  std::size_t refTargets = 0;
  for (const Json& dom : document["domains"]) {
    expected["domain"] += 1;
    expected["enum"] += dom.value("enums", Json::array()).size();
    expected["check"] += dom.value("checks", Json::array()).size();
    expected["code"] += dom.value("codes", Json::array()).size();
    expected["relation"] += dom.value("relations", Json::array()).size();
    expected["type"] += dom.value("types", Json::array()).size();
    expected["tag"] += dom.value("tags", Json::array()).size();  // the semantic groups it declares (DS-1376)
    expected["words"] += dom.value("words", Json::object()).size();
    for (const char* group : {"traits", "entities"})
      for (const Json& x : dom.value(group, Json::array())) {
        expected[std::string(group) == "traits" ? "trait" : "entity"] += 1;
        if (x.contains("drawn")) expected["drawn"] += 1;  // an entity's drawn block (DS-1353)
        expected["attribute"] += x.value("attributes", Json::array()).size();
        expected["ref"] += x.value("refs", Json::array()).size();
        expected["transition"] += x.value("transitions", Json::array()).size();
        expected["rule"] += x.value("rules", Json::array()).size();
        for (const Json& a : x.value("attributes", Json::array())) expected["rule"] += a.value("rules", Json::array()).size();
        for (const Json& r : x.value("refs", Json::array())) refTargets += r["target"].is_array() ? r["target"].size() : 1;
      }
  }
  const Json got = facts({"facts", "--domain", domain().string()});
  std::map<std::string, std::size_t> counted;
  for (const Json& e : got["entities"]) counted[e["kind"].get<std::string>()] += 1;
  for (auto it = expected.begin(); it != expected.end();) it = it->second == 0 ? expected.erase(it) : std::next(it);
  EXPECT_EQ(counted, expected);
  std::size_t refs = 0;
  for (const Json& r : got["relations"]) refs += r["kind"] == "ref" ? 1 : 0;
  EXPECT_EQ(refs, refTargets);
  EXPECT_TRUE(got["findings"].empty());
}

TEST_F(TestDdFactsDomain, GivesTheSameFactsFromFilesOnDiskAndOnStdin) {
  Json given = {{"domain", Json::array()}, {"revision", "r2"}};
  for (const std::string& path : drift::dd::Reader::files({domain().string()})) given["domain"].push_back({path, text(path)});
  EXPECT_EQ(facts({"facts", "--domain", "--stdin"}, given.dump()), facts({"facts", "--domain", "--revision", "r2", domain().string()}));
}
