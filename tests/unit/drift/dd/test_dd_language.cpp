#include <gtest/gtest.h>

#include <algorithm>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"

using drift::dd::DdLanguage;

/// The .dd language as driftcore takes it: its grammar, its extension and its grammar's field names, one language.
TEST(TestDdLanguage, HandsDriftcoreTheDdGrammar) {
  const auto language = DdLanguage::language();
  EXPECT_EQ(language, DdLanguage::language());
  EXPECT_EQ(language->extension, ".dd");
  EXPECT_NE(std::find(language->fields.begin(), language->fields.end(), "multiplicity"), language->fields.end());
  drift::core::parse::Parser parser(language);
  EXPECT_FALSE(parser.parseText("a.dd", "domain d {\n}\n").hasSyntaxErrors);
}
