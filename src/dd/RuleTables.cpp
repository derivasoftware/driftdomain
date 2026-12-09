#include "drift/dd/RuleTables.hpp"

#include "drift/dd/store/rules/TableFacts.hpp"
#include "drift/dd/store/rules/TableValues.hpp"

namespace drift {
namespace dd {

using store::rules::TableField;
using store::rules::TableInstance;
using store::rules::TableKind;
using store::rules::TableRef;
using store::rules::Tables;

Tables RuleTables::of(const Workspace& workspace) {
  const Model& model = workspace.model();
  Tables out;
  for (int k = 0; k < model.kindCount(); ++k) {
    const KindDecl& kind = model.kind(k);
    TableKind t;
    t.word = store::rules::TableFacts::shortName(kind.name);
    t.parent = kind.parent;
    for (const AttributeDecl& a : kind.attributes) {
      TableField f;
      f.name = a.name;
      f.flag = a.type.form == FieldType::Form::Primitive && a.type.primitive == "bool";
      f.closed = a.type.form == FieldType::Form::Enumeration && a.type.enumeration >= 0;
      if (f.closed) f.values = model.enumAt(a.type.enumeration).values;
      t.attributes.push_back(std::move(f));
    }
    for (const int r : kind.refs) t.refs.emplace(model.refs()[static_cast<std::size_t>(r)].name, r);
    out.kinds.push_back(std::move(t));
  }
  for (const RefDecl& r : model.refs()) {
    TableRef t;
    t.name = r.name;
    t.inverse = r.inverse;
    t.contains = r.base == "contains";
    t.anyKind = r.anyKind;
    for (const RefTarget& target : r.targets)
      if (target.kind >= 0) t.targets.push_back(target.kind);
    out.refs.push_back(std::move(t));
  }
  for (int i = 0; i < workspace.count(); ++i) {
    const Instance& in = workspace.instance(i);
    TableInstance t;
    t.name = in.name;
    t.kind = in.kind;
    if (in.attributes.is_object())
      for (const auto& [field, written] : in.attributes.items()) t.attributes.emplace(field, store::rules::TableValues::of(written));
    if (in.kind >= 0 && in.refs.is_object())
      for (const auto& written : in.refs.items()) {
        const RefDecl* r = model.refOf(in.kind, written.key());
        const std::vector<int>* to = r ? workspace.relation(r->id).forward(i) : nullptr;
        if (to) t.refs.emplace_back(written.key(), *to);
      }
    out.instances.push_back(std::move(t));
  }
  return out;
}

}  // namespace dd
}  // namespace drift
