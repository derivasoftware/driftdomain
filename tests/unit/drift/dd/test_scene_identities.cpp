// SceneIdentities (DS-1076): a domain draws no behaviour, so no identity names one.
#include <gtest/gtest.h>

#include "drift/dd/SceneIdentities.hpp"

TEST(TestSceneIdentities, NamesNoBehaviourInAnyIdentity) {
  const drift::dd::SceneIdentities identities;
  EXPECT_EQ(identities.subject("zoo:m.cat::walk/fast"), "");
  EXPECT_EQ(identities.scenario("zoo:m.cat::walk/fast"), "");
}
