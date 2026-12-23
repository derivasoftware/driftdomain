// The Python module of the shop domain (DS-1364), used by a program in Python (shop_scenarios.py) that does what the C one
// does with its C layer, and held to dd check over the same instances, as the metadomain's module is over its own. The
// module built under AddressSanitizer runs every scenario over and over: no bad access, and the process holds what it held.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "support/EngineCheck.hpp"
#include "support/Scratch.hpp"
#include "support/Shell.hpp"

class TestPythonFace : public ::testing::Test {
 protected:
  /// The command that starts Python with the module of that folder.
  static std::string python(const std::string& modules) {
    Shell::set("PYTHONDONTWRITEBYTECODE", "1");
    Shell::set("PYTHONPATH", modules);
    return "\"" DD_PYTHON "\" ";
  }
  static void holds(const std::string& scenario, const std::string& modules = DD_SHOP_PYTHON, const std::string& before = "") {
    const auto [out, status] = Shell::run(before + python(modules) + "\"" DD_SHOP_SCENARIOS "\" " + scenario + " 2>&1");
    EXPECT_EQ(status, 0) << out;
  }
  static std::string ddCheck(const std::string& domain, const std::string& instances) {
    std::ostringstream out, err;
    support::EngineCheck::run({domain, instances}, out, err);
    EXPECT_EQ(err.str(), "");
    return out.str();
  }
};

TEST_F(TestPythonFace, AProgramMakesChangesAndDeletesEntities) { holds("makes_changes_and_deletes"); }
TEST_F(TestPythonFace, AProgramNavigatesRefsBothWays) { holds("navigates_refs_both_ways"); }
TEST_F(TestPythonFace, AProgramReadsAndWritesEveryType) { holds("reads_and_writes_every_type"); }
TEST_F(TestPythonFace, ASetOfAnEnumsValuesIsOfTheEnumAndRefusesAnyOther) { holds("holds_an_enums_values_in_a_set"); }
TEST_F(TestPythonFace, WhatItWritesIsTheSameInEveryProcess) { holds("writes_the_same_in_every_process"); }
TEST_F(TestPythonFace, ARefusalIsAPythonExceptionAndChangesNothing) { holds("refuses_and_says_why"); }
TEST_F(TestPythonFace, ADocumentIsLoadedWholeOrNotAtAll) { holds("loads_a_document_whole_or_not_at_all"); }
TEST_F(TestPythonFace, AValueReadIsGivenAgainUntilSomethingIsWritten) { holds("gives_a_value_again_until_a_write"); }
TEST_F(TestPythonFace, ADocumentIsLoadedFromDicts) { holds("loads_a_document_from_dicts"); }
TEST_F(TestPythonFace, AStoreAndItsEntitiesAreCopiedAndPickled) {
  holds("copies_and_pickles");
  holds("crosses_processes \"" DD_SHOP "/shop.instances.json\"");
}
TEST_F(TestPythonFace, AFindingIsAnObjectWithTheLiveEntityItIsAbout) { holds("checks_when_asked"); }
TEST_F(TestPythonFace, AnEntityKeepsItsStoreAlive) { holds("an_entity_keeps_its_store"); }

TEST_F(TestPythonFace, TheShopsInstancesFindWhatDdCheckFinds) {
  const auto [out, status] = Shell::run(python(DD_SHOP_PYTHON) + "\"" DD_SHOP_SCENARIOS "\" findings_of \"" DD_SHOP "/shop.instances.json\"");
  EXPECT_EQ(status, 0);
  EXPECT_EQ(out, ddCheck(DD_SHOP "/shop.dd", DD_SHOP "/shop.instances.json"));
  std::ostringstream kept;  // what the tests outside C++ hold their own face to: the engine's findings, kept beside the shop
  kept << std::ifstream(DD_SHOP "/shop.findings.json", std::ios::binary).rdbuf();
  EXPECT_EQ(out, kept.str());
  EXPECT_NE(out.find("E-ORDER-NO-CUSTOMER"), std::string::npos);
}

TEST_F(TestPythonFace, TheMetadomainsInstancesFindWhatDdCheckFinds) {
  const std::string broken = DD_META_INSTANCES "/broken.dd",
                    document = support::Scratch::own()
                                   .write("python_face.broken.json", drift::dd::InstanceReader::document(broken, "driftdomain").dump())
                                   .generic_string();
  const auto [out, status] = Shell::run(python(DD_META_PYTHON) + "-c \"import sys, metadomain as m; s = m.Store(); s.load(open('" + document +
                                 "', 'rb').read()); s.check(); sys.stdout.buffer.write(s.findings_json().encode())\"");
  EXPECT_EQ(status, 0);
  EXPECT_EQ(out, ddCheck(DD_METADOMAIN, broken));
}

/// The module says which domain it was generated from: the one dd reads beside it (REQ-01792-1).
TEST_F(TestPythonFace, TheModuleSaysTheDomainItWasGeneratedFrom) {
  std::ostringstream written, err;
  ASSERT_EQ(drift::dd::Commands::run({"read", DD_SHOP "/shop.dd"}, written, err), 0) << err.str();
  const std::string document = support::Scratch::own().write("python_face.shop.json", written.str()).generic_string();
  const auto [out, status] = Shell::run(python(DD_SHOP_PYTHON) + "-c \"import json, sys, shop; sys.path.insert(0, '" DD_SOURCES "'); "
                                        "from driftdomain.fingerprint import DomainFingerprint as F; "
                                        "d = json.load(open('" + document + "', encoding='utf-8')); same = shop.__domain__ == F.of(d); "
                                        "d['domains'][0]['enums'][0]['values'].append('lost'); print(same and shop.__domain__ != F.of(d))\" 2>&1");
  EXPECT_EQ(status, 0) << out;
  EXPECT_EQ(out.substr(0, 4), "True") << out;
}

TEST_F(TestPythonFace, RoundAfterRoundTheProcessHoldsWhatItHeld) { holds("leaks_nothing 300"); }

#ifdef DD_ASAN_RUNTIME
TEST_F(TestPythonFace, UnderAddressSanitizerNoAccessIsBadAndNothingIsLeft) {
  // Python itself is no ASan program, nor a C++ one: ASan's runtime comes first, then C++'s, whose throw it finds when it
  // starts and Python does not load; Python's memory comes from malloc so each block is watched; what
  // the interpreter leaves at its exit is its own, so a leak is told by the bytes that grow
  holds("leaks_nothing 100", DD_SHOP_ASAN, "LD_PRELOAD=\"" DD_ASAN_RUNTIME "\" ASAN_OPTIONS=detect_leaks=0 PYTHONMALLOC=malloc ");
}
#endif
