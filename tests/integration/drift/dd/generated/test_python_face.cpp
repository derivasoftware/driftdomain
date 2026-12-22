// The Python module of the shop domain (DS-1364), used by a program in Python (shop_scenarios.py) that does what the C one
// does with its C layer, and held to dd check over the same instances, as the metadomain's module is over its own. The
// module built under AddressSanitizer runs every scenario over and over: no bad access, and the process holds what it held.
#include <gtest/gtest.h>
#include <sys/wait.h>

#include <array>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"

class TestPythonFace : public ::testing::Test {
 protected:
  /// What a command writes, and its exit status.
  static std::pair<std::string, int> run(const std::string& command) {
    std::string out;
    FILE* pipe = popen(command.c_str(), "r");
    std::array<char, 4096> buffer{};
    std::size_t n = 0;
    while ((n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0) out.append(buffer.data(), n);
    const int status = pclose(pipe);
    return {out, WIFEXITED(status) ? WEXITSTATUS(status) : -1};
  }
  static std::string python(const std::string& modules) { return "PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=\"" + modules + "\" \"" DD_PYTHON "\" "; }
  static void holds(const std::string& scenario, const std::string& modules = DD_SHOP_PYTHON, const std::string& before = "") {
    const auto [out, status] = run(before + python(modules) + "\"" DD_SHOP_SCENARIOS "\" " + scenario + " 2>&1");
    EXPECT_EQ(status, 0) << out;
  }
  static std::string ddCheck(const std::string& domain, const std::string& instances) {
    std::ostringstream out, err;
    drift::dd::Commands::run({"check", domain, instances}, out, err);
    EXPECT_EQ(err.str(), "");
    return out.str();
  }
};

TEST_F(TestPythonFace, AProgramMakesChangesAndDeletesEntities) { holds("makes_changes_and_deletes"); }
TEST_F(TestPythonFace, AProgramNavigatesRefsBothWays) { holds("navigates_refs_both_ways"); }
TEST_F(TestPythonFace, AProgramReadsAndWritesEveryType) { holds("reads_and_writes_every_type"); }
TEST_F(TestPythonFace, ARefusalIsAPythonExceptionAndChangesNothing) { holds("refuses_and_says_why"); }
TEST_F(TestPythonFace, ADocumentIsLoadedWholeOrNotAtAll) { holds("loads_a_document_whole_or_not_at_all"); }
TEST_F(TestPythonFace, AFindingIsAnObjectWithTheLiveEntityItIsAbout) { holds("checks_when_asked"); }
TEST_F(TestPythonFace, AnEntityKeepsItsStoreAlive) { holds("an_entity_keeps_its_store"); }

TEST_F(TestPythonFace, TheShopsInstancesFindWhatDdCheckFinds) {
  const auto [out, status] = run(python(DD_SHOP_PYTHON) + "\"" DD_SHOP_SCENARIOS "\" findings_of \"" DD_SHOP "/shop.instances.json\"");
  EXPECT_EQ(status, 0);
  EXPECT_EQ(out, ddCheck(DD_SHOP "/shop.dd", DD_SHOP "/shop.instances.json"));
  EXPECT_NE(out.find("E-ORDER-NO-CUSTOMER"), std::string::npos);
}

TEST_F(TestPythonFace, TheMetadomainsInstancesFindWhatDdCheckFinds) {
  const std::string broken = DD_META_INSTANCES "/broken.dd", document = ::testing::TempDir() + "/python_face.broken.json";
  std::ofstream(document, std::ios::binary) << drift::dd::InstanceReader::document(broken, "driftdomain").dump();
  const auto [out, status] = run(python(DD_META_PYTHON) + "-c \"import metadomain as m; s = m.Store(); s.load(open('" + document +
                                 "', 'rb').read()); s.check(); print(s.findings_json(), end='')\"");
  EXPECT_EQ(status, 0);
  EXPECT_EQ(out, ddCheck(DD_METADOMAIN, broken));
}

TEST_F(TestPythonFace, RoundAfterRoundTheProcessHoldsWhatItHeld) { holds("leaks_nothing 100"); }

#ifdef DD_ASAN_RUNTIME
TEST_F(TestPythonFace, UnderAddressSanitizerNoAccessIsBadAndNothingIsLeft) {
  // Python itself is no ASan program, nor a C++ one: ASan's runtime comes first, then C++'s, whose throw it finds when it
  // starts and Python does not load; Python's memory comes from malloc so each block is watched; what
  // the interpreter leaves at its exit is its own, so a leak is told by the bytes that grow
  holds("leaks_nothing 100", DD_SHOP_ASAN, "LD_PRELOAD=\"" DD_ASAN_RUNTIME "\" ASAN_OPTIONS=detect_leaks=0 PYTHONMALLOC=malloc ");
}
#endif
