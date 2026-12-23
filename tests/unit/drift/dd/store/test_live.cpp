// The store a C layer calls (DS-1363), over a store written by hand as the generator writes one: a kind t:a, with an int n
// and a ref to. What it does over a whole domain is TestCLayer's and TestCLayerGoldens'.
#include <gtest/gtest.h>

#include <cstdint>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "drift/dd/store/Field.hpp"
#include "drift/dd/store/KindRow.hpp"
#include "drift/dd/store/Live.hpp"
#include "drift/dd/store/StoreBase.hpp"

namespace {

using namespace drift::dd::store;

struct Row {
  std::optional<std::int64_t> n;
};

bool whole(const Ojson& j, std::int64_t& out) {
  if (!j.is_number_integer()) return false;
  out = j.get<std::int64_t>();
  return true;
}

class ByHand : public StoreBase {
 public:
  ByHand() { loaded.insert("t"); }
  static int kind_id(const std::string& kind) { return kind == "t:base" ? 0 : kind == "t:a" ? 1 : -1; }
  static const std::vector<KindRow>& kinds() {
    static const std::vector<KindRow> rows{{"t:base", -1, true}, {"t:a", 0, false}};
    return rows;
  }
  static std::string_view key_name(int key) { return key == 0 ? "n" : key == 1 ? "to" : ""; }
  static std::string_view inverse_name(int inverse) { return inverse == 0 ? "from" : ""; }
  static int key(const std::string& name) { return name == "n" ? 0 : name == "to" ? 1 : -1; }
  static const std::vector<int>& held_keys() {
    static const std::vector<int> none;
    return none;
  }
  Field field(int id, int key) {
    static const FieldOf<std::optional<std::int64_t>, std::int64_t, whole> type("int", {});
    static const Row fresh;
    if (key != 0 || at(id).kind != 1) return {};
    return {&type, &rows[at(id).index].n, &fresh.n, false, false};
  }
  Relation* relation(int id, int key) { return key == 1 && at(id).kind == 1 ? &to : nullptr; }
  std::vector<Relation*> relations() { return {&to}; }
  int target(int, int, const std::string& t) { return lookup(root(t).empty() ? "t:" + t : t, [](int) { return true; }); }
  bool sources(int id, int inverse, std::vector<int>& out) {
    if (inverse != 0 || at(id).kind != 1) return false;
    out = to.sources(id);
    return true;
  }
  int take(Ojson& j) {
    if (j.at("name") == "burst") throw std::bad_alloc();
    Instance made;
    const std::string kind = j.at("kind").get<std::string>();
    made.kind = kind_id(kind);
    made.domain = "t";
    made.name = j.at("name").get<std::string>();
    made.index = rows.size();
    rows.emplace_back();
    if (j.contains("attributes") && j["attributes"].contains("n")) {
      made.keys.insert(0);
      made.present.insert(0);
      rows.back().n = j["attributes"]["n"].get<std::int64_t>();
    }
    if (j.contains("refs") && j["refs"].contains("to")) {
      made.keys.insert(1);
      for (const Ojson& t : j["refs"]["to"]) made.written["to"].push_back(t.get<std::string>());
    }
    instances.push_back(made);
    byName[made.qname()].push_back(static_cast<int>(instances.size()) - 1);
    return static_cast<int>(instances.size()) - 1;
  }
  void read(Ojson document) {
    for (Ojson& j : document.at("instances")) take(j);
  }
  void free_checks() {}
  void resolve() {
    for (int id = 0; id < static_cast<int>(instances.size()); ++id)
      for (const std::string& t : wrote(id, "to")) {
        const int named = target(id, 1, t);
        if (named >= 0) to.add(id, named);
        else open.insert(t);
      }
    to.settle();
  }
  void check() {
    ++checks;
    if (broken) throw std::runtime_error("broken");
    for (int id = 0; id < static_cast<int>(instances.size()); ++id)
      if (!at(id).erased && !rows[at(id).index].n) report("W-NO-N", "warning", id, at(id).name + " has no n");
  }
  void empty(int id) { rows[at(id).index] = {}; }
  void shorten(std::size_t count) { instances.resize(count); }
  void forget() {
    findings.clear();
    open.clear();
    to.clear();
  }
  void note_attribute(int, const std::string&, const Ojson*) {}
  void note_ref(int, const std::string&, bool) {}
  void gap() {
    instances.emplace_back();
    instances.back().erased = true;
  }
  void as_written(int, Ojson&) const {}

  std::vector<Row> rows;
  int checks = 0;
  bool broken = false;
  Relation to;
};

/// The store, with what its own checks do in the test's hands.
class Store : public Live<ByHand> {
 public:
  using ByHand::checks;
  using ByHand::broken;
};
static_assert(!std::is_convertible_v<Live<ByHand>*, StoreBase*>, "a store's tables written past its count of writes");
constexpr int kBase = 1, kA = 2, kN = 1, kTo = 2, kFrom = 1;

template <class Work>
Status refused(Work work) {
  try {
    work();
  } catch (const Refusal& r) {
    return r.status;
  }
  return Status::Ok;
}

}  // namespace

