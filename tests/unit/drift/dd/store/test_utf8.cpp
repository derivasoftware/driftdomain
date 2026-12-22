// Whether bytes are UTF-8 (DS-1373): what the JSON library takes, and no other.
#include <gtest/gtest.h>

#include <string>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Utf8.hpp"

using drift::dd::store::Ojson;
using drift::dd::store::Utf8;

// what the JSON library says, which writes no text that is not
static bool written(const std::string& text) {
  try {
    static_cast<void>(Ojson(text).dump());
  } catch (const nlohmann::json::exception&) {
    return false;
  }
  return true;
}

TEST(TestUtf8, EveryTextOfTwoBytesIsJudgedAsTheJsonLibraryDoes) {
  for (int a = 0; a < 256; ++a)
    for (int b = 0; b < 256; ++b) {
      const std::string text{static_cast<char>(a), static_cast<char>(b)};
      ASSERT_EQ(Utf8::valid(text), written(text)) << a << " " << b;
    }
}

TEST(TestUtf8, LongerOnesToo) {
  const char edges[] = {'\x00', '\x7f', '\x80', '\x8f', '\x90', '\x9f', '\xa0', '\xbf', '\xc0'};
  for (int a = 0xE0; a < 256; ++a)
    for (const char b : edges)
      for (const char c : edges)
        for (const char d : edges) {
          const std::string three{static_cast<char>(a), b, c}, four = three + d;
          ASSERT_EQ(Utf8::valid(three), written(three)) << a;
          ASSERT_EQ(Utf8::valid(four), written(four)) << a;
          ASSERT_EQ(Utf8::valid("eight ch" + four), written("eight ch" + four)) << a;
        }
  EXPECT_TRUE(Utf8::valid(""));
  EXPECT_FALSE(Utf8::valid("cut short \xe2\x82"));
}
