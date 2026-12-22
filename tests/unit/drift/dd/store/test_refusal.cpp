#include <gtest/gtest.h>

#include <string>

#include "drift/dd/store/Refusal.hpp"

using drift::dd::store::Refusal;
using drift::dd::store::Status;

TEST(TestRefusal, SaysItsStatusAndItsMessage) {
  const Refusal refused(Status::Gone, "no entity 3 in the store");
  EXPECT_EQ(refused.status, Status::Gone);
  EXPECT_EQ(std::string(refused.what()), "no entity 3 in the store");
}

TEST(TestRefusal, AStatusKeepsItsNumberWhichTheHeadersOfCLayersWriteOut) {
  EXPECT_EQ(static_cast<int>(Status::Ok), 0);
  EXPECT_EQ(static_cast<int>(Status::Ambiguous), 8);
  EXPECT_EQ(static_cast<int>(Status::Internal), 11);
}
