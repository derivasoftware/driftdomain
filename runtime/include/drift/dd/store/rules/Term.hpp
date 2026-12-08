#pragma once

#include <string>
#include <vector>

namespace drift::dd::store::rules {

/// A term of a literal (grammar.js _term): a qualified name (a variable when bare, an entity when qualified), a field
/// of a variable (`r.status`), a property of one (`name(x)`, `id(x)`, `kind(x)`), true or false, a number, a string.
struct Term {
  enum class Form { Name, Field, Property, Boolean, Number, String };
  Form form = Form::Name;
  std::string text;              // as written: the whole name, the number, the string with its quotes, true/false
  std::vector<std::string> packages;  // a name's package prefixes, without their @
  std::vector<std::string> parts;     // a name's parts between ::, * kept
  std::string of;                // the variable a field or a property reads
  std::string member;            // the field's name, or the property (name, id, kind)
  int column = 0;

  /// A bare name: one part, no package; what ds reads as a variable.
  bool bare() const { return form == Form::Name && packages.empty() && parts.size() == 1; }
};

}  // namespace drift::dd::store::rules
