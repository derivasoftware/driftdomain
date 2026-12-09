// The codes a domain can report as driftcore's catalogue, and the findings made by it (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/LoadError.hpp"

using namespace drift::dd;

TEST(TestCodes, NamesAnUnnamedRulesCodeByItsSeverityOwnerAndName) {
  RuleDecl rule;
  rule.name = "frozen";
  rule.owner = "req";
  rule.severity = "warning";
  EXPECT_EQ(Codes::ofRule(rule), "W-REQ-FROZEN");
  rule.code = "E-OWN";
  EXPECT_EQ(Codes::ofRule(rule), "E-OWN");
}

TEST(TestCodes, HoldsTheCoreCodesAndEachCheckOverItsSeverities) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "checks": [{"code": "C-GAP", "severity": "coverage", "message": "m", "for": []}])"));
  const Codes& codes = *loaded.codes;
  EXPECT_EQ(codes.catalogue().rowOf(codes.of("N-REF-OPEN")).code, "N-REF-OPEN");
  const auto& gap = codes.catalogue().rowOf(codes.of("C-GAP"));
  EXPECT_EQ(codes.catalogue().severityOf(gap.severity).name, "coverage");
  EXPECT_FALSE(codes.catalogue().severityOf(gap.severity).fails);
  EXPECT_TRUE(codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("E-ATTR-TYPE")).severity).fails);
  EXPECT_EQ(Codes::core().size(), 21u);  // with E-REF-UNPINNED and W-REVISION-DRIFT (DS-961), the rule language's (DS-960), W-ATTR-REOPENED (DS-955)
  EXPECT_FALSE(codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("W-REVISION-DRIFT")).severity).fails);
  EXPECT_TRUE(codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("E-REF-UNPINNED")).severity).fails);
}

TEST(TestCodes, TakesASeverityTheDomainDeclaresAsItsRowNotFromItsName) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "severities": [{"name": "error", "fails": false, "kept_apart": false, "editor": "warning"},
      {"name": "coverage", "fails": false, "kept_apart": true, "editor": "information"}],
    "checks": [{"code": "C-GAP", "severity": "coverage", "message": "m", "for": []}])"));
  const Codes& codes = *loaded.codes;
  const auto& error = codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("E-ATTR-TYPE")).severity);
  EXPECT_FALSE(error.fails);  // declared without fails (DS-963)
  EXPECT_EQ(error.editor, "warning");
  EXPECT_TRUE(codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("C-GAP")).severity).keptApart);
  EXPECT_TRUE(codes.catalogue().severityOf(codes.catalogue().rowOf(codes.of("W-REVISION-DRIFT")).severity).editor == "warning");
}

TEST(TestCodes, RefusesASeverityDeclaredTwiceDifferently) {
  EXPECT_THROW(LoadedDomain(LoadedDomain::ir(R"(, "severities": [{"name": "error", "fails": true}, {"name": "error", "fails": false}])")),
               LoadError);
  EXPECT_THROW(LoadedDomain(LoadedDomain::ir(R"(, "severities": [{"name": "error", "fails": "yes"}])")), LoadError);
}

TEST(TestCodes, RefusesOneCodePrintedWithTwoSeverities) {
  EXPECT_THROW(LoadedDomain(LoadedDomain::ir(R"(, "renames": [{"core": "E-ATTR-TYPE", "code": "N-REF-OPEN", "severity": "error"}])")), LoadError);
}

TEST(TestCodes, RefusesACodeItDoesNotHold) {
  LoadedDomain loaded;
  EXPECT_THROW(loaded.codes->of("X-NONE"), std::logic_error);
}

TEST(TestFindings, PrintsACoreCodeAsTheInstancesDomainRenamesIt) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "renames": [{"core": "E-ATTR-TYPE", "code": "W-FIELD", "severity": "warning"}])"),
                      R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"status": 1}}]})");
  const std::string written = loaded.findings->written(loaded.findings->sorted());
  EXPECT_NE(written.find(R"("code": "W-FIELD",
      "severity": "warning")"),
            std::string::npos);
}

