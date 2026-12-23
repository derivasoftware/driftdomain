#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DomainReader.hpp"
#include "drift/dd/Names.hpp"

using drift::dd::DomainReader;
using drift::dd::Json;
using drift::dd::Names;

/// A domain uses the domains its qualified names name; the provisional lists are written only when declared; an order is
/// kept for the document; it has words, and neither notation nor palette (DS-1353).
TEST(TestDomainReader, ReadsADomainsItemsInTheOrderWritten) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd",
                     "domain d {\n  module m {\n    entity e {\n      ref to -> other:x [1]\n    }\n  }\n  entity f {\n  }\n  words {\n "
                     "   f: \"eff\"\n  }\n"
                     "  order { m.e }\n  diagnostic W-X : warning \"means\"\n}\n"}});
  const Names names(trees);
  drift::dd::DiagnosticLogic logic(trees, names);
  DomainReader reader(names, logic);
  const Json domain = reader.domain(trees[0], ParsedDd::first(trees[0].root(), "domain"));
  EXPECT_EQ(domain["uses"].dump(), R"(["other"])");
  EXPECT_EQ(domain["entities"][0]["name"], "m.e");
  EXPECT_EQ(domain["entities"][0]["module"].dump(), R"(["m"])");
  EXPECT_EQ(domain["words"].dump(), R"({"f":"eff"})");
  EXPECT_FALSE(domain.contains("notation") || domain.contains("palette"));
  EXPECT_FALSE(domain.contains("relations"));
  EXPECT_EQ(domain["codes"].dump(), R"([{"code":"W-X","severity":"warning","meaning":"means"}])");
  ASSERT_EQ(reader.orders().at("d").size(), 1u);
  EXPECT_EQ(reader.orders().at("d")[0].first, "m.e");
}

/// A code's note, written after its fix, is read beside its meaning and fix (DS-1183); a code without one has none.
TEST(TestDomainReader, ReadsACodesNoteAfterItsFix) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees(
      {{"a.dd", "domain d {\n  diagnostic W-X : warning \"means\" fix \"do\" note \"of the code (DS-1)\"\n  diagnostic E-Y : error \"is\"\n}\n"}});
  const Names names(trees);
  drift::dd::DiagnosticLogic logic(trees, names);
  DomainReader reader(names, logic);
  const Json domain = reader.domain(trees[0], ParsedDd::first(trees[0].root(), "domain"));
  EXPECT_EQ(domain["codes"].dump(),
            R"j([{"code":"W-X","severity":"warning","meaning":"means","fix":"do","note":"of the code (DS-1)"},{"code":"E-Y","severity":"error","meaning":"is"}])j");
}

/// A layer's relation with no base is about.
TEST(TestDomainReader, ReadsALayer) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd", "layer l uses a, b {\n  relation r {\n    from a:x many\n    to b:y\n  }\n}\n"}});
  const Names names(trees);
  drift::dd::DiagnosticLogic logic(trees, names);
  const DomainReader reader(names, logic);
  EXPECT_EQ(
      reader.layer(trees[0], ParsedDd::first(trees[0].root(), "layer")).dump(),
      R"({"name":"l","uses":["a","b"],"relations":[{"name":"r","base":"about","from":{"entity":"a:x","many":true},"to":{"entity":"b:y"}}]})");
}
