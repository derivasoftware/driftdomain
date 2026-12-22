// A value of the C layer: its bytes, and what it is as JSON (DS-1373).
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

#include "drift/dd/store/Data.hpp"

using drift::dd::store::Data;
using drift::dd::store::Datum;
using drift::dd::store::Ojson;
using drift::dd::store::Refusal;
using drift::dd::store::Room;
using drift::dd::store::Status;

static Status refused(const Datum& value) {
  try {
    static_cast<void>(Data::json(value));
  } catch (const Refusal& r) {
    return r.status;
  }
  return Status::Ok;
}

TEST(TestDatum, SaysItsTypeItsSizeAndWhatItHolds) {
  Datum d{};
  d.is(true);
  EXPECT_TRUE(d.type == Datum::Bool && d.as.truth == 1 && d.size == 0);
  d.is(std::string_view());
  EXPECT_TRUE(d.type == Datum::Text && d.size == 0 && d.as.text != nullptr);  // an empty text is a text
  d.none();
  EXPECT_TRUE(d.type == Datum::None && d.size == 0);
}

TEST(TestData, JsonIsTheSameOnceGivenAsAValueAndTaken) {
  const Ojson json = Ojson::parse(R"({"z": [1, -2, 18446744073709551615, 2.5, true, null, "á"], "a": {"deep": [[], {}]}})");
  Room room;
  Datum value{};
  Data::of(json, value, room);
  EXPECT_EQ(Data::json(value).dump(), json.dump());
  EXPECT_EQ(value.as.items[1].as.items[1].type, Datum::Int);
  EXPECT_EQ(value.as.items[1].as.items[2].type, Datum::Natural);
}

TEST(TestData, WhatIsNoValueIsRefused) {
  Datum d{}, key{};
  d.is(std::nan(""));
  EXPECT_EQ(refused(d), Status::Type);
  d.is(std::string_view("\xff"));
  EXPECT_EQ(refused(d), Status::Argument);
  d.holds(Datum::List, nullptr, 1);
  EXPECT_EQ(refused(d), Status::Argument);
  d.holds(Datum::List, &d, 1);  // it holds itself
  EXPECT_EQ(refused(d), Status::Argument);
  Datum pair[2] = {key, key};
  d.holds(Datum::Map, pair, 1);  // its key is no text
  EXPECT_EQ(refused(d), Status::Argument);
  d.type = 99;
  EXPECT_EQ(refused(d), Status::Argument);
}
