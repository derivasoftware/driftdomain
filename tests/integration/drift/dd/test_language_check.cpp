// The driftspec domain's W-LANGUAGE-UNKNOWN (DS-962): a written language that is no lowercase word, or one edit from a
// well-known language once its version is dropped, as ds's Derivation judges it. Over tests/fixtures/engine/language.*:
// a writes pyhton and holds m; b writes Go; c python3; d rsut2; e gp; f erlang.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "drift/dd/Engine.hpp"

namespace {

namespace fs = std::filesystem;

drift::dd::Json json(const std::string& name) {
  std::ifstream in(fs::path(DD_ENGINE_FIXTURES) / name, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return drift::dd::Json::parse(text.str());
}

/// W-LANGUAGE-UNKNOWN's messages, by the bare name of the box they are about.
std::map<std::string, std::string> unknown() {
  drift::dd::Engine engine;
  engine.loadIr(json("language.ir.json"));
  engine.loadInstances(json("language.instances.json"));
  std::map<std::string, std::string> out;
  for (const auto& r : engine.run())
    if (r.finding.code == "W-LANGUAGE-UNKNOWN") out[r.finding.subject.substr(r.finding.subject.find(':') + 1)] = r.finding.message;
  return out;
}

}  // namespace

TEST(TestLanguageCheck, ANameOneEditFromAKnownLanguageAfterItsVersionIsAMisspelling) {
  const auto found = unknown();
  EXPECT_EQ(found.at("a"), "a is written in 'pyhton', which looks like a misspelling of python");
  EXPECT_EQ(found.at("d"), "d is written in 'rsut2', which looks like a misspelling of rust");
}

TEST(TestLanguageCheck, ANameThatIsNoLowercaseWordIsNoLanguage) {
  EXPECT_EQ(unknown().at("b"), "b is written in 'Go', which is no language's name: write it as one lowercase word, such as go, erlang or c++");
}

TEST(TestLanguageCheck, AKnownNameAVersionAShortNameAndAHeldValueAreNotJudged) {
  const auto found = unknown();
  for (const char* quiet : {"c", "e", "f", "m"}) EXPECT_FALSE(found.count(quiet)) << quiet;  // python3, gp, erlang, held
  EXPECT_EQ(found.size(), 3U);
}
