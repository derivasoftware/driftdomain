// MeaningJson (DS-1045): what dd meaning writes.
#include <gtest/gtest.h>

#include "drift/dd/MeaningJson.hpp"

using drift::dd::DomainChange;
using drift::dd::InstanceHit;
using drift::dd::Json;
using drift::dd::MeaningJson;
using drift::dd::NewFinding;
using drift::dd::Verdict;

class TestMeaningJson : public ::testing::Test {};

TEST_F(TestMeaningJson, WritesTheChangesTheHitsTheFindingsAndTheirCounts) {
  const DomainChange check{"d:check:W-X", "check", "added", {}, Verdict::Checks, "W-X"};
  const DomainChange note{"d:box.note", "attribute", "removed", {}, Verdict::Breaking, ""};
  const std::vector<InstanceHit> hits = {{"d:A", "attribute removed: note", "d:box.note"}, {"d:B", "attribute removed: note", "d:box.note"}};
  const std::vector<InstanceHit> reached = {{"d:W", "value accepted: weight", "d:box.weight"}};
  const std::vector<NewFinding> found = {{"E-ATTR-UNKNOWN", "d:A", "A writes note", "schema", "d:box.note"},
                                         {"W-X", "d:C", "C", "check", "d:check:W-X"},
                                         {"W-Y", "d:D", "D", "", ""},
                                         {"W-Z", "d:W", "W", "schema", "d:box.weight", true}};
  const Json out = MeaningJson::of({check, note}, hits, reached, found, {hits[1]});
  EXPECT_EQ(out["matching"], "ladder");
  EXPECT_EQ(out["changes"][0]["code"], "W-X");
  EXPECT_FALSE(out["changes"][1].contains("code"));
  EXPECT_EQ(out["verdicts"], Json::parse(R"({"breaking": 1, "checks": 1, "neutral": 0, "cosmetic": 0})"));
  EXPECT_EQ(out["predicted"][1]["instance"], "d:B");
  EXPECT_EQ(out["reached"][0]["key"], "d:box.weight");
  EXPECT_EQ(out["unattributed"].size(), 1u);
  EXPECT_EQ(out["observed"][3]["cause"], "schema");
  EXPECT_TRUE(out["observed"][3]["fallback"].get<bool>());  // each entry says whether it was, to measure by (DS-1065)
  EXPECT_FALSE(out["observed"][0]["fallback"].get<bool>());
  EXPECT_EQ(out["unobserved"][0]["instance"], "d:B");
  EXPECT_EQ(out["counts"], Json::parse(R"({"instances_predicted": 2, "instances_observed": 4, "reached": 1, "observed": 4,
                                          "by_schema": 2, "by_fallback": 1, "by_check": 1, "unattributed": 1,
                                          "unobserved": 1})"));
}
