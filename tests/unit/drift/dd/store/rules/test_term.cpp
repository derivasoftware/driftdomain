#include <gtest/gtest.h>

#include "drift/dd/store/rules/Literal.hpp"
#include "drift/dd/store/rules/Range.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"
#include "drift/dd/store/rules/Term.hpp"
#include "drift/dd/store/rules/Token.hpp"

using namespace drift::dd::store::rules;

/// A bare name is one part with no package: what ds reads as a variable.
TEST(TestTerm, ABareNameIsOnePartWithNoPackage) {
  Term t;
  t.parts = {"c"};
  EXPECT_TRUE(t.bare());
  t.packages = {"p"};
  EXPECT_FALSE(t.bare());
  Term f;
  f.form = Term::Form::Field;
  f.parts = {"c"};
  EXPECT_FALSE(f.bare());
}

TEST(TestToken, IsAMarkOrAWordByItsKind) {
  const Token mark{Token::Kind::Mark, "(", 1}, name{Token::Kind::Name, "(", 1};
  EXPECT_TRUE(mark.is("("));
  EXPECT_FALSE(name.is("("));
  EXPECT_TRUE(name.word("("));
}

TEST(TestLiteral, IsARelationNotNegatedUntilRead) {
  const Literal l;
  EXPECT_EQ(l.form, Literal::Form::Relation);
  EXPECT_FALSE(l.negated);
}

TEST(TestRange, IsUnscopedUntilRead) { EXPECT_FALSE(Range().scoped); }

TEST(TestSyntaxError, CarriesItsColumn) { EXPECT_EQ(SyntaxError("unexpected `x`", 4).column, 4); }
