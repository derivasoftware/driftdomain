// An instance written more than once, read as one (DS-955): its refs gather, a zone reopened with another climate
// has both and one reopened with the same has one, an enum written twice differently is W-ATTR-REOPENED with both places;
// the engine and the store generated from the warehouse's domain, byte for byte.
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

  /// The engine over the case, and the generated store's document over it.
  static std::pair<std::string, std::string> both() {
    const fs::path document = fs::path(DD_WAREHOUSE) / "reopened.instances.json";
    std::ostringstream engine, err;
    support::EngineCheck::run({(fs::path(DD_WAREHOUSE) / "domain").string(), document.string()}, engine, err);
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
  EXPECT_EQ(said(engine, "E-MULTIPLICITY"), (std::vector<std::string>{"warehouse:c1: c1.about has 2 targets, outside [0..1]"}));
}

TEST_F(TestGeneratedReopened, ATextWrittenTwiceDifferentlyJoins) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  // none for the zone written twice with one climate
  EXPECT_EQ(said(engine, "W-CLIMATES"), (std::vector<std::string>{"warehouse:north: north has two climates (cold, dry): one place, one climate"}));
}

TEST_F(TestGeneratedReopened, AnEnumWrittenTwiceDifferentlyKeepsTheFirstAndSaysBothPlaces) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  EXPECT_EQ(said(engine, "W-ATTR-REOPENED"),
            (std::vector<std::string>{"warehouse:c1: c1 writes state as draft (yard.dd:13) and as checked (yard.dd:15)"}));
  EXPECT_EQ(said(engine, "W-NOTE-MISSING"), std::vector<std::string>{});  // draft kept: not yet checked
}
