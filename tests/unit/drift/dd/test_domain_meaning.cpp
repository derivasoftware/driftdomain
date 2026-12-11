// DomainMeaning (DS-1045): each change of the delta between two versions' DomainFacts, with its verdict.
#include <gtest/gtest.h>

#include <map>
#include <string>

#include "MeaningFixture.hpp"
#include "drift/dd/DomainMeaning.hpp"

using drift::dd::DomainChange;
using drift::dd::DomainMeaning;
using drift::dd::Verdict;

class TestDomainMeaning : public ::testing::Test {
 public:
  static std::map<std::string, DomainChange> byKey() {
    std::map<std::string, DomainChange> out;
    for (const DomainChange& c : MeaningFixture::changes()) out.emplace(c.key, c);
    return out;
  }
};

TEST_F(TestDomainMeaning, ReadsARemovedDeclarationAndASemanticFieldChangedAsBreaking) {
  const auto c = byKey();
  EXPECT_EQ(c.at("d:old").change, "removed");
  EXPECT_EQ(c.at("d:old").verdict, Verdict::Breaking);
  EXPECT_EQ(c.at("d:box.note").verdict, Verdict::Breaking);
  EXPECT_EQ(c.at("d:box.size").fields, (std::vector<std::string>{"type"}));
  EXPECT_EQ(c.at("d:box.size").verdict, Verdict::Breaking);
  EXPECT_EQ(c.at("d:box.holds").fields, (std::vector<std::string>{"max"}));
  EXPECT_EQ(c.at("d:box.holds").verdict, Verdict::Breaking);
  EXPECT_EQ(c.at("d:shade").verdict, Verdict::Breaking);
}

TEST_F(TestDomainMeaning, ReadsARequiredAttributeAddedAsBreaking) {
  const auto c = byKey();
  EXPECT_EQ(c.at("d:box.tag").change, "added");
  EXPECT_EQ(c.at("d:box.tag").verdict, Verdict::Breaking);
}

TEST_F(TestDomainMeaning, ReadsACheckAddedAsChecksWithItsCodeAndProseAloneAsCosmetic) {
  const auto c = byKey();
  EXPECT_EQ(c.at("d:check:W-PAINTED").verdict, Verdict::Checks);
  EXPECT_EQ(c.at("d:check:W-PAINTED").code, "W-PAINTED");
  EXPECT_EQ(c.at("d:check:W-COLOURED").fields, (std::vector<std::string>{"message"}));
  EXPECT_EQ(c.at("d:check:W-COLOURED").verdict, Verdict::Cosmetic);
  EXPECT_EQ(c.at("d:box").verdict, Verdict::Cosmetic);  // its meaning reworded
  EXPECT_EQ(c.count("d:check:W-HEAVY"), 0u);            // unchanged: no change
}

TEST_F(TestDomainMeaning, ReadsAnOptionalAttributeAddedAndACheckRemovedAsNeutral) {
  const Json before = MeaningFixture::read("before.json");
  Json after = before;
  after["domains"][0]["entities"][0]["attributes"].push_back({{"name", "label"}, {"type", "text"}, {"optional", true}});
  after["domains"][0]["checks"].erase(1);
  const auto b = drift::dd::DomainFacts::of(before, "");
  const auto a = drift::dd::DomainFacts::of(after, "");
  const auto changes = DomainMeaning::of(b, a, drift::core::delta::Print::diff(drift::core::delta::Print(b), drift::core::delta::Print(a)));
  ASSERT_EQ(changes.size(), 2u);
  EXPECT_EQ(changes[0].key, "d:box.label");
  EXPECT_EQ(changes[0].verdict, Verdict::Neutral);
  EXPECT_EQ(changes[1].key, "d:check:W-HEAVY");
  EXPECT_EQ(changes[1].verdict, Verdict::Neutral);
}

TEST_F(TestDomainMeaning, NamesEachVerdict) {
  EXPECT_STREQ(DomainMeaning::name(Verdict::Breaking), "breaking");
  EXPECT_STREQ(DomainMeaning::name(Verdict::Checks), "checks");
  EXPECT_STREQ(DomainMeaning::name(Verdict::Neutral), "neutral");
  EXPECT_STREQ(DomainMeaning::name(Verdict::Cosmetic), "cosmetic");
}

TEST_F(TestDomainMeaning, ReadsWhatTheLadderPairsAsMovedARenameBreakingAMemberLiftedToAnAncestorNeutral) {
  const auto changes = MeaningFixture::laddered("lift-before.json", "lift-after.json");
  ASSERT_EQ(changes.size(), 2u);
  EXPECT_EQ(changes[0].key, "d:box.bulk");
  EXPECT_EQ(changes[0].change, "moved");
  EXPECT_EQ(changes[0].from, "d:box.size");
  EXPECT_EQ(changes[0].verdict, Verdict::Breaking);  // renamed: an instance writing size is refused
  EXPECT_EQ(changes[1].key, "d:box.stamp");
  EXPECT_EQ(changes[1].from, "d:crate.stamp");
  EXPECT_FALSE(changes[1].rule.empty());
  EXPECT_EQ(changes[1].verdict, Verdict::Neutral);  // crate derives from box: every crate still has a stamp
}

