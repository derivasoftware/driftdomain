#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"

using drift::dd::Commands;

TEST(TestCommands, RefusesACallItDoesNotKnowWithItsUsage) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"check", "only-one.json"}, out, err), 2);
  EXPECT_EQ(err.str().rfind("usage: dd read", 0), 0u);
  EXPECT_EQ(Commands::run({}, out, err), 2);
}

TEST(TestCommands, SaysWhichDocumentItCannotRead) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"check", "/nonexistent/x.json", "/nonexistent/i.json"}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: cannot read /nonexistent/x.json\n");
}

TEST(TestCommands, ReadsADdFileThatDoesNotExistAsAReadError) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"read", "/nonexistent/x.dd"}, out, err), 1);
  EXPECT_EQ(err.str(), "/nonexistent/x.dd: cannot be read\n");
}

/// dd facts (DS-1044): a run's facts from .dd files and an instance document, or from a file set on stdin.
TEST(TestCommands, WritesTheFactsOfFilesGivenOnStdin) {
  std::istringstream in(R"({"domain": [["m.dd", "domain d {\n  module m {\n    entity box : static {}\n  }\n}\n"]],
    "instances": {"ir": "dd-ir/0", "instances": [{"kind": "d:m.box", "name": "B"}]}, "revision": "r7"})");
  std::ostringstream out;
  std::ostringstream err;
  ASSERT_EQ(Commands::run({"facts", "--stdin"}, in, out, err), 0) << err.str();
  const drift::dd::Json facts = drift::dd::Json::parse(out.str());
  EXPECT_EQ(facts["frame"]["revision"], "r7");
  EXPECT_EQ(facts["frame"]["roots"], drift::dd::Json::array({"d"}));
  ASSERT_EQ(facts["entities"].size(), 1u);
  EXPECT_EQ(facts["entities"][0]["key"], "d:B");
  EXPECT_EQ(facts["entities"][0]["kind"], "d:m.box");
}

TEST(TestCommands, RefusesFactsWithNoDomainOrAStdinThatIsNotAFileSet) {
  std::istringstream in("not json");
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"facts", "--revision", "r"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: facts: no domain named\n");
  err.str("");
  EXPECT_EQ(Commands::run({"facts", "--stdin"}, in, out, err), 2);
  EXPECT_EQ(err.str().rfind("dd: facts: ", 0), 0u);
  EXPECT_EQ(Commands::run({"facts"}, in, out, err), 2);  // nothing named: the usage
}

TEST(TestCommands, RefusesARevisionOrInstancesThatNamesNothing) {  // not taken for a domain file
  std::istringstream in;
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"facts", "domains", "--revision"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: facts: --revision names nothing\n");
  err.str("");
  EXPECT_EQ(Commands::run({"facts", "domains", "--instances"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: facts: --instances names nothing\n");
}

TEST(TestCommands, WritesADomainsDeclarationsAsTheModelFromStdin) {
  std::istringstream in(R"({"domain": [["m.dd", "domain d {\n  module m {\n    entity box : static {}\n  }\n}\n"]], "revision": "r3"})");
  std::ostringstream out;
  std::ostringstream err;
  ASSERT_EQ(Commands::run({"facts", "--stdin", "--domain"}, in, out, err), 0) << err.str();  // in either order
  const drift::dd::Json facts = drift::dd::Json::parse(out.str());
  EXPECT_EQ(facts["frame"]["revision"], "r3");
  std::vector<std::string> keys;
  for (const auto& e : facts["entities"]) keys.push_back(e["key"].get<std::string>());
  EXPECT_EQ(keys, (std::vector<std::string>{"d", "d:m.box"}));
}
