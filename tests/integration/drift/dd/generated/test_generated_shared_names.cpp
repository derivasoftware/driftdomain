// A spec named as its top package (DS-957, DS-894): two instances of two kinds share a name, and the spec's ref takes
// the one of the kind it names, whichever is written first. dd check over each folder and the store generated from the
// sketch domain over its instance document, byte for byte.
#include <gtest/gtest.h>

#include <filesystem>
#include <sstream>
#include <string>

#include "dd_store.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestGeneratedSharedNames : public ::testing::TestWithParam<std::string> {
 public:
  /// dd check over the folder, and the generated store's document over the document the instance reader makes of it.
  static std::pair<std::string, std::string> both(const std::string& folder) {
    const fs::path at = fs::path(DD_PATHS_FIXTURES) / folder;
    std::ostringstream engine, err;
    support::EngineCheck::run({DD_SKETCH_DOMAIN, at.string()}, engine, err);
    EXPECT_TRUE(err.str().empty()) << err.str();
    dd_generated::Store store;
    store.load(drift::dd::store::Ojson::parse(drift::dd::InstanceReader::document(at.string(), "driftspec").dump()));
    store.check();
    return {engine.str(), store.document()};
  }
};

/// A ref takes, of the instances its name names, the one of a kind it takes (REQ-01327-1): the spec's top is the
/// package, not the spec itself, in either order of writing.
TEST_P(TestGeneratedSharedNames, ARefTakesTheInstanceOfItsKindAmongThoseThatShareItsName) {
  const auto [engine, generated] = both(GetParam());
  EXPECT_EQ(generated, engine);
  EXPECT_EQ(engine, "{\n  \"findings\": []\n}\n");
}

INSTANTIATE_TEST_SUITE_P(EitherOrder, TestGeneratedSharedNames, ::testing::Values("spec-first", "package-first"),
                         [](const auto& info) { return info.param == "spec-first" ? std::string("SpecFirst") : std::string("PackageFirst"); });
