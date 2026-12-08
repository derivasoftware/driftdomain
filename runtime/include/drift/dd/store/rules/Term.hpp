#ifndef DRIFTDOMAIN_DD_STORE_RULES_TERM_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TERM_HPP

#include <string>
#include <vector>

namespace drift {
namespace dd {
namespace store {
namespace rules {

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
  bool variable = false;         // as ds binds it: a bare name, the variable of a field or a property; a bare name that
                                 // names a top entity becomes that entity (Naming)
  int column = 0;

  /// A bare name: one part, no package; what ds reads as a variable.
  bool bare() const { return form == Form::Name && packages.empty() && parts.size() == 1; }
  /// true, false, a number or a string.
  bool value() const { return form == Form::Boolean || form == Form::Number || form == Form::String; }
  /// What ds writes for it: the variable a field or a property reads, true and false quoted as the text a field holds
  /// (`c.flaky = true` reads `flaky: true`), anything else as written.
  std::string name() const {
    if (form == Form::Field || form == Form::Property) return of;
    return form == Form::Boolean ? "\"" + text + "\"" : text;
  }
  /// The field it reads (`r.status`: status), or "".
  std::string field() const { return form == Form::Field ? member : ""; }
  /// The property it reads (`name(x)`: name), or "".
  std::string property() const { return form == Form::Property ? member : ""; }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TERM_HPP
