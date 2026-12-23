#include <gtest/gtest.h>

#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

using drift::dd::Commands;

TEST(TestCommands, RefusesACallItDoesNotKnowWithItsUsage) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"check"}, out, err), 2);
  EXPECT_EQ(err.str().rfind("usage: dd read", 0), 0u);
  EXPECT_EQ(Commands::run({}, out, err), 2);
}

TEST(TestCommands, SaysWhichDocumentItCannotRead) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(support::EngineCheck::run({"/nonexistent/x.json", "/nonexistent/i.json"}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: cannot read /nonexistent/x.json\n");
}

TEST(TestCommands, ReadsADdFileThatDoesNotExistAsAReadError) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"read", "/nonexistent/x.dd"}, out, err), 1);
  EXPECT_EQ(err.str(), "/nonexistent/x.dd: cannot be read\n");
}

/// dd read --clauses (DS-1374): each check with its clauses as written, last among its keys; without it, the document
/// dd read always wrote; and the flag alone names nothing to read.
TEST(TestCommands, ReadsEachChecksClausesOnlyWhenAsked) {
  const std::string zoo = std::string(DD_FIXTURES) + "/../scene/zoo.dd";
  const auto read = [](const std::vector<std::string>& args, int expected) {
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(Commands::run(args, out, err), expected) << err.str();
    return expected == 0 ? out.str() : err.str();
  };
  const std::string plain = read({"read", zoo}, 0);
  drift::dd::Json asked = drift::dd::Json::parse(read({"read", "--clauses", zoo}, 0));
  for (drift::dd::Json& check : asked["domains"][0]["checks"]) {
    EXPECT_EQ(check["clauses"][0][0], "diagnostic");
    EXPECT_EQ(std::prev(check.end()).key(), "clauses");
    check.erase("clauses");
  }
  EXPECT_EQ(asked.dump(2, ' ', false) + "\n", plain);
  EXPECT_EQ(read({"read", "--clauses"}, 1), "dd: read names no .dd file or folder\n");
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

/// dd meaning (DS-1045): two versions of a domain and an instance document, or both on stdin.
TEST(TestCommands, RefusesAMeaningWithoutTwoVersionsAndInstances) {
  std::istringstream in;
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"meaning", "a.json", "--instances"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: meaning: --instances names nothing\n");
  err.str("");
  EXPECT_EQ(Commands::run({"meaning", "a.json", "--instances", "i.json"}, in, out, err), 2);
  EXPECT_EQ(err.str(), "dd: meaning: name two versions of a domain and --instances\n");
}

TEST(TestCommands, WritesTheMeaningOfTwoVersionsGivenOnStdin) {
  std::istringstream in(R"({"before": [["m.dd", "domain d {\n  module m {\n    entity box : static {}\n  }\n}\n"]],
    "after": [["m.dd", "domain d {\n  module m {\n    entity crate : static {}\n  }\n}\n"]],
    "instances": {"ir": "dd-ir/0", "instances": [{"kind": "d:m.box", "name": "A"}]}})");
  std::ostringstream out;
  std::ostringstream err;
  ASSERT_EQ(Commands::run({"meaning", "--stdin"}, in, out, err), 0) << err.str();
  const drift::dd::Json meaning = drift::dd::Json::parse(out.str());
  ASSERT_EQ(meaning["changes"].size(), 1u);  // two empty kinds, one gone and one new: the ladder pairs them, a rename
  EXPECT_EQ(meaning["changes"][0]["key"], "d:m.crate");
  EXPECT_EQ(meaning["changes"][0]["from"], "d:m.box");
  EXPECT_EQ(meaning["changes"][0]["verdict"], "breaking");
  EXPECT_EQ(meaning["predicted"][0]["key"], "d:m.crate");
  EXPECT_EQ(meaning["observed"][0]["code"], "E-KIND-UNKNOWN");
  EXPECT_EQ(meaning["predicted"][0]["why"], "kind removed: d:m.box");
  EXPECT_EQ(meaning["counts"]["unattributed"], 0);
  EXPECT_EQ(meaning["counts"]["unobserved"], 0);
}
