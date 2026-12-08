#include <gtest/gtest.h>

#include "drift/dd/store/rules/Lexer.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"

using drift::dd::store::rules::Lexer;
using drift::dd::store::rules::SyntaxError;
using drift::dd::store::rules::Token;

/// Names with inner hyphens, a package prefix, numbers, strings and the two-character marks, each with its column.
TEST(TestLexer, ReadsTheTokensDssGrammarLexes) {
  const auto t = Lexer::of("not p@a-b::c.f >= -2.5, x != \"y z\";");
  ASSERT_EQ(t.size(), 15u);  // the End token included
  EXPECT_TRUE(t[0].word("not"));
  EXPECT_EQ(t[1].kind, Token::Kind::Prefix);
  EXPECT_EQ(t[1].text, "p");
  EXPECT_EQ(t[2].text, "a-b");
  EXPECT_TRUE(t[3].is("::"));
  EXPECT_TRUE(t[5].is("."));
  EXPECT_TRUE(t[7].is(">="));
  EXPECT_EQ(t[8].kind, Token::Kind::Number);
  EXPECT_EQ(t[8].text, "-2.5");
  EXPECT_EQ(t[12].kind, Token::Kind::String);
  EXPECT_EQ(t[12].column, 30);
  EXPECT_TRUE(t[13].is(";"));
  EXPECT_EQ(t[14].kind, Token::Kind::End);
  EXPECT_EQ(Lexer::of("a")[1].kind, Token::Kind::End);
}

/// A hyphen not followed by a name's character, a character no token starts with, or an unclosed string, does not read.
TEST(TestLexer, RefusesWhatNoTokenStartsWith) {
  EXPECT_THROW(Lexer::of("a- b"), SyntaxError);
  EXPECT_THROW(Lexer::of("a / b"), SyntaxError);
  EXPECT_THROW(Lexer::of("x = \"open"), SyntaxError);
}
