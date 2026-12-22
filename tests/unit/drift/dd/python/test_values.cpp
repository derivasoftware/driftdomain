#include <gtest/gtest.h>

#include "layer_by_hand.hpp"

using drift::dd::python::MemberSpec;
using drift::dd::python::Owned;
using drift::dd::python::Raised;
using drift::dd::python::Values;

static std::string repr(const Owned& value) { return Hand::text(Owned(PyObject_Repr(value.get())).get()); }

TEST(TestValues, ACollectionIsReadAsOneThatCannotBeChangedAtAnyDepth) {
  EXPECT_EQ(repr(Values::read("[[1, 2.0], {\"a\": [true]}]", MemberSpec::Form::List, nullptr)), "((1, 2.0), mappingproxy({'a': (True,)}))");
  EXPECT_EQ(repr(Values::read("[\"a\"]", MemberSpec::Form::Set, nullptr)), "frozenset({'a'})");
  EXPECT_EQ(repr(Values::read("{\"a\": 1}", MemberSpec::Form::Map, nullptr)), "mappingproxy({'a': 1})");
}

TEST(TestValues, ATextOfAnEnumIsItsMember) {
  const Owned words(PyDict_New()), member(PyLong_FromLong(7));
  PyDict_SetItemString(words.get(), "a", member.get());
  EXPECT_EQ(repr(Values::read("[\"a\", \"b\"]", MemberSpec::Form::List, words.get())), "(7, 'b')");
}

TEST(TestValues, WhatWasReadIsWrittenBackAndASetOnlyWhereTheFieldIsOne) {
  const Owned read = Values::read("[{\"a\": [1, 2]}]", MemberSpec::Form::List, nullptr);
  EXPECT_EQ(Values::written(read.get(), MemberSpec::Form::List), "[{\"a\": [1, 2]}]");
  const Owned set = Values::read("[\"a\"]", MemberSpec::Form::Set, nullptr);
  EXPECT_EQ(Values::written(set.get(), MemberSpec::Form::Set), "[\"a\"]");
  EXPECT_THROW(Values::written(set.get(), MemberSpec::Form::List), Raised);
  EXPECT_EQ(Hand::raised(), "TypeError");
}

TEST(TestValues, AValueThatHoldsItselfOrAKeyThatIsNoTextIsRefused) {
  const Owned knot(PyList_New(0)), keyed(PyDict_New()), one(PyLong_FromLong(1));
  PyList_Append(knot.get(), knot.get());
  EXPECT_THROW(Values::written(knot.get(), MemberSpec::Form::List), Raised);
  EXPECT_EQ(Hand::raised(), "RecursionError");
  PyList_SetSlice(knot.get(), 0, 1, nullptr);
  PyDict_SetItem(keyed.get(), one.get(), one.get());
  EXPECT_THROW(Values::written(keyed.get(), MemberSpec::Form::Map), Raised);
  EXPECT_EQ(Hand::raised(), "TypeError");
}
