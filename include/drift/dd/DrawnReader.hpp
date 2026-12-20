#ifndef DRIFTDOMAIN_DD_DRAWNREADER_HPP
#define DRIFTDOMAIN_DD_DRAWNREADER_HPP

#include <set>
#include <string>

#include "drift/dd/Json.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// An entity's drawn block (DS-1353): how its instances are drawn in its tool, by default, as fields an instance
/// writes, keyed by the properties of driftcore's rule language. Each field is read as driftcore reads a rule of a
/// tool's layer; a block driftcore or dd cannot take refuses the domain, at the field's line, as a file that does not
/// parse does.
class DrawnReader {
 public:
  /// The entity's block as the domain document keeps it: each field as written (a name or a string as text, true and
  /// false, a list of numbers) and its location; null when the entity writes none. Throws ReadError when the block is
  /// malformed or the entity writes two.
  static Json block(const SyntaxTree& tree, TSNode entity, const std::string& name);
  /// The keys a block takes, and of those the colours, the flags and the dash.
  static const std::set<std::string>& keys();
  /// The tokens of the viewer's palette, a colour written as a name.
  static const std::set<std::string>& tokens();
  /// A field's value as driftcore's rule language writes it: a flag yes or no, a list joined by spaces, a value with a
  /// space or a comma quoted, the rest as written.
  static std::string ruleValue(const Json& value);

 private:
  static Json field(const SyntaxTree& tree, TSNode field, const std::string& key);
  static void check(const SyntaxTree& tree, TSNode field, const std::string& entity, const std::string& key, const Json& value);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DRAWNREADER_HPP
