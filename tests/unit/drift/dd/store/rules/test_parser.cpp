#include <gtest/gtest.h>

#include "drift/dd/store/rules/Parser.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"

using drift::dd::store::rules::Literal;
using drift::dd::store::rules::Parser;
using drift::dd::store::rules::SyntaxError;
using drift::dd::store::rules::Term;

/// A for's ranges, joined by commas or by the `;` ds export puts between its lines, each scoped or not.
TEST(TestParser, ReadsRanges) {
  const auto r = Parser::ranges("class c in shop@store; interface i");
  ASSERT_EQ(r.size(), 2u);
  EXPECT_EQ(r[0].kind, "class");
  EXPECT_EQ(r[0].variable, "c");
  EXPECT_TRUE(r[0].scoped);
  EXPECT_EQ(r[0].scope.text, "shop@store");
  EXPECT_FALSE(r[1].scoped);
}

/// Each form of literal, its terms and its word.
TEST(TestParser, ReadsEachFormOfLiteral) {
  const auto l = Parser::literals(
      "not m uses x, m is abstract, x in p@web, r.status = \"approved\", name(i) matches \"^I\", reaches(c, p@x::Y), "
      "arg(k, msg, 3)");
  ASSERT_EQ(l.size(), 7u);
  EXPECT_TRUE(l[0].negated);
  EXPECT_EQ(l[0].form, Literal::Form::Relation);
  EXPECT_EQ(l[0].word, "uses");
  EXPECT_EQ(l[1].form, Literal::Form::Kind);
  EXPECT_EQ(l[1].word, "abstract");
  EXPECT_EQ(l[2].form, Literal::Form::In);
  EXPECT_EQ(l[2].terms[1].packages, std::vector<std::string>{"p"});
  EXPECT_EQ(l[3].form, Literal::Form::Compare);
  EXPECT_EQ(l[3].terms[0].form, Term::Form::Field);
  EXPECT_EQ(l[3].terms[1].form, Term::Form::String);
  EXPECT_EQ(l[4].word, "matches");
  EXPECT_EQ(l[4].terms[0].form, Term::Form::Property);
  EXPECT_EQ(l[5].form, Literal::Form::Call);
  EXPECT_EQ(l[5].definition.text, "reaches");
  EXPECT_EQ(l[5].terms[1].parts, (std::vector<std::string>{"x", "Y"}));
  EXPECT_EQ(l[6].form, Literal::Form::Arg);
  EXPECT_EQ(l[6].word, "msg");
  EXPECT_EQ(l[6].terms[1].form, Term::Form::Number);
}

/// A definition's if: cases apart at `;`, literals within one at `,`.
TEST(TestParser, ReadsADefinitionsCases) {
  const auto c = Parser::cases("a uses b; a uses c, reaches(c, b)");
  ASSERT_EQ(c.size(), 2u);
  EXPECT_EQ(c[0].size(), 1u);
  EXPECT_EQ(c[1].size(), 2u);
}

/// Where a term starts name, id and kind are properties and true and false booleans, and where a literal starts not
/// and arg are what they are, whatever follows (as ds reads them); anywhere else a keyword is a name.
TEST(TestParser, ReadsKeywordsWhereDssGrammarDoes) {
  EXPECT_THROW(Parser::literals("id in c"), SyntaxError);
  EXPECT_THROW(Parser::literals("kind.x = 1"), SyntaxError);
  EXPECT_THROW(Parser::literals("arg::x uses y"), SyntaxError);
  EXPECT_THROW(Parser::literals("c.f = name"), SyntaxError);
  EXPECT_EQ(Parser::literals("c false d")[0].word, "false");
  EXPECT_EQ(Parser::literals("c is matches")[0].word, "matches");
  EXPECT_EQ(Parser::literals("is uses y")[0].terms[0].text, "is");
  EXPECT_EQ(Parser::ranges("class in")[0].variable, "in");
}

/// What the grammar does not read stops at the token it meets, with its column.
TEST(TestParser, RefusesWhatTheGrammarDoesNotRead) {
  try {
    Parser::literals("c = = 3");
    FAIL();
  } catch (const SyntaxError& e) {
    EXPECT_STREQ(e.what(), "unexpected `=`");
    EXPECT_EQ(e.column, 5);
  }
  EXPECT_THROW(Parser::literals("c uses"), SyntaxError);
  EXPECT_THROW(Parser::literals("3 uses c"), SyntaxError);
  EXPECT_THROW(Parser::ranges("class c x"), SyntaxError);
}
