// The five modules of the driftspec domain, generated at build time as ds's Metamodel tables (DS-1026), compiled and
// linked into this one program against a double of ds's Metamodel (tests/support/dstables): each module defines its
// own append and only artefacts defines artefact(), so they link once; together they declare every kind of ds once.
#include <gtest/gtest.h>

#include <map>
#include <vector>

#include "drift/ds/model/Metamodel.hpp"

using drift::ds::model::Kind;
using drift::ds::model::KindSpec;
using drift::ds::model::Metamodel;

std::vector<KindSpec> Metamodel::build() {
  std::vector<KindSpec> k;
  appendArtefacts(k);
  appendStructure(k);
  appendBehaviour(k);
  appendLogic(k);
  appendViews(k);
  return k;
}

/// All five modules in one program (REQ-01329-1): every kind of ds declared once, and an artefact kind's fields
/// opening with the artefact()'s artefacts defines.
TEST(TestDsModulesLink, TheFiveModulesLinkTogetherAndDeclareEveryKindOnce) {
  const std::vector<KindSpec> kinds = Metamodel::build();
  std::map<Kind, int> seen;
  for (const KindSpec& spec : kinds) ++seen[spec.kind];
  EXPECT_EQ(kinds.size(), static_cast<std::size_t>(Kind::Deployment) + 1);  // the deployment last, ds's DS-950
  for (const auto& [kind, times] : seen) EXPECT_EQ(times, 1) << static_cast<int>(kind);
  for (const KindSpec& spec : kinds)
    if (spec.kind == Kind::Requirement) {
      ASSERT_FALSE(spec.fields.empty());
      EXPECT_EQ(spec.fields.front().name, "title");
    }
}
