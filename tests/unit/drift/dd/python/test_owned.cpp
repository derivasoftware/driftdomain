#include <gtest/gtest.h>

#include "layer_by_hand.hpp"

using drift::dd::python::Entry;
using drift::dd::python::Owned;
using drift::dd::python::Raised;

TEST(TestOwned, GivesBackItsReferenceUnlessHandedOver) {
  PyObject* list = PyList_New(0);
  const Py_ssize_t before = Py_REFCNT(list);
  {
    Owned one = Owned::sharing(list);
    EXPECT_EQ(Py_REFCNT(list), before + 1);
    Owned two = std::move(one);
    EXPECT_EQ(one.get(), nullptr);
    EXPECT_EQ(Py_REFCNT(list), before + 1);
    Py_DECREF(two.release());
  }
  EXPECT_EQ(Py_REFCNT(list), before);
  Py_DECREF(list);
}

TEST(TestRaised, IsThrownWhereACallGaveNothingAndTheExceptionStays) {
  EXPECT_THROW(Owned::of(PyLong_FromString("x", nullptr, 10)), Raised);
  EXPECT_EQ(Hand::raised(), "ValueError");
}

TEST(TestEntry, WhatIsThrownInsideIsAPythonExceptionOutside) {
  EXPECT_EQ(Entry::object([]() -> Owned { Entry::raise(PyExc_KeyError, "k"); }), nullptr);
  EXPECT_EQ(Hand::raised(), "KeyError");
  EXPECT_EQ(Entry::status([] { throw std::bad_alloc(); }), -1);
  EXPECT_EQ(Hand::raised(), "MemoryError");
  EXPECT_EQ(Entry::number([]() -> Py_ssize_t { throw std::runtime_error("broken"); }), -1);
  EXPECT_EQ(Hand::raised(), "RuntimeError");
  EXPECT_EQ(Entry::number([] { return Py_ssize_t{4}; }), 4);
  EXPECT_EQ(Entry::status([] {}), 0);
  EXPECT_EQ(Hand::raised(), "");
}
