#ifndef DRIFTDOMAIN_DD_STATICTYPE_HPP
#define DRIFTDOMAIN_DD_STATICTYPE_HPP

namespace drift {
namespace dd {

/// What the loader knows of an expression's type: only enough to refuse what the contract calls a type error.
struct StaticType {
  enum class Form { Unknown, Bool, Number, Text, Enum, Entity, Set, List };

  static constexpr int kEnumLiteral = -2;  ///< in `enumeration` with Unknown: an enum value, read against the other side

  Form form = Form::Unknown;
  int enumeration = -1;  ///< an enum-valued attribute's enum
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STATICTYPE_HPP
