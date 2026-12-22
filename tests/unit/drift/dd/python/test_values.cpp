#include <gtest/gtest.h>

#include "drift/dd/store/Data.hpp"
#include "layer_by_hand.hpp"

using drift::dd::python::Given;
using drift::dd::python::MemberSpec;
using drift::dd::python::Owned;
using drift::dd::python::Raised;
using drift::dd::python::Values;
using drift::dd::store::Data;
using drift::dd::store::Datum;
using drift::dd::store::Ojson;

static std::string repr(const Owned& value) { return Hand::text(Owned(PyObject_Repr(value.get())).get()); }
// what Python reads of the value a JSON is
static Owned read(const char* json, MemberSpec::Form form, PyObject* words) {
  const Ojson held = Ojson::parse(json);
  drift::dd::store::Room room;
  Datum value{};
  Data::of(held, value, room);
  return Values::read(value, form, words);
}
// what the C layer is given of a Python value, as JSON
static std::string written(PyObject* value, MemberSpec::Form form) {
  Given given;
  return Data::json(given.of(value, form)).dump();
}

TEST(TestValues, ACollectionIsReadAsOneThatCannotBeChangedAtAnyDepth) {
  EXPECT_EQ(repr(read("[[1, 2.0], {\"a\": [true]}]", MemberSpec::Form::List, nullptr)), "((1, 2.0), mappingproxy({'a': (True,)}))");
  EXPECT_EQ(repr(read("[\"a\"]", MemberSpec::Form::Set, nullptr)), "frozenset({'a'})");
  EXPECT_EQ(repr(read("{\"a\": 1}", MemberSpec::Form::Map, nullptr)), "mappingproxy({'a': 1})");
}

TEST(TestValues, ATextOfAnEnumIsItsMember) {
  const Owned words(PyDict_New()), member(PyLong_FromLong(7));
  PyDict_SetItemString(words.get(), "a", member.get());
  EXPECT_EQ(repr(read("[\"a\", \"b\"]", MemberSpec::Form::List, words.get())), "(7, 'b')");
}

TEST(TestGiven, WhatWasReadIsWrittenBackAndASetOnlyWhereTheFieldIsOne) {
  const Owned list = read("[{\"a\": [1, 2]}]", MemberSpec::Form::List, nullptr);
  EXPECT_EQ(written(list.get(), MemberSpec::Form::List), "[{\"a\":[1,2]}]");
  const Owned set = read("[\"a\"]", MemberSpec::Form::Set, nullptr);
  EXPECT_EQ(written(set.get(), MemberSpec::Form::Set), "[\"a\"]");
  EXPECT_THROW(written(set.get(), MemberSpec::Form::List), Raised);
  EXPECT_EQ(Hand::raised(), "TypeError");
}

TEST(TestGiven, AValueThatHoldsItselfOrAKeyThatIsNoTextIsRefused) {
  const Owned knot(PyList_New(0)), keyed(PyDict_New()), one(PyLong_FromLong(1));
  PyList_Append(knot.get(), knot.get());
  EXPECT_THROW(written(knot.get(), MemberSpec::Form::List), Raised);
  EXPECT_EQ(Hand::raised(), "RecursionError");
  PyList_SetSlice(knot.get(), 0, 1, nullptr);
  PyDict_SetItem(keyed.get(), one.get(), one.get());
  EXPECT_THROW(written(keyed.get(), MemberSpec::Form::Map), Raised);
  EXPECT_EQ(Hand::raised(), "TypeError");
}

TEST(TestGiven, AnIntPastSixtyFourBitsIsRefusedAndInADocumentOneWithNoSignIsTaken) {
  const Owned past(PyLong_FromString("18446744073709551615", nullptr, 10)), further(PyLong_FromString("18446744073709551616", nullptr, 10));
  EXPECT_THROW(written(past.get(), MemberSpec::Form::Int), Raised);
  EXPECT_EQ(Hand::raised(), "OverflowError");
  Given given;
  EXPECT_EQ(Data::json(given.document(past.get())).dump(), "18446744073709551615");
  EXPECT_THROW(given.document(further.get()), Raised);
  EXPECT_EQ(Hand::raised(), "OverflowError");
}
