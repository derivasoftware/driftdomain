#pragma once
// A counted cost test where nothing counts (DS-999, VER-00912-1, VER-01657-1): it skips naming why, unless PRUEBA_REQUIRE_COUNT
// is set, as CI sets it on a runner whose kernel lets it count. There it fails: a build that lost its counter would
// otherwise pass with every counted cost skipped.

#include <cstdlib>

#include <gtest/gtest.h>

#define DD_SKIP_UNLESS_COUNTED(why)                                                     \
  do {                                                                                  \
    if (!(why).empty()) {                                                               \
      if (std::getenv("PRUEBA_REQUIRE_COUNT") != nullptr) GTEST_FAIL() << (why);        \
      GTEST_SKIP() << (why);                                                            \
    }                                                                                   \
  } while (false)
