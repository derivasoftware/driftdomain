#include <gtest/gtest.h>

#include "drift/dd/store/Instance.hpp"

using drift::dd::store::Instance;

TEST(TestInstance, ItsQualifiedNameIsItsDomainAndName) {
  Instance i;
  i.domain = "parcels";
  i.name = "REQ-1";
  EXPECT_EQ(i.qname(), "parcels:REQ-1");
  EXPECT_EQ(i.kind, -1);  // of no loaded kind until the store says
}
