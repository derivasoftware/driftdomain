// MeaningCount (DS-1045): the instances a domain's change breaks, predicted and observed, and each new finding put
// down to one change.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "MeaningFixture.hpp"
#include "drift/dd/MeaningCount.hpp"

using drift::dd::Engine;
using drift::dd::InstanceHit;
using drift::dd::MeaningCount;
using drift::dd::NewFinding;

class TestMeaningCount : public ::testing::Test {
 protected:
  void SetUp() override {
    MeaningFixture::load(before_, "before.json");
    MeaningFixture::load(after_, "after.json");
    changes_ = MeaningFixture::changes();
  }
  static std::set<std::pair<std::string, std::string>> pairs(const std::vector<InstanceHit>& hits) {
    std::set<std::pair<std::string, std::string>> out;
    for (const InstanceHit& h : hits) out.emplace(h.instance + " " + h.why, h.key);
    return out;
  }
  Engine before_;
  Engine after_;
  std::vector<drift::dd::DomainChange> changes_;
};

TEST_F(TestMeaningCount, PredictsEachInstanceTheChangeRefusesWithTheChangeItComesFrom) {
  EXPECT_EQ(pairs(MeaningCount::predicted(before_, after_, changes_)),
            (std::set<std::pair<std::string, std::string>>{
                {"d:A attribute removed: note", "d:box.note"}, {"d:A value refused: size", "d:box.size"},
                {"d:A attribute required: tag", "d:box.tag"},  {"d:A ref bounds: holds", "d:box.holds"},
                {"d:B value refused: colour", "d:shade"},      {"d:B attribute required: tag", "d:box.tag"},
                {"d:C attribute required: tag", "d:box.tag"},  {"d:W attribute required: tag", "d:box.tag"},
                {"d:O kind removed: d:old", "d:old"}}));
}

TEST_F(TestMeaningCount, ReachesAValueTheLaterVersionAcceptsAndTheEarlierRefused) {
  EXPECT_EQ(pairs(MeaningCount::reached(before_, after_, changes_)),
            (std::set<std::pair<std::string, std::string>>{{"d:W value accepted: weight", "d:box.weight"}}));
}

TEST_F(TestMeaningCount, ObservesTheFindingsTheLaterVersionReportsMoreOfByCodeAndSubject) {
  const std::vector<NewFinding> found = MeaningCount::observed(before_.run(), after_.run());
  std::set<std::string> said;
  for (const NewFinding& f : found) said.insert(f.subject + " " + f.code);
  EXPECT_EQ(said.count("d:C W-COLOURED"), 0u);  // reworded only: no finding more
  EXPECT_EQ(said.count("d:C W-PAINTED"), 1u);
  EXPECT_EQ(said.count("d:W W-HEAVY"), 1u);
  EXPECT_EQ(said.count("d:A E-MULTIPLICITY"), 1u);
  EXPECT_EQ(found.size(), 12u);
}

TEST_F(TestMeaningCount, PutsEachNewFindingDownToTheChangeItsCodeSays) {
  const auto hits = MeaningCount::predicted(before_, after_, changes_);
  std::vector<NewFinding> found = MeaningCount::observed(before_.run(), after_.run());
  MeaningCount::attribute(found, hits, MeaningCount::reached(before_, after_, changes_), changes_);
  std::set<std::string> put;
  for (const NewFinding& f : found) put.insert(f.subject + " " + f.code + " " + f.cause + " " + f.key);
  EXPECT_EQ(put.count("d:A E-MULTIPLICITY schema d:box.holds"), 1u);
  EXPECT_EQ(put.count("d:A E-ATTR-TYPE schema d:box.size"), 1u);
  EXPECT_EQ(put.count("d:B E-ATTR-TYPE schema d:shade"), 1u);
  EXPECT_EQ(put.count("d:C W-PAINTED check d:check:W-PAINTED"), 1u);
  EXPECT_EQ(put.count("d:W W-HEAVY schema d:box.weight"), 1u);  // a check reading a value judged anew
  for (const NewFinding& f : found) EXPECT_FALSE(f.cause.empty()) << f.subject << " " << f.code;
  for (const NewFinding& f : found) EXPECT_FALSE(f.fallback) << f.subject << " " << f.code;  // each by its code (DS-1065)
  EXPECT_TRUE(MeaningCount::unobserved(hits, found).empty());
}

