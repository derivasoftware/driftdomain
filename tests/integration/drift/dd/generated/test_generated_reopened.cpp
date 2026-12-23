// An instance written more than once, read as one (DS-955): its refs gather, a module reopened in two languages says so
// as ds says it and one reopened in the same language says nothing, an enum written twice differently is W-ATTR-REOPENED
// with both places; dd check and the store generated from domains/driftspec, byte for byte.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "dd_store.hpp"
#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestGeneratedReopened : public ::testing::Test {
 public:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  /// dd check over the case, and the generated store's document over it.
  static std::pair<std::string, std::string> both() {
    const fs::path document = fs::path(DD_REOPENED_FIXTURE) / "instances.json";
    std::ostringstream engine, err;
    support::EngineCheck::run({(fs::path(DD_DOMAINS) / "driftspec").string(), document.string()}, engine, err);
    EXPECT_TRUE(err.str().empty()) << err.str();
    dd_generated::Store store;
    store.load(drift::dd::store::Ojson::parse(text(document)));
    store.check();
    return {engine.str(), store.document()};
  }

  /// The findings of a code, each as "subject: message".
  static std::vector<std::string> said(const std::string& document, const std::string& code) {
    std::vector<std::string> out;
    const auto parsed = drift::dd::store::Ojson::parse(document);
    for (const auto& f : parsed["findings"])
      if (f["code"] == code) out.push_back(f["subject"].get<std::string>() + ": " + f["message"].get<std::string>());
    return out;
  }
};

TEST_F(TestGeneratedReopened, AnInstanceWrittenTwiceIsOneWhoseRefsGatherWhatEachWritingWrites) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  // about takes one target; each writing names one, the instance both, once each: neither writing alone breaks it
  EXPECT_EQ(said(engine, "E-MULTIPLICITY"), (std::vector<std::string>{"driftspec:REQ-00001-1: REQ-00001-1.about has 2 targets, outside [0..1]"}));
}

TEST_F(TestGeneratedReopened, ATextWrittenTwiceJoinsAsDsJoinsAReopenedModulesFields) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  // ds's words for a module reopened in two languages (ds check, W-LANGUAGE-UNKNOWN); none for the same language twice
  EXPECT_EQ(said(engine, "W-LANGUAGE-UNKNOWN"),
            (std::vector<std::string>{"driftspec:shop@store: shop@store says two languages (cpp, python): one box, one language"}));
}

TEST_F(TestGeneratedReopened, AnEnumWrittenTwiceDifferentlyKeepsTheFirstAndSaysBothPlaces) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  EXPECT_EQ(said(engine, "W-ATTR-REOPENED"),
            (std::vector<std::string>{"driftspec:REQ-00001-1: REQ-00001-1 writes status as draft (shop.ds:18) and as approved (shop.ds:22)"}));
  EXPECT_EQ(said(engine, "W-REQ-NO-VERIFICATION"), std::vector<std::string>{});  // draft kept: not yet approved
}
