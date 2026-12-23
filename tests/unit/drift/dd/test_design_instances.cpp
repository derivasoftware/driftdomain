#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DesignInstances.hpp"
#include "drift/dd/DocumentReader.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::DesignInstances;
using drift::dd::DocumentReader;
using drift::dd::Json;

namespace {

/// A small domain of the language, of its own words: what is written is what it says, and no list of dd's.
const char* const kLanguage =
    "domain lang {\n  relation holds \"h\"\n"
    "  entity source-file : static { ref files -> domain [0..*] : contains }\n"
    "  entity domain : static { attribute name: name ref has -> entity [0..*] : contains }\n"
    "  entity entity : static { attribute name: name attribute abstract: bool = false ref base -> entity [0..1] : holds }\n}\n";

Json written(const std::string& text) {
  ParsedDd language, parsed;
  const Json document = DocumentReader(language.trees({{"lang.dd", kLanguage}})).document();
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees({{"a.dd", text}});
  return DesignInstances(trees, document).document()["instances"];
}

}  // namespace

TEST(TestDesignInstances, WritesEachConstructByWhatTheLanguagesDomainSays) {
  const Json out = written("domain d { entity a : static abstract { } entity b : a { } }\n");
  ASSERT_EQ(out.size(), 9u);  // the core's five bases, the file, the domain and its two entities
  EXPECT_EQ(out[5]["refs"], Json::object({{"files", {"lang:d"}}}));
  EXPECT_EQ(out[6]["refs"], Json::object({{"has", {"lang:d:a", "lang:d:b"}}}));
  EXPECT_EQ(out[7]["attributes"], Json::object({{"name", "a"}, {"abstract", true}}));
  EXPECT_EQ(out[8]["kind"], "lang:entity");
  EXPECT_EQ(out[8]["refs"], Json::object({{"base", {"lang:d:a"}}}));
}

TEST(TestDesignInstances, RefusesWhatTheLanguagesDomainHasNoPlaceFor) {
  const auto said = [](const std::string& text) -> std::string {
    try {
      written(text);
      return "";
    } catch (const drift::dd::ReadError& error) {
      return error.what();
    }
  };
  EXPECT_EQ(said("domain d {\n  entity a : static top { }\n}\n"), "a.dd:2:21: the domain lang gives entity no top");
  EXPECT_EQ(said("domain d {\n  tag t \"m\"\n}\n"), "a.dd:2:3: the domain lang has no place for tag in domain");
}
