#ifndef DRIFTDOMAIN_DD_PYTHON_MEMBERSPEC_HPP
#define DRIFTDOMAIN_DD_PYTHON_MEMBERSPEC_HPP

namespace drift {
namespace dd {
namespace python {

/// A property of a kind's class: a field, a ref or an inverse, by its number in the C layer.
struct MemberSpec {
  enum class Form { Text, Int, Float, Bool, List, Set, Map, One, Many, Inverse };

  const char* name;  ///< its Python name
  Form form;
  int number;
  bool defaulted = false;  ///< a new entity has a value for it, so None is no value of it
  int words = -1;          ///< the enum its text, or each of its collection's, is a value of, by its place; -1 for none
  int slot = -1;           ///< where an entity's object keeps what it read of it (Kept); -1 for what is never kept
};

}  // namespace python
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_PYTHON_MEMBERSPEC_HPP