TEST(TestLive, ANumberIsOneEntitysForGood) {
  Store s;
  const auto one = s.create(kA, "one");
  EXPECT_EQ(one, 1u);
  s.erase(one);
  const auto again = s.create(kA, "one");
  EXPECT_NE(again, one);
  EXPECT_EQ(refused([&] { s.nameOf(one); }), Status::Gone);
  EXPECT_EQ(s.find(kBase, "one"), again);
  EXPECT_EQ(s.next(0, 0), again);
  EXPECT_EQ(refused([&] { s.create(kBase, "b"); }), Status::Abstract);
}

TEST(TestLive, AWriteOfAnotherTypeLeavesTheValueThatWasThere) {
  Store s;
  const auto one = s.create(kA, "one");
  EXPECT_EQ(refused([&] { s.get<std::int64_t>(one, kN); }), Status::Absent);
  s.set(one, kN, 4);
  EXPECT_EQ(refused([&] { s.setText(one, kN, "five"); }), Status::Type);
  EXPECT_EQ(s.get<std::int64_t>(one, kN), 4);
  s.unset(one, kN);
  EXPECT_EQ(refused([&] { s.get<std::int64_t>(one, kN); }), Status::Absent);
}

TEST(TestLive, ANameWrittenFirstNamesItsEntityOnceMadeAndTheInverseSaysSo) {
  Store s;
  const auto one = s.create(kA, "one");
  s.relate(one, kTo, std::string_view("two"));
  Store::Entity out[2] = {0, 0};
  EXPECT_EQ(s.targets(one, kTo, out, 2), 0u);
  const auto two = s.create(kA, "two");
  EXPECT_EQ(s.targets(one, kTo, out, 2), 1u);
  EXPECT_EQ(out[0], two);
  EXPECT_EQ(s.sources(two, kFrom, out, 2), 1u);
  EXPECT_EQ(out[0], one);
  s.erase(two);
  EXPECT_EQ(s.targets(one, kTo, out, 2), 0u);
}

TEST(TestLive, ADocumentThatFailsHalfWayLeavesNothing) {
  Store s;
  const auto one = s.create(kA, "one");
  const char* burst = R"({"ir": "dd-ir/0", "instances": [{"kind": "t:a", "name": "two"}, {"kind": "t:a", "name": "burst"}]})";
  EXPECT_THROW(s.add(burst), std::bad_alloc);
  EXPECT_EQ(s.next(0, one), 0u);
  EXPECT_EQ(s.find(kA, "two"), 0u);
  EXPECT_EQ(s.check(), 1u);
  EXPECT_EQ(s.finding(0).id, 0);
}

TEST(TestLive, NoExceptionLeavesACall) {
  Store s;
  const auto status = [&](auto work) { return static_cast<Status>(Store::run(&s, work)); };
  EXPECT_EQ(status([](auto&) {}), Status::Ok);
  EXPECT_EQ(status([](auto& live) { live.kindOf(9); }), Status::Gone);
  EXPECT_STREQ(s.error(), "no entity 9 in the store");
  EXPECT_EQ(status([](auto&) { throw std::bad_alloc(); }), Status::Memory);
  EXPECT_EQ(status([](auto&) { throw std::runtime_error("broken"); }), Status::Internal);
  EXPECT_STREQ(s.error(), "broken");
  EXPECT_EQ(status([](auto&) { throw 3; }), Status::Internal);
  EXPECT_EQ(static_cast<Status>(Store::run(nullptr, [](auto&) {})), Status::Argument);
}

TEST(TestLive, AnEntityMadeWithItsFieldsIsWholeOrNotThere) {
  Store s;
  Datum value{};
  value.is(std::int64_t{4});
  const std::int32_t field = kN;
  const auto one = s.create(kA, "one", &field, &value, 1);
  EXPECT_EQ(s.get<std::int64_t>(one, kN), 4);
  value.is(std::string_view("five"));
  EXPECT_EQ(refused([&] { s.create(kA, "two", &field, &value, 1); }), Status::Type);
  EXPECT_EQ(s.find(kA, "two"), 0u);
  EXPECT_EQ(s.next(0, one), 0u);
}

TEST(TestLive, AValueIsGivenWholeAndOneThatIsNotThereIsAnAnswer) {
  Store s;
  const auto one = s.create(kA, "one");
  Datum out{};
  EXPECT_EQ(s.give(one, kN, out), Status::Absent);
  EXPECT_STREQ(s.error(), "one.n has no value");
  s.set(one, kN, 4);
  EXPECT_EQ(s.give(one, kN, out), Status::Ok);
  EXPECT_EQ(out.type, Datum::Int);
  EXPECT_EQ(out.as.whole, 4);
}