TEST(TestFindings, PlacesAFindingWhereAnotherInstanceIsWrittenWhenItIs) {
  LoadedDomain loaded;
  loaded.findings->clear();
  const Instance& r1 = loaded.workspace.instance(loaded.id("R1"));
  Instance elsewhere = r1;
  elsewhere.location.line = 99;
  const Instance nowhere;
  loaded.findings->emitAt("E-TRANSITION", r1, elsewhere, "m");
  loaded.findings->emitAt("E-TRANSITION", r1, nowhere, "n");
  const std::vector<Reported> sorted = loaded.findings->sorted();
  ASSERT_EQ(sorted.size(), 2u);
  EXPECT_EQ(sorted[1].finding.location.line, 99);  // where the other is
  EXPECT_EQ(sorted[1].finding.subject, sorted[0].finding.subject);  // about r1 both
  EXPECT_EQ(sorted[0].finding.location.line, r1.location.line);  // the other is nowhere: where r1 is
}

TEST(TestFindings, PlacesAFindingWhereAPartOfTheInstanceIsWritten) {
  LoadedDomain loaded;
  loaded.findings->clear();
  const Instance& r1 = loaded.workspace.instance(loaded.id("R1"));
  drift::core::finding::Location part;
  part.file = "rules.ds";
  part.line = 7;
  loaded.findings->emitAt("E-TRANSITION", r1, part, "m");  // a clause line's part (DS-1019)
  const std::vector<Reported> sorted = loaded.findings->sorted();
  ASSERT_EQ(sorted.size(), 1u);
  EXPECT_TRUE(sorted[0].located);
  EXPECT_EQ(sorted[0].finding.location.file, "rules.ds");
  EXPECT_EQ(sorted[0].finding.location.line, 7);
}

TEST(TestFindings, WritesAKeptApartSeverityUnderCoverageAndSaysWhetherAnyFails) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "severities": [{"name": "coverage", "kept_apart": true}],
    "checks": [{"code": "C-GAP", "severity": "coverage", "message": "m", "for": []}])"));
  loaded.findings->clear();
  const Instance& r1 = loaded.workspace.instance(loaded.id("R1"));
  loaded.findings->emitFree("C-GAP", "open");
  EXPECT_FALSE(loaded.findings->fails(loaded.findings->sorted()));
  const std::string apart = loaded.findings->written(loaded.findings->sorted());
  EXPECT_NE(apart.find(R"("findings": [],
  "coverage": [)"), std::string::npos);
  loaded.findings->emit("E-TRANSITION", r1, "m");
  EXPECT_TRUE(loaded.findings->fails(loaded.findings->sorted()));  // an error, no row declared: fails by its name
}

TEST(TestFindings, SortsThoseWithNoPlaceFirstAndWritesEachOnce) {
  LoadedDomain loaded;
  loaded.findings->clear();
  const Instance& r1 = loaded.workspace.instance(loaded.id("R1"));
  loaded.findings->emit("E-TRANSITION", r1, "m");
  loaded.findings->emit("E-TRANSITION", r1, "m");
  loaded.findings->emitFree("N-REF-OPEN", "free");
  const std::vector<Reported> sorted = loaded.findings->sorted();
  ASSERT_EQ(sorted.size(), 2u);
  EXPECT_FALSE(sorted[0].located);
  EXPECT_EQ(loaded.findings->written(sorted),
            "{\n  \"findings\": [\n    {\n      \"code\": \"N-REF-OPEN\",\n      \"severity\": \"note\",\n      \"subject\": \"\",\n"
            "      \"message\": \"free\"\n    },\n    {\n      \"code\": \"E-TRANSITION\",\n      \"severity\": \"error\",\n"
            "      \"subject\": \"d:R1\",\n      \"message\": \"m\",\n      \"location\": {\n        \"file\": \"x/y/r1.dd\",\n"
            "        \"line\": 3\n      }\n    }\n  ]\n}\n");
}