TEST_F(TestDomainMeaning, ReadsARequiredHeldAttributeAddedAsBreakingAnInstanceNothingAboveWritesItForIsRefused) {
  const auto b = drift::dd::DomainFacts::of(MeaningFixture::read("held-before.json"), "");
  const auto a = drift::dd::DomainFacts::of(MeaningFixture::read("held-after.json"), "");
  const auto changes = DomainMeaning::of(b, a, drift::core::delta::Print::diff(drift::core::delta::Print(b), drift::core::delta::Print(a)));
  ASSERT_EQ(changes.size(), 1u);
  EXPECT_EQ(changes[0].key, "d:box.lang");
  EXPECT_EQ(changes[0].verdict, Verdict::Breaking);  // which instances, MeaningCount says (DS-1061)
}

TEST_F(TestDomainMeaning, ReadsEachMemberOfAMergeAsAMoveAndALiftedOneAsNeutral) {
  const auto changes = MeaningFixture::laddered("merge-before.json", "merge-after.json");
  ASSERT_EQ(changes.size(), 2u);
  for (const auto& c : changes) {
    EXPECT_EQ(c.key, "d:box.lang");
    EXPECT_EQ(c.change, "moved");
    EXPECT_EQ(c.rule, "lifted");
    EXPECT_EQ(c.verdict, Verdict::Neutral);
  }
  EXPECT_EQ(changes[0].from == "d:crate.lang" ? changes[1].from : changes[0].from, "d:sack.lang");
}

namespace {

/// Each change's verdict by key, for the hierarchy cases (DS-1067).
std::map<std::string, Verdict> verdicts(const std::string& before, const std::string& after) {
  std::map<std::string, Verdict> out;
  for (const auto& c : MeaningFixture::laddered(before, after)) out[c.key] = c.verdict;
  return out;
}

}  // namespace

TEST_F(TestDomainMeaning, ReadsATraitBecomeTheParentItsHoldersDeriveFromAsNeutral) {
  // Extract Superclass: the trait boxy becomes an abstract entity, and crate and sack, which had it, derive from it
  const auto v = verdicts("hier-before.json", "hier-extract.json");
  EXPECT_EQ(v.at("d:boxy"), Verdict::Neutral);
  EXPECT_EQ(v.at("d:crate"), Verdict::Neutral);
  EXPECT_EQ(v.at("d:sack"), Verdict::Neutral);
}

TEST_F(TestDomainMeaning, ReadsAKindThatIsNoLongerSomethingItWasAsBreaking) {
  EXPECT_EQ(verdicts("hier-before.json", "hier-lost.json").at("d:crate"), Verdict::Breaking);  // crate drops boxy
}

TEST_F(TestDomainMeaning, ReadsAKindThatGainsARequiredMemberThroughItsNewParentAsBreaking) {
  const auto v = verdicts("hier-before.json", "hier-required.json");  // boxy, now their parent, requires a tag
  EXPECT_EQ(v.at("d:crate"), Verdict::Breaking);
  EXPECT_EQ(v.at("d:sack"), Verdict::Breaking);
}

TEST_F(TestDomainMeaning, ReadsAConcreteEntityBecomeATraitAsBreakingAndWhatDerivedFromItAsNeutral) {
  const auto v = verdicts("hier-entity.json", "hier-trait.json");
  EXPECT_EQ(v.at("d:boxy"), Verdict::Breaking);  // its instances are refused
  EXPECT_EQ(v.at("d:crate"), Verdict::Neutral);   // it still is a boxy, by the trait
}

TEST_F(TestDomainMeaning, ReadsAKindWhoseParentWasRenamedAsNeutralThroughTheLaddersPair) {
  const auto v = verdicts("hier-renamed-before.json", "hier-renamed-after.json");  // base renamed frame
  EXPECT_EQ(v.at("d:crate"), Verdict::Neutral);
  EXPECT_EQ(v.at("d:frame"), Verdict::Breaking);  // the rename itself, as before
}


/// DS-1092: a ref's derived mark alone is how the facts know the relation, as the ordered mark is: neutral; with a
/// semantic field beside it, the change is as that field says.
TEST_F(TestDomainMeaning, ReadsARefsDerivedMarkAloneAsNeutral) {
  const auto v = verdicts("mark-before.json", "mark-derived.json");
  EXPECT_EQ(v.at("d:msg.calls"), Verdict::Neutral);
  EXPECT_EQ(v.at("d:msg.to"), Verdict::Breaking);  // marked derived and retargeted
}
