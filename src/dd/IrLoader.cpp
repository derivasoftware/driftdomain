#include "drift/dd/IrLoader.hpp"

#include "drift/core/workspace/QualifiedNames.hpp"

#include "drift/dd/CheckLoader.hpp"
#include "drift/dd/DeclReader.hpp"
#include "drift/dd/ExpressionTyper.hpp"
#include "drift/dd/JsonFields.hpp"
#include "drift/dd/KindMerger.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/UnreadDomains.hpp"

namespace drift {
namespace dd {

void IrLoader::load(const Json& ir) {
  declare(ir);
  ExpressionTyper(model_).checkModel();
}

void IrLoader::declare(const Json& ir) {
  if (!ir.is_object() || ir.value("ir", "") != "dd-ir/0") throw LoadError("not a dd-ir/0 document");
  const Json& domains = JsonFields::array(ir, "domains", "document");
  for (const Json& t : JsonFields::optionalArray(ir, "traits", "document")) DeclReader(model_).trait(t, -1);
  for (const Json& d : domains) domain(d);
  descend();
  bases();
  KindMerger merger(model_);
  for (int k = 0; k < model_.kindCount(); ++k) merger.merge(k);
  heldHaveATree();
  for (const Json& l : JsonFields::optionalArray(ir, "layers", "document")) layer(l);
  CheckLoader checks(model_);
  for (const Json& d : domains) checks.load(d, model_.domainId(d.at("name").get<std::string>()));
}

// a held attribute is held down a containment tree: some ref whose base is contains must hold its kind, as one of its
// named kinds or a descendant, or as any kind; or hold a kind derived from it, when it is declared on an abstract
// parent (driftspec's box, DS-973) (DS-962, DS-956)
void IrLoader::heldHaveATree() const {
  for (int k = 0; k < model_.kindCount(); ++k) {
    const KindDecl& kind = model_.kind(k);
    for (const AttributeDecl& a : kind.attributes) {
      if (!a.held) continue;
      bool held = false;
      for (const RefDecl& r : model_.refs()) {
        if (r.base != "contains") continue;
        for (int d = 0; d < model_.kindCount() && !held; ++d) held = model_.isA(d, k) && (r.anyKind || model_.targets(r, d));
      }
      if (!held) throw LoadError(kind.qualified + ": " + a.name + " is held, and no ref whose base is contains holds a " + kind.name);
    }
  }
}

void IrLoader::domain(const Json& written) {
  const std::string name = JsonFields::text(written, "name", "domain");
  // a domain is named from outside as name:kind, read by driftcore's one splitter: a name it cannot read is refused
  if (!drift::core::workspace::QualifiedNames::isRootName(name))
    throw LoadError("domain " + name + ": no name:kind could reach it; a domain's name is not empty and holds no space, @ or colon");
  const int id = model_.internDomain(name);
  const std::string where = "domain " + name;
  for (const Json& e : JsonFields::optionalArray(written, "enums", where)) {
    Enumeration enumeration{JsonFields::text(e, "name", where + " enum"), {}, id, {}, JsonFields::location(e)};
    for (const Json& v : JsonFields::array(e, "values", where + " enum " + enumeration.name)) {
      if (!v.is_string()) throw LoadError(where + ": an enum value is not a string");
      enumeration.values.push_back(v.get<std::string>());
    }
    const int added = model_.addEnum(enumeration);
    model_.domain(id).enums.push_back(added);
  }
  for (const Json& t : JsonFields::optionalArray(written, "types", where))  // the domain's type families, read as their bases
    model_.domain(id).types[JsonFields::text(t, "name", where + " type")] = JsonFields::text(t, "base", where + " type");
  for (const Json& t : JsonFields::optionalArray(written, "traits", where)) DeclReader(model_).trait(t, id);
  entities(written, id, where);
}

void IrLoader::entities(const Json& written, int domain, const std::string& where) {
  for (const Json& e : JsonFields::array(written, "entities", where)) {
    KindDecl kind;
    kind.name = JsonFields::text(e, "name", where + " entity");
    kind.qualified = model_.domain(domain).name + ":" + kind.name;
    kind.domain = domain;
    kind.source = e;
    kind.abstract = e.value("abstract", false);
    JsonFields::text(e, "parent", "entity " + kind.qualified);
    model_.addKind(kind);
  }
}

void IrLoader::descend() {
  for (int k = 0; k < model_.kindCount(); ++k) {
    KindDecl& kind = model_.kind(k);
    const std::string parent = kind.source.at("parent").get<std::string>();
    if (Model::isBase(parent)) {
      kind.base = parent;
      continue;
    }
    const int found = model_.findKind(parent, kind.domain);
    if (found < 0) throw LoadError("entity " + kind.qualified + ": unknown parent " + parent);
    kind.parent = found;
  }
}

void IrLoader::bases() {
  const std::size_t count = static_cast<std::size_t>(model_.kindCount());
  for (int k = 0; k < model_.kindCount(); ++k) {
    std::size_t steps = 0;
    for (int up = k; up >= 0; up = model_.kind(up).parent, ++steps)
      if (steps > count) throw LoadError("entity " + model_.kind(k).qualified + ": its parents form a cycle");
    int root = k;
    while (model_.kind(root).parent >= 0) root = model_.kind(root).parent;
    model_.kind(k).base = model_.kind(root).base;
  }
}

// a layer's relation is a ref of its from entity and every entity descending from it; a domain not loaded writes none
void IrLoader::layer(const Json& written) {
  const std::string where = "layer " + JsonFields::text(written, "name", "layer");
  for (const Json& relation : JsonFields::optionalArray(written, "relations", where)) {
    const std::string from = JsonFields::text(JsonFields::member(relation, "from", where), "entity", where);
    const int fromKind = model_.findKind(from, -1);
    if (fromKind < 0) continue;
    // the relation's to entity is read as a ref's target: a kind, several, or any; written qualified
    const Json& to = JsonFields::member(relation, "to", where);
    RefDecl decl;
    decl.name = JsonFields::text(relation, "name", where);
    DeclReader(model_).target(JsonFields::member(to, "entity", where), -1, where, decl);
    model_.resolveTargets(decl, -1);
    decl.min = 0;
    decl.max = to.value("many", false) ? -1 : 1;
    decl.location = JsonFields::location(relation);
    decl.base = JsonFields::text(relation, "base", where);
    const int id = model_.addRef(decl);
    for (int k = 0; k < model_.kindCount(); ++k)
      if (model_.isA(k, fromKind)) model_.kind(k).refs.push_back(id);
  }
  // DS-1004: an extension gives an entity of another domain attributes, it and its descendants; a domain not
  // loaded takes none (DS-947's silence); an attribute the entity already has is refused, never replaced
  for (const Json& extension : JsonFields::optionalArray(written, "extensions", where)) {
    const std::string entity = JsonFields::text(extension, "entity", where);
    const int kind = model_.findKind(entity, -1);
    const std::string domain = drift::core::workspace::QualifiedNames::split(entity).root;
    if (domain.empty()) throw LoadError(where + ": extend " + entity + " names no domain; a layer extends another domain's entity, domain:entity");
    if (kind < 0 && !UnreadDomains(model_).refer(domain)) {
      model_.nameExternal(domain);  // a domain not loaded: an external dependency, listed as not read (DS-947)
      continue;
    }
    if (kind < 0) throw LoadError(where + ": extend " + entity + " names no entity of a domain that is loaded");
    for (const Json& a : JsonFields::array(extension, "attributes", where)) {
      const AttributeDecl decl = DeclReader(model_).attribute(a, -1, model_.kind(kind).domain, where + " extend " + entity);
      for (int k = 0; k < model_.kindCount(); ++k) {
        if (!model_.isA(k, kind)) continue;
        for (const AttributeDecl& had : model_.kind(k).attributes)
          if (had.name == decl.name) throw LoadError(where + ": extend " + entity + " declares " + decl.name + ", which " + model_.kind(k).qualified + " already has");
        model_.kind(k).attributes.push_back(decl);
      }
    }
  }
}

}  // namespace dd
}  // namespace drift
