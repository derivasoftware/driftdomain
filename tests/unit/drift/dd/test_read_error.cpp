#include <gtest/gtest.h>

#include <stdexcept>

#include "drift/dd/ReadError.hpp"

using drift::dd::ReadError;

/// What stops a domain being read is a runtime error that says where, as it is given.
TEST(TestReadError, SaysWhereADomainStopsBeingRead) {
  const ReadError error("a.dd:1:1: syntax error");
  const std::runtime_error& general = error;
  EXPECT_STREQ(general.what(), "a.dd:1:1: syntax error");
}