TEST_F(TestMeaningCount, ListsAPredictionNoNewFindingShows) {
  const std::vector<InstanceHit> hits = {{"d:Z", "attribute removed: note", "d:box.note"}};
  EXPECT_EQ(MeaningCount::unobserved(hits, {}).size(), 1u);
  EXPECT_TRUE(MeaningCount::unobserved(hits, {{"E-ATTR-UNKNOWN", "d:Z", "m", "", ""}}).empty());
}

TEST_F(TestMeaningCount, FindsAMovedChangeByTheKeyItCameFrom) {
  Engine before;
  Engine after;
  MeaningFixture::load(before, "lift-before.json", "lift-instances.json");
  MeaningFixture::load(after, "lift-after.json", "lift-instances.json");
  EXPECT_EQ(pairs(MeaningCount::predicted(before, after, MeaningFixture::laddered("lift-before.json", "lift-after.json"))),
            (std::set<std::pair<std::string, std::string>>{{"d:K attribute removed: size", "d:box.bulk"}}));
}

TEST_F(TestMeaningCount, PredictsARequiredHeldAttributeMissingWhereNothingAboveWritesIt) {
  Engine before;
  Engine after;
  MeaningFixture::load(before, "held-before.json", "held-instances.json");
  MeaningFixture::load(after, "held-after.json", "held-instances.json");
  const auto changes = MeaningFixture::laddered("held-before.json", "held-after.json");
  const std::vector<drift::dd::Reported> was = before.run();
  const std::vector<drift::dd::Reported> is = after.run();  // its held values settled
  const auto hits = MeaningCount::predicted(before, after, changes);
  EXPECT_EQ(pairs(hits), (std::set<std::pair<std::string, std::string>>{{"d:R attribute required: lang", "d:box.lang"}}));
  std::vector<NewFinding> found = MeaningCount::observed(was, is);
  MeaningCount::attribute(found, hits, MeaningCount::reached(before, after, changes), changes);
  ASSERT_EQ(found.size(), 1u);  // R lacks lang; Q holds P's (DS-1061)
  EXPECT_EQ(found[0].subject, "d:R");
  EXPECT_EQ(found[0].key, "d:box.lang");
  EXPECT_TRUE(MeaningCount::unobserved(hits, found).empty());
}

/// DS-1065: a code no free check reports is said by a value the later version accepts or reads otherwise, the cause
/// of what a check or a rule then says of it; a free check's code is said only by its own hits, else the fallback.
TEST_F(TestMeaningCount, PutsACheckOrARuleCodeDownToTheValueItReadsAnewNotToTheFallback) {
  const std::vector<InstanceHit> reached = {{"d:R", "read as clause: claim", "d:rule.claim"},
                                            {"d:V", "value accepted: depth", "d:diagram.depth"}};
  std::vector<NewFinding> found = {{"E-RULE-UNKNOWN", "d:R", "r", "", ""},
                                   {"W-DIAGRAM-DEPTH", "d:V", "v", "", ""},
                                   {"E-ATTR-TYPE", "d:V", "t", "", ""}};
  MeaningCount::attribute(found, {}, reached, {});
  EXPECT_EQ(found[0].key, "d:rule.claim");
  EXPECT_FALSE(found[0].fallback);
  EXPECT_FALSE(found[1].fallback);
  EXPECT_EQ(found[2].cause, "schema");
  EXPECT_TRUE(found[2].fallback);  // a value refused is what E-ATTR-TYPE says, not one accepted
}

/// DS-1080: a code no free check reports is said by an attribute or a ref the later version no longer declares, which
/// a domain check over undeclared fields then reports; among a subject's hits it takes that one over an earlier one.
TEST_F(TestMeaningCount, PutsADomainChecksCodeDownToTheAttributeRemovedNotToTheFallback) {
  const std::vector<InstanceHit> hits = {{"d:M", "attribute required: tag", "d:method.tag"},
                                         {"d:M", "attribute removed: label", "d:method.label"},
                                         {"d:N", "ref removed: owner", "d:method.owner"}};
  std::vector<NewFinding> found = {{"W-FIELD-UNKNOWN", "d:M", "m", "", ""},
                                   {"W-FIELD-UNKNOWN", "d:N", "n", "", ""},
                                   {"E-ATTR-MISSING", "d:N", "x", "", ""}};
  MeaningCount::attribute(found, hits, {}, {});
  EXPECT_EQ(found[0].key, "d:method.label");
  EXPECT_FALSE(found[0].fallback);
  EXPECT_EQ(found[1].key, "d:method.owner");
  EXPECT_FALSE(found[1].fallback);
  EXPECT_TRUE(found[2].fallback);  // a ref removed is not what E-ATTR-MISSING says
}
