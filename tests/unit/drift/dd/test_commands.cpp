#include <gtest/gtest.h>

#include <sstream>

#include "drift/dd/Commands.hpp"

using drift::dd::Commands;

TEST(TestCommands, RefusesACallItDoesNotKnowWithItsUsage) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"check", "only-one.json"}, out, err), 2);
  EXPECT_EQ(err.str().rfind("usage: dd read", 0), 0u);
  EXPECT_EQ(Commands::run({}, out, err), 2);
}

TEST(TestCommands, SaysWhichDocumentItCannotRead) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"check", "/nonexistent/x.json", "/nonexistent/i.json"}, out, err), 2);
  EXPECT_EQ(err.str(), "dd: cannot read /nonexistent/x.json\n");
}

TEST(TestCommands, ReadsADdFileThatDoesNotExistAsAReadError) {
  std::ostringstream out;
  std::ostringstream err;
  EXPECT_EQ(Commands::run({"read", "/nonexistent/x.dd"}, out, err), 1);
  EXPECT_EQ(err.str(), "/nonexistent/x.dd: cannot be read\n");
}
