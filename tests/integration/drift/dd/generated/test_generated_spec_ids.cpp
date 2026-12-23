// Ids of another spec, their domain always first (DS-957, the Owner's decision): spec:alpha:REQ-00009-3 is alpha's
// requirement, held to its kind's pattern and revision as one of this spec; a bare alpha:REQ-00009-3 is of the domain
// alpha, whatever is loaded. dd check over the .dd folder and the store generated from the revisions domain over its
// instance document, byte for byte.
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

class TestGeneratedSpecIds : public ::testing::Test {
 public:
  /// dd check over the folder, its exit code, and the generated store's document over the reader's document of it.
  static std::pair<std::string, std::string> both() {
    const fs::path folder = fs::path(DD_PATHS_FIXTURES) / "specs";
    std::ostringstream engine, err;
    EXPECT_EQ(support::EngineCheck::run({DD_REVISIONS_IR, folder.string()}, engine, err), 1) << err.str();
    dd_generated::Store store;
    store.load(drift::dd::store::Ojson::parse(drift::dd::InstanceReader::document(folder.string(), "spec").dump()));
    store.check();
    return {engine.str(), store.document()};
  }
};

/// Another spec's requirement is pinned, drifts and is unpinned as one of this spec is, and a bare spec-qualified name
/// is of a domain (REQ-01328-1): no E-NAME-PATTERN, the older revision a W-REVISION-DRIFT naming the loaded one, the one
/// with none an E-REF-UNPINNED, and alpha listed as not read.
TEST_F(TestGeneratedSpecIds, AnotherSpecsIdWrittenWithItsDomainFirstIsPinnedAsOneOfThisSpec) {
  const auto [engine, generated] = both();
  EXPECT_EQ(generated, engine);
  const auto parsed = drift::dd::store::Ojson::parse(engine);
  std::vector<std::string> said;
  for (const auto& f : parsed["findings"]) said.push_back(f["code"].get<std::string>() + " " + f["subject"].get<std::string>());
  EXPECT_EQ(said, (std::vector<std::string>{"N-REFINED spec:alpha:REQ-00009-3", "N-REFINED spec:alpha:REQ-00009-3",
                                            "W-REVISION-DRIFT spec:beta:REQ-00001-1", "E-REF-UNPINNED spec:beta:REQ-00002-1"}))
      << engine;
  EXPECT_EQ(parsed["not_read"], drift::dd::store::Ojson::array({"alpha"}));
}
