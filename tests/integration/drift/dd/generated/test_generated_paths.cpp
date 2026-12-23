// Instances named by their paths, as ds names entities (DS-957): two classes named Location in two modules are two
// instances, and a ref names a path bare, in its own domain, or with its domain. dd check over the .dd folder and the
// store generated from domains/driftspec over its instance document, byte for byte.
#include <gtest/gtest.h>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "dd_store.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestGeneratedPaths : public ::testing::Test {
 public:
  /// dd check over the folder, and the generated store's document over the document the instance reader makes of it.
  static std::pair<std::string, std::string> both() {
    const fs::path folder = fs::path(DD_PATHS_FIXTURES) / "driftspec";
    std::ostringstream engine, err;
    support::EngineCheck::run({(fs::path(DD_DOMAINS) / "driftspec").string(), folder.string()}, engine, err);
    EXPECT_TRUE(err.str().empty()) << err.str();
    dd_generated::Store store;
    store.load(drift::dd::store::Ojson::parse(drift::dd::InstanceReader::document(folder.string(), "driftspec").dump()));
    store.check();
    return {engine.str(), store.document()};
  }

  /// Each finding as "code subject".
  static std::vector<std::string> said(const std::string& document) {
    std::vector<std::string> out;
    const auto parsed = drift::dd::store::Ojson::parse(document);  // kept: the loop reads into it
    for (const auto& f : parsed["findings"])
      out.push_back(f["code"].get<std::string>() + " " + f["subject"].get<std::string>());
    return out;
  }
};

/// A ref to a path finds the instance of that path (REQ-01327-1): the cycle runs through shop@stock::Location, which
/// Order names with its domain, and not through shop@store::Location, which Order names bare; nothing is open. The cycle
/// is one finding, its path as ds writes it (DS-1027).
TEST_F(TestGeneratedPaths, TwoInstancesOfOneNameInTwoModulesAreTwoAndARefFindsTheOneItsPathNames) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  EXPECT_EQ(said(engine), (std::vector<std::string>{"E-INHERITANCE-CYCLE driftspec:shop@stock::Location"})) << engine;
  EXPECT_NE(engine.find("a cycle: shop@stock::Location derives from shop@store::Order derives from shop@stock::Location"),
            std::string::npos)
      << engine;
}
