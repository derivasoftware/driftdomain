#ifndef DRIFTDOMAIN_DD_DOMAINFACTS_HPP
#define DRIFTDOMAIN_DD_DOMAINFACTS_HPP

#include <initializer_list>
#include <string>

#include "drift/core/facts/FactBase.hpp"
#include "drift/core/facts/FieldClass.hpp"
#include "drift/core/facts/Perspective.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A domain as the model (DS-1044, delta step 10): the dd-ir/0 document `dd read` gives, as driftcore's fact base, each
/// declaration an entity keyed as the proof of concept keyed it (driftdelta-poc, driftdomain_tool.py), so the core's
/// delta reads a domain's history: the domain `d`; its enums, traits and entities `d:name`; an entity's or trait's
/// attributes and refs `d:name.member`, an attribute's rules `d:name.member#rule<i>`, its transitions `d:name~<t>` and
/// its rules `d:name#rule:<body>`; checks `d:check:<code>`, codes `d:code:<code>`, relations `d:relation:<name>`, types
/// `d:type:<name>`, words `d:<part>:<key>` and an entity's drawn block `d:name#drawn`. Each sits in what declares it, an attribute's
/// rules in their order (its children are ordered, the rest keyed); an entity inherits
/// its parent and a ref reaches its target, each kind of a union target, all relations, a kind named with its domain
/// as written. A field is what the document
/// writes of the declaration but its name and its children, as text (a string as it is, anything else as JSON); its
/// meaning, a check's message and a code's fix are prose, the rest semantic; a value written null is none. A key
/// declared again is told apart by its place, `key#2`, so no declaration is lost.
class DomainFacts {
 public:
  static drift::core::facts::FactBase of(const Json& document, const std::string& revision);

 private:
  /// The entity of a declaration with the fields the document writes of it, save those named in `skip`.
  static void declare(drift::core::facts::FactBase& out, const std::string& key, const char* kind, const std::string& parent,
                      const Json& written, std::initializer_list<const char*> skip);
  /// One field of an entity, declared on its kind with its class the first time.
  static void field(drift::core::facts::FactBase& out, const std::string& key, const char* kind, const std::string& name,
                    const Json& value);
  /// What the document writes under a name, an empty list when it writes none.
  static const Json& member(const Json& written, const char* name);
  /// A kind's key: bare in the declaring domain, as written when it names its domain (another's).
  static std::string qualified(const std::string& domain, const std::string& written);
  static drift::core::facts::FieldClass classOf(const std::string& field);
  static std::string text(const Json& value);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOMAINFACTS_HPP
