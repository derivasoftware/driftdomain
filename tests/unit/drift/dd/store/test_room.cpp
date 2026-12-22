// The places the members of a value are written in (DS-1373).
#include <gtest/gtest.h>

#include "drift/dd/store/Room.hpp"

using drift::dd::store::Datum;
using drift::dd::store::Room;

TEST(TestRoom, WhatWasTakenDoesNotMoveWhileMoreIs) {
  Room room;
  Datum* first = room.take(3);
  first[2].is(true);
  for (int i = 0; i < 500; ++i) room.take(5)[4].is(false);
  EXPECT_TRUE(first[2].type == Datum::Bool && first[2].as.truth == 1);
  EXPECT_NE(room.take(10000), nullptr);
}

TEST(TestRoom, OnceClearedItsPlacesAreUsedAgainAndACopyHasItsOwn) {
  Room room;
  Datum* first = room.take(3);
  room.take(1000);
  Room copy(room);
  EXPECT_NE(copy.take(1), first);
  room.clear();
  EXPECT_EQ(room.take(1), first);
}
