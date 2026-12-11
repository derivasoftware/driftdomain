#include "drift/dd/FactsOf.hpp"

#include "drift/dd/Revisions.hpp"
#include "drift/dd/Workspace.hpp"

#ifndef DRIFTDOMAIN_VERSION
#define DRIFTDOMAIN_VERSION ""
#endif

namespace drift {
namespace dd {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

FactBase FactsOf::of(const Engine& engine, const std::vector<Reported>& findings, const std::string& revision) {
  const Model& model = engine.model();
  const Workspace& workspace = engine.workspace();
  FactBase out;
  for (int k = 0; k < model.kindCount(); ++k) {
    const KindDecl& kind = model.kind(k);
    out.kind(kind.qualified, perspective(kind.base), containment(model, kind));
    for (const AttributeDecl& a : kind.attributes) out.field(kind.qualified, a.name, fieldClass(a));
  }
  for (const RefDecl& r : model.refs()) out.relationKind(r.name, r.derived);  // derived when the domain marks it (DS-1084)
  for (int i = 0; i < workspace.count(); ++i) {
    const Instance& in = workspace.instance(i);
    const std::string kind = in.kind >= 0 ? model.kind(in.kind).qualified : in.kindText;
    if (in.kind < 0) out.kind(kind, Perspective::Static, Containment::Keyed);  // of a kind no loaded domain declares
    if (workspace.idOf(in.qualified) != i) continue;  // a name written twice is one entity, its first: a finding tells
    const int holder = workspace.containerOf(i);
    out.entity(in.qualified, kind, holder >= 0 ? workspace.instance(holder).qualified : std::string());
    if (!in.attributes.is_object()) continue;
    for (const auto& [field, written] : in.attributes.items()) {
      if (written.is_null()) continue;  // written null: no value
      if (out.fieldNamed(kind, field) == FactBase::none()) out.field(kind, field, FieldClass::Semantic);  // undeclared
      out.value(in.qualified, field, text(written));
    }
  }
  for (int i = 0; i < workspace.count(); ++i) {
    const Instance& in = workspace.instance(i);
    if (in.kind < 0 || !in.refs.is_object()) continue;
    for (const auto& written : in.refs.items()) {
      const RefDecl* r = model.refOf(in.kind, written.key());
      if (!r) continue;
      const std::vector<int>* to = workspace.relation(r->id).forward(i);
      if (!to) continue;
      for (const int t : *to)  // what it contains is its children, save one another instance holds first
        if (r->base != "contains" || workspace.containerOf(t) != i) out.relation(r->name, in.qualified, workspace.instance(t).qualified, "");
    }
  }
  for (const Reported& r : findings) {
    const auto& f = r.finding;
    std::vector<std::string_view> bound;  // its subject, then what else its check bound (DS-1083)
    if (!f.subject.empty()) bound.push_back(f.subject);
    for (const std::string& key : r.bound) bound.push_back(key);
    const std::string place = r.located ? f.location.file + ":" + std::to_string(f.location.line) : std::string();
    out.finding(f.code, engine.severityName(r), f.subject, bound, f.message, place);
  }
  drift::core::facts::Frame frame;
  frame.tool = "driftdomain";
  frame.engine = DRIFTDOMAIN_VERSION;
  frame.revision = revision;
  for (int d = 0; d < model.domainCount(); ++d) frame.roots.push_back(model.domain(d).name);
  out.frame(frame);
  out.seal();
  return out;
}

std::map<std::string, std::string> FactsOf::lineage(const Engine& engine) {
  const Workspace& workspace = engine.workspace();
  const Revisions revisions(engine.model(), workspace);
  std::map<std::string, std::string> out;
  for (int i = 0; i < workspace.count(); ++i) {
    const Instance& in = workspace.instance(i);
    const std::size_t at = revisions.pinned(in.kind, in.qualified);
    if (at != std::string::npos) out.emplace(in.qualified, in.qualified.substr(0, at));
  }
  return out;
}

Containment FactsOf::containment(const Model& model, const KindDecl& kind) {
  bool contains = false;
  for (const int r : kind.refs) {
    const RefDecl& ref = model.ref(r);
    if (ref.base != "contains") continue;
    if (!ref.ordered) return Containment::Keyed;  // one keyed holding: its children are known by name
    contains = true;
  }
  return contains ? Containment::Ordered : Containment::Keyed;
}

Perspective FactsOf::perspective(const std::string& base) {
  if (base == "dynamic") return Perspective::Dynamic;
  if (base == "logic" || base == "finding") return Perspective::Logic;
  if (base == "view") return Perspective::View;
  return Perspective::Static;
}

FieldClass FactsOf::fieldClass(const AttributeDecl& attribute) {
  if (attribute.source == "derived") return FieldClass::Derived;
  if (attribute.type.form == FieldType::Form::Primitive && attribute.type.primitive == "text") return FieldClass::Prose;
  return FieldClass::Semantic;
}

std::string FactsOf::text(const Json& written) { return written.is_string() ? written.get<std::string>() : written.dump(); }

}  // namespace dd
}  // namespace drift
