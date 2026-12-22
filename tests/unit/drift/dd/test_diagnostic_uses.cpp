#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DiagnosticUses.hpp"

using drift::dd::DiagnosticUses;

TEST(TestDiagnosticUses, ACodeAndASeverityOfAnyFileOfTheDomainAreItsOwn) {
  ParsedDd parsed;
  EXPECT_TRUE(DiagnosticUses::refused(parsed.trees({{"a.dd", "domain d {\n  severity bad fails editor error\n  diagnostic W : bad\n}\n"},
                                                    {"b.dd", "domain d {\n  entity o : static { }\n  diagnostic W { for o x message \"m\" }\n}\n"}}))
                  .empty());
}

TEST(TestDiagnosticUses, SaysEachThatIsNotAtItsPlace) {
  ParsedDd parsed;
  const auto said = DiagnosticUses::refused(
      parsed.trees({{"a.dd", "domain d {\n  entity o : static { }\n  diagnostic W : bad\n  diagnostic X { for o x message \"m\" }\n}\n"}}));
  ASSERT_EQ(said.size(), 2u);
  EXPECT_EQ(said[0].rfind("a.dd:3:18: ", 0), 0u) << said[0];
  EXPECT_EQ(said[1].rfind("a.dd:4:14: ", 0), 0u) << said[1];
}
