#include <gtest/gtest.h>

#include "layer_by_hand.hpp"

using drift::dd::python::Face;
using drift::dd::python::Raised;

TEST(TestModule, HoldsItsClassesAndItsEnumsWhoseMembersAreTheirTexts) {
  EXPECT_EQ(Hand::said("[c.__name__ for c in (Store, Entity, Refs, Finding, Thing)]"), "['Store', 'Entity', 'Refs', 'Finding', 'Thing']");
  EXPECT_EQ(Hand::said("(Thing.__module__, Thing.__mro__[1] is Entity, Note.not_so == 'not-so', str(Note.not_so))"), "('hand', True, True, 'not-so')");
  EXPECT_EQ(drift::dd::python::Module<Hand>::init(), nullptr);  // once in a process
  EXPECT_EQ(Hand::raised(), "ImportError");
}

TEST(TestFace, ARefusalIsRaisedByItsStatusWithWhatTheStoreSays) {
  Hand::module();
  Hand::Store s;
  const std::vector<std::pair<int, std::string>> errors = {{1, "ValueError"}, {2, "ReferenceError"}, {3, "AttributeError"}, {4, "TypeError"},
                                                           {6, "ValueError"}, {7, "TypeError"}, {10, "MemoryError"}, {11, "RuntimeError"}};
  for (const auto& [status, error] : errors) {
    EXPECT_THROW(Face<Hand>::held(&s, status), Raised);
    EXPECT_EQ(Hand::raised(), error) << status;
  }
  EXPECT_FALSE(Face<Hand>::present(&s, Hand::kAbsent));
  EXPECT_TRUE(Face<Hand>::present(&s, 0));
}

TEST(TestFace, MoreThanTheFirstRoomAreAskedForAgain) {
  int asked = 0;
  const auto ids = Face<Hand>::all([&](std::uint32_t* out, std::size_t room) {
    ++asked;
    for (std::uint32_t i = 0; i < room && i < 20; ++i) out[i] = i;
    return std::size_t{20};
  });
  EXPECT_EQ(asked, 2);
  EXPECT_EQ(ids.size(), 20u);
  EXPECT_EQ(ids.back(), 19u);
}

TEST(TestEntityType, IsMadeWholeOrNotAtAllAndReadsItsStore) {
  EXPECT_EQ(Hand::said("(t.name, t.note is Note.short, repr(t), t == s.find(Thing, 'a'))", "s = Store(); t = Thing(s, 'a', note='short')"), "('a', True, '<Thing a>', True)");
  EXPECT_EQ(Hand::said("Thing(s, 'a', note='x', nothing=1)", "s = Store()"), "TypeError");
  EXPECT_EQ(Hand::said("(s.entities(), t.note)", "s = Store(); t = Thing(s, 'a', note='x')\ntry: Thing(s, 'b', note=1)\nexcept TypeError: pass\ndel t.note"), "([<Thing a>], None)");
  EXPECT_EQ(Hand::said("t.note", "s = Store(); t = Thing(s, 'a'); s.delete(t)"), "ReferenceError");
}

TEST(TestRefsType, IsTheStoresNowAndKeepsWhatItNamedWhenRefused) {
  const std::string before = "s = Store(); a, b, c, odd = (Thing(s, n) for n in ('a', 'b', 'c', 'odd')); r = a.others; a.others = [c, b]\n";
  EXPECT_EQ(Hand::said("(r, len(r), r[-1], b in r, b.before, r == [c, b], r != (c, b))", before), "([<Thing c>, <Thing b>], 2, <Thing b>, True, (<Thing a>,), True, False)");
  EXPECT_EQ(Hand::said("r", before + "try: a.others = [a, odd]\nexcept TypeError: pass"), "[<Thing c>, <Thing b>]");
  EXPECT_EQ(Hand::said("a.next", before + "a.next = b\ntry: a.next = odd\nexcept TypeError: pass"), "<Thing b>");
  EXPECT_EQ(Hand::said("r", before + "r.remove(c); r.add('a'); r.add(b)"), "[<Thing b>, <Thing a>]");
  EXPECT_EQ(Hand::said("Refs()"), "TypeError");
}

TEST(TestStoreType, FindsListsAndChecksAndGoesWithItsLastEntity) {
  EXPECT_EQ(Hand::said("(f.code, f.message, f.entity, f.file, f.line, f.fails, f.apart, g.file, g.line)", "s = Store(); a = Thing(s, 'a'); b = Thing(s, 'b'); f, g = s.check()"),
            "('W-A', 'a', <Thing a>, 'a.dd', 7, False, True, None, None)");
  EXPECT_EQ(Hand::said("(s.load('x'), s.find(Thing, 'z'), s.findings_json())", "s = Store()"), "(None, None, '{}')");
  EXPECT_EQ(Hand::said("s.load('')", "s = Store()"), "ValueError");
  const int alive = Hand::Store::alive;
  EXPECT_EQ(Hand::said("t.name", "t = Thing(Store(), 'a')"), "'a'");
  EXPECT_EQ(Hand::Store::alive, alive);
}
