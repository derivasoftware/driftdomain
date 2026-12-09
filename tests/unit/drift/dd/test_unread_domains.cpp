// The domains a run names and did not load, dd's own list with driftcore's UnreadRoots' rules (DS-1004).
#include <gtest/gtest.h>

#include <fstream>
#include <string>
#include <vector>

#include "LoadedDomain.hpp"
#include "drift/core/workspace/QualifiedNames.hpp"
#include "drift/dd/UnreadDomains.hpp"

using namespace drift::dd;
using Names = std::vector<std::string>;

/// A domain named and not loaded is noted once, the first named first; a loaded one never; an empty name, a name with
/// no prefix, is dd's own and never noted.
TEST(TestUnreadDomains, NotesEachDomainNamedAndNotLoadedOnceFirstNamedFirst) {
  LoadedDomain loaded;  // declares domain d
  UnreadDomains unread(loaded.model);
  EXPECT_TRUE(unread.refer("d"));
  EXPECT_FALSE(unread.refer("far"));
  EXPECT_FALSE(unread.refer("away"));
  EXPECT_FALSE(unread.refer("far"));
  EXPECT_TRUE(unread.refer(""));
  EXPECT_EQ(unread.names(), (Names{"far", "away"}));
  unread.clear();
  EXPECT_TRUE(unread.names().empty());
}

/// A domain an instance names is known to the model but not loaded: it declares no kind, so it is noted.
TEST(TestUnreadDomains, ADomainOnlyAnInstanceNamesIsNotLoaded) {
  LoadedDomain loaded(LoadedDomain::ir(), R"({"ir": "dd-ir/0", "instances": [
    {"kind": "elsewhere:thing", "name": "T1"}]})");
  EXPECT_EQ(loaded.unread.names(), (Names{"elsewhere"}));
  EXPECT_TRUE(loaded.findings->sorted().empty());  // no E-KIND-UNKNOWN: an external dependency
  UnreadDomains fresh(loaded.model);
  EXPECT_FALSE(fresh.refer("elsewhere"));
}

/// The engine reads a domain prefix with driftcore's QualifiedNames::split; the table it is held to is the one the
/// generated store's StoreBase::root and the generator's Model.root are held to (DS-1004).
TEST(TestUnreadDomains, ADomainPrefixIsDriftcoresSplitAsTheSharedTableGives) {
  std::ifstream in(std::string(DD_ENGINE_FIXTURES) + "/roots.json");
  const Json table = Json::parse(in);
  for (const auto& [name, root] : table.at("roots").items())
    EXPECT_EQ(drift::core::workspace::QualifiedNames::split(name).root, root.get<std::string>()) << name;
}
