#include "drift/dd/FreeChecks.hpp"

#include "drift/core/workspace/QualifiedNames.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"

#include <regex>

#include "drift/dd/Value.hpp"
#include "drift/dd/ValueCheck.hpp"

namespace drift {
namespace dd {

void FreeChecks::run() {
  const Revisions revisions(model_, workspace_);
  revisions_ = revisions.any() ? &revisions : nullptr;
  for (int id = 0; id < workspace_.count(); ++id) instance(id);
  revisions_ = nullptr;
}

void FreeChecks::heldMissing() {
  for (int id = 0; id < workspace_.count(); ++id) {
    const Instance& in = workspace_.instance(id);
    if (in.kind < 0) continue;
    for (const AttributeDecl& a : model_.kind(in.kind).attributes)
      if (a.held && !a.optional && !a.hasDefault && !in.attributes.contains(a.name) && !in.values.count(a.name))
        findings_.emit("E-ATTR-MISSING", in, in.name + " lacks " + a.name);
  }
}

void FreeChecks::instance(int id) {
  Instance& in = workspace_.instance(id);
  if (in.kind < 0) {
    // a kind of a domain not loaded is an external dependency, read from its name; never a finding, the domain listed
    // in the output (DS-1004, the Owner's rule 3; the prefix read by driftcore's one splitter)
    if (!unread_.refer(drift::core::workspace::QualifiedNames::split(in.kindText).root)) return;
    findings_.emit("E-KIND-UNKNOWN", in, in.name + " is of kind " + in.kindText + ", which no loaded domain declares");
    return;
  }
  for (const std::string& said : in.reopened) findings_.emit("W-ATTR-REOPENED", in, said);
  const KindDecl& kind = model_.kind(in.kind);
  // its local part: an instance of another spec (alpha:REQ-00001-1) is held to its kind's pattern as one of this one (DS-957)
  if (kind.pattern && !std::regex_search(drift::dd::store::QualifiedRoot::local(in.name), std::regex(*kind.pattern)))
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
    else if (!a.optional && !a.held)  // a held one may come from its container: judged after HeldValues (DS-1061)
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
  if (ref.anyKind) return named(ref, ref.domain < 0 ? name : Model::qualify(name, model_.domain(ref.domain).name));
  for (std::size_t k = 0; k < ref.targets.size(); ++k) {
    bool seen = false;
    for (std::size_t j = 0; j < k && !seen; ++j) seen = ref.targets[j].domain == ref.targets[k].domain;
    if (seen) continue;
    const int to = named(ref, Model::qualify(name, model_.domain(ref.targets[k].domain).name));
    if (to >= 0) return to;
  }
  return -1;
}

// of the instances a qualified name names, the first of a kind the ref takes: a spec and its top package may share a
// name (DS-957); when none is of such a kind, the first, so the ref says it names the wrong kind
int FreeChecks::named(const RefDecl& ref, const std::string& qualified) const {
  const std::vector<int>& ids = workspace_.idsOf(qualified);
  for (const int id : ids)
    if (model_.accepts(ref, workspace_.instance(id).kind, workspace_.instance(id).kindText)) return id;
  return ids.empty() ? -1 : ids.front();
}

// a name written against a ref to a kind whose names carry a revision (DS-961), as ds reads a link to an artefact: one
// that is not a pinned name of a named kind (its name pattern, split by its revision) is E-REF-UNPINNED and relates
// nothing; one whose base is loaded at another revision is W-REVISION-DRIFT and relates to the highest one loaded.
// True when it is settled here; any other goes on as a name.
bool FreeChecks::revisioned(int id, const RefDecl& ref, const std::string& name) {
  bool carried = false;
  bool every = true;
  std::size_t at = std::string::npos;
  for (const RefTarget& t : ref.targets) {
    if (!revisions_->carried(t.kind)) {
      every = false;
      continue;
    }
    carried = true;
    if (at == std::string::npos) at = revisions_->pinned(t.kind, name);
  }
  if (!carried) return false;
  const Instance& in = workspace_.instance(id);
  if (at == std::string::npos) {
    // not a pinned name: unpinned when the ref names only such kinds, or when one of that base is loaded
    if (!every && latest(ref, name) < 0) return false;
    findings_.emit("E-REF-UNPINNED", in, in.name + " refers to " + name + " without a revision; write " + name + "-<revision>");
    return true;
  }
  const int to = latest(ref, name.substr(0, at));
  if (to < 0) return false;  // nothing of that base loaded: as any other name
  const Instance& declared = workspace_.instance(to);
  if (Model::qualify(name, model_.domain(declared.domain).name) == declared.qualified) return false;  // the one loaded
  if (!model_.accepts(ref, declared.kind, declared.kindText)) return false;
  findings_.emit("W-REVISION-DRIFT", in,
                 in.name + " refers to " + name + " but the workspace declares " + declared.name + ": the link is behind the artefact");
  workspace_.relation(ref.id).add(id, to);
  return true;
}

// the instance with the highest revision of a base a ref writes: qualified as written, bare in the named kinds' domains
int FreeChecks::latest(const RefDecl& ref, const std::string& base) const {
  if (!drift::core::workspace::QualifiedNames::split(base).root.empty()) return revisions_->latest(base);
  for (std::size_t k = 0; k < ref.targets.size(); ++k) {
    bool seen = false;
    for (std::size_t j = 0; j < k && !seen; ++j) seen = ref.targets[j].domain == ref.targets[k].domain;
    if (seen) continue;
    const int to = revisions_->latest(model_.domain(ref.targets[k].domain).name + ":" + base);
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
    if (revisions_ && revisioned(id, ref, name)) continue;
    const int to = resolved(ref, name);
    if (to < 0 && !unread_.refer(drift::core::workspace::QualifiedNames::split(name).root))
      continue;  // a name in a domain not loaded: an external dependency, listed as not read (DS-1004)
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