TEST(TestLive, EveryCallThatMayChangeAReadIsCountedAndNoReadIs) {
  Store s;
  const std::uint64_t& writes = s.writes();
  std::uint64_t before = writes;
  const auto counted = [&](auto work) {
    work();
    const bool more = writes > before;
    before = writes;
    return more;
  };
  Store::Entity one = 0, two = 0;
  EXPECT_TRUE(counted([&] { one = s.create(kA, "one"); }));
  EXPECT_TRUE(counted([&] { s.add(R"({"ir": "dd-ir/0", "instances": [{"kind": "t:a", "name": "two"}]})"); }));
  two = s.find(kA, "two");
  EXPECT_TRUE(counted([&] { s.set(one, kN, 4); }));
  EXPECT_TRUE(counted([&] { s.unset(one, kN); }));
  EXPECT_TRUE(counted([&] { s.relate(one, kTo, two); }));
  EXPECT_TRUE(counted([&] { s.unrelate(one, kTo, two); }));
  EXPECT_TRUE(counted([&] { s.erase(two); }));
  Datum out{};
  Store::Entity named = 0;
  EXPECT_FALSE(counted([&] { s.give(one, kN, out), s.nameOf(one), s.targets(one, kTo, &named, 1), s.check(), s.save(); }));
}

TEST(TestLive, TheDocumentOfFindingsIsOfWhatTheStoreHoldsNow) {
  Store s;
  const auto one = s.create(kA, "one");
  const auto found = [&] { return s.findingsJson().find("one has no n") != std::string_view::npos; };
  EXPECT_TRUE(found());  // nobody has checked
  s.set(one, kN, 4);
  EXPECT_FALSE(found());  // what was found is not so any more
  s.unset(one, kN);
  EXPECT_TRUE(found());
  Store copied(s);
  copied.set(one, kN, 4);
  EXPECT_FALSE(copied.findingsJson().find("one has no n") != std::string_view::npos);
  EXPECT_TRUE(found());
  Store restored;
  restored.restore(s.save());
  EXPECT_NE(restored.findingsJson().find("one has no n"), std::string_view::npos);
}

TEST(TestLive, TheDocumentOfFindingsChecksOnceWhileNothingIsWritten) {
  Store s;
  s.create(kA, "one");
  EXPECT_EQ(s.check(), 1u);
  const int before = s.checks;
  s.findingsJson(), s.findingsJson();
  EXPECT_EQ(s.checks, before);
  s.create(kA, "two");
  s.findingsJson(), s.findingsJson();
  EXPECT_EQ(s.checks, before + 1);
}

TEST(TestLive, ACheckThatFailsLeavesNothingToTakeForClean) {
  Store s;
  s.create(kA, "one");
  EXPECT_EQ(s.check(), 1u);
  s.broken = true;
  EXPECT_THROW(s.check(), std::runtime_error);
  EXPECT_THROW(s.findingsJson(), std::runtime_error);
  s.broken = false;
  EXPECT_NE(s.findingsJson().find("one has no n"), std::string_view::npos);
}

TEST(TestLive, AFindingIsOfTheLastCheckAndWithNoneTheRefusalSaysSo) {
  Store s;
  const auto one = s.create(kA, "one");
  const auto why = [&] {
    Store::run(&s, [](auto& live) { live.finding(0); });
    return std::string(s.error());
  };
  EXPECT_EQ(why(), "no finding 0: the store has not been checked");
  s.check();
  s.set(one, kN, 4);
  EXPECT_EQ(s.finding(0).message, "one has no n");  // it stays while the store is mended
  s.check();
  EXPECT_EQ(why(), "no finding 0");
}

TEST(TestImage, AStoreRestoredFromAnImageHoldsTheSameAtTheSameNumbers) {
  Store s;
  const auto one = s.create(kA, "one"), gone = s.create(kA, "gone"), two = s.create(kA, "two");
  s.set(two, kN, 4);
  s.relate(one, kTo, two);
  s.relate(one, kTo, std::string_view("later"));
  s.erase(gone);
  const std::string image(s.save());
  Store again;
  again.restore(image);
  EXPECT_EQ(again.save(), image);
  EXPECT_EQ(refused([&] { again.nameOf(gone); }), Status::Gone);
  EXPECT_EQ(again.get<std::int64_t>(two, kN), 4);
  Store::Entity out[2] = {0, 0};
  EXPECT_EQ(again.targets(one, kTo, out, 2), 1u);
  EXPECT_EQ(out[0], two);
  const auto later = again.create(kA, "later");
  EXPECT_EQ(again.targets(one, kTo, out, 2), 2u);
  EXPECT_EQ(out[1], later);
  EXPECT_EQ(refused([&] { again.restore(image); }), Status::Exists);
}

TEST(TestImage, WhatIsNoImageLeavesTheStoreEmptyAndACopySharesNothing) {
  Store s;
  for (const char* text : {"", "{}", R"({"dd-image": 0})", R"({"dd-image": 1, "instances": [{"kind": "t:a", "name": "one"}], "unknown": [[7, []]]})"}) {
    EXPECT_EQ(refused([&] { s.restore(text); }), Status::Document) << text;
    EXPECT_EQ(s.next(0, 0), 0u) << text;
  }
  const auto one = s.create(kA, "one");
  s.set(one, kN, 4);
  Store copy(s);
  copy.set(one, kN, 5);
  s.erase(one);
  EXPECT_EQ(copy.get<std::int64_t>(one, kN), 5);
  EXPECT_EQ(refused([&] { s.nameOf(one); }), Status::Gone);
}
