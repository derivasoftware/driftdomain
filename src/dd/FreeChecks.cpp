#include "drift/dd/FreeChecks.hpp"

#include <regex>

#include "drift/dd/Value.hpp"
#include "drift/dd/ValueCheck.hpp"

namespace drift {
namespace dd {

void FreeChecks::run() {
  for (int id = 0; id < workspace_.count(); ++id) instance(id);
}

void FreeChecks::instance(int id) {
  Instance& in = workspace_.instance(id);
  if (in.kind < 0) {
    findings_.emit("E-KIND-UNKNOWN", in, in.name + " is of kind " + in.kindText + ", which no loaded domain declares");
    return;
  }
  const KindDecl& kind = model_.kind(in.kind);
  if (kind.pattern && !std::regex_search(in.name, std::regex(*kind.pattern)))
    findings_.emit("E-NAME-PATTERN", in, in.name + " does not match " + *kind.pattern);
  attributes(in, kind);
  defaults(in, kind);
  for (const auto& ref : in.refs.items())
    if (!model_.refOf(in.kind, ref.key()))
      findings_.emit("E-ATTR-UNKNOWN", in, in.name + " writes " + ref.key() + ", which " + kind.qualified + " does not declare");
  refs(id, kind);
  transitions(in, kind);
}

void FreeChecks::attributes(Instance& in, const KindDecl& kind) {
  for (const auto& written : in.attributes.items()) {
    const AttributeDecl* declared = model_.attributeOf(in.kind, written.key());
    if (!declared)
      findings_.emit("E-ATTR-UNKNOWN", in, in.name + " writes " + written.key() + ", which " + kind.qualified + " does not declare");
    else if (!ValueCheck::fits(model_, declared->type, written.value()))
      findings_.emit("E-ATTR-TYPE", in, in.name + "." + written.key() + " is not a " + declared->type.text);
    else
      in.values[written.key()] = written.value();
  }
}

void FreeChecks::defaults(Instance& in, const KindDecl& kind) {
  for (const AttributeDecl& a : kind.attributes) {
    if (in.attributes.contains(a.name)) continue;
    if (a.hasDefault)
      in.values[a.name] = a.fallback;
    else if (!a.optional)
      findings_.emit("E-ATTR-MISSING", in, in.name + " lacks " + a.name);
  }
}

void FreeChecks::refs(int id, const KindDecl& kind) {
  const Instance& in = workspace_.instance(id);
  for (const int r : kind.refs) {
    const RefDecl& ref = model_.ref(r);
    const Json written = in.refs.contains(ref.name) ? in.refs.at(ref.name) : Json::array();
    const long long n = static_cast<long long>(written.size());
    if (n < ref.min || (ref.max >= 0 && n > ref.max))
      findings_.emit("E-MULTIPLICITY", in,
                     in.name + "." + ref.name + " has " + std::to_string(n) + " targets, outside [" + std::to_string(ref.min) + ".." +
                         (ref.max < 0 ? std::string("*") : std::to_string(ref.max)) + "]");
    targets(id, ref, written);
  }
}

// the instance a name a ref writes names: a qualified name as written; a bare one in the named kinds' domains in their
// written order, each looked in once (for *, the declaring domain's); -1 when nothing loaded declares it
int FreeChecks::resolved(const RefDecl& ref, const std::string& name) const {
  if (ref.anyKind) return workspace_.idOf(ref.domain < 0 ? name : Model::qualify(name, model_.domain(ref.domain).name));
  for (std::size_t k = 0; k < ref.targets.size(); ++k) {
    bool seen = false;
    for (std::size_t j = 0; j < k && !seen; ++j) seen = ref.targets[j].domain == ref.targets[k].domain;
    if (seen) continue;
    const int to = workspace_.idOf(Model::qualify(name, model_.domain(ref.targets[k].domain).name));
    if (to >= 0) return to;
  }
  return -1;
}

// a bare name is the first named kind's domain that declares it; one nothing loaded declares is open; one of no named
// kind is refused
void FreeChecks::targets(int id, const RefDecl& ref, const Json& written) {
  const Instance& in = workspace_.instance(id);
  for (const Json& target : written) {
    const std::string name = target.get<std::string>();
    const int to = resolved(ref, name);
    if (to < 0) {
      findings_.emit("N-REF-OPEN", in, in.name + "." + ref.name + " names " + name + ", which nothing loaded declares");
      continue;
    }
    const int toKind = workspace_.instance(to).kind;
    if (!model_.accepts(ref, toKind, workspace_.instance(to).kindText)) {
      findings_.emit("E-REF-KIND", in, in.name + "." + ref.name + " names " + name + ", which is no " + ref.targetText);
      continue;
    }
    workspace_.relation(ref.id).add(id, to);
  }
}

void FreeChecks::transitions(const Instance& in, const KindDecl& kind) {
  for (const Transitions& moves : kind.transitions)
    for (std::size_t h = 1; h < in.history.size(); ++h) {
      const Json& a = in.history[h - 1];
      const Json& b = in.history[h];
      if (!a.is_object() || !b.is_object() || !a.contains(moves.attribute) || !b.contains(moves.attribute)) continue;
      const std::string from = Value::textOf(a.at(moves.attribute));
      const std::string to = Value::textOf(b.at(moves.attribute));
      if (from == to || moves.edges.count({from, to})) continue;
      findings_.emit("E-TRANSITION", in, in.name + "." + moves.attribute + " goes from " + from + " to " + to + ", which its transitions do not allow");
    }
}

}  // namespace dd
}  // namespace drift
