// The domains a run names and did not load, dd's own list with driftcore's UnreadRoots' rules (DS-1004).
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "LoadedDomain.hpp"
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
