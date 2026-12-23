#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "drift/dd/store/ByText.hpp"

using drift::dd::store::ByText;
using drift::dd::store::EnumSet;

namespace crates {
enum class Mark { urgent, cold };  // declared in another order than its texts'
constexpr std::string_view text(Mark value) { return value == Mark::urgent ? "urgent" : "cold"; }
}  // namespace crates

TEST(TestByText, OrdersAnEnumsValuesByTheirTextsAndNotAsDeclared) {
  EXPECT_TRUE(ByText()(crates::Mark::cold, crates::Mark::urgent));
  EXPECT_FALSE(ByText()(crates::Mark::urgent, crates::Mark::cold));
  EXPECT_FALSE(ByText()(crates::Mark::cold, crates::Mark::cold));
}

TEST(TestByText, ASetHoldsEachValueOnceInThatOrder) {
  const EnumSet<crates::Mark> marks{crates::Mark::urgent, crates::Mark::cold, crates::Mark::urgent};
  std::string written;
  for (const auto mark : marks) written += std::string(ByText::of(mark)) + " ";
  EXPECT_EQ(written, "cold urgent ");
}
