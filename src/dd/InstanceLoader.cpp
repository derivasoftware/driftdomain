#include "drift/dd/InstanceLoader.hpp"

#include "drift/dd/LoadError.hpp"

#include <optional>
#include <utility>

namespace drift {
namespace dd {

void InstanceLoader::load(const Json& document) { load(Json(document)); }

void InstanceLoader::load(Json&& document) {
  if (!document.is_object() || document.value("ir", "") != "dd-ir/0") throw LoadError("not a dd-ir/0 instance document");
  if (!document.contains("instances") || !document.at("instances").is_array()) throw LoadError("instances: not an array");
  // an instance written more than once is read as one, as a generated store reads it (DS-955)
  store::Reopenings::Conflicts conflicts;
  std::optional<Json> merged = store::Reopenings::merged(document, specs(document), conflicts);
  const int before = workspace_.count();
  for (Json& written : (merged ? *merged : document).at("instances")) workspace_.add(instance(std::move(written)));
  for (const auto& c : conflicts) workspace_.instance(before + static_cast<int>(c.first)).reopened.push_back(c.second);
  workspace_.reset();
}

store::Reopenings::Specs InstanceLoader::specs(const Json& document) const {
  store::Reopenings::Specs out;
  for (const Json& written : document.at("instances")) {
    const std::string kind = written.is_object() ? written.value("kind", "") : "";
    const int id = model_.kindId(kind);
    if (id < 0 || out.count(kind)) continue;
    store::MergeSpec& spec = out[kind];
    for (const AttributeDecl& a : model_.kind(id).attributes) {
      const FieldType::Form form = a.type.form;
      if (form == FieldType::Form::Primitive && a.type.primitive == "text") spec.joined.insert(a.name);
      if (form == FieldType::Form::List || form == FieldType::Form::Set) spec.listed.insert(a.name);
    }
  }
  return out;
}

Json InstanceLoader::take(Json& written, const char* key, Json absent) {
  const auto at = written.find(key);
  return at == written.end() ? std::move(absent) : std::move(*at);
}

Instance InstanceLoader::instance(Json&& written) const {
  const bool named = written.is_object() && written.contains("kind") && written.at("kind").is_string() && written.contains("name") &&
                     written.at("name").is_string();
  if (!named) throw LoadError("an instance lacks kind or name");
  Instance in;
  in.kindText = written.at("kind").get<std::string>();
  in.name = written.at("name").get<std::string>();
  in.attributes = take(written, "attributes", Json::object());
  in.refs = take(written, "refs", Json::object());
  in.history = take(written, "history", Json::array());
  in.clauses = take(written, "clauses", Json::array());  // a rule's or a definition's clause lines (DS-1019)
  in.refLocations = take(written, "ref_locations", Json::object());  // where each ref writes each target (DS-1048)
  if (!in.attributes.is_object() || !in.refs.is_object() || !in.history.is_array())
    throw LoadError("instance " + in.name + ": attributes, refs or history of the wrong shape");
  refs(in);
  refLocations(in);
  location(written, in);
  in.kind = model_.kindId(in.kindText);
  if (in.kind >= 0 && model_.kind(in.kind).abstract)  // only a kind derived from it has instances (DS-974)
    throw LoadError("instance " + in.name + " is of " + in.kindText + ", which is abstract: an instance is of a kind derived from it");
  in.domain = in.kind >= 0 ? model_.kind(in.kind).domain : model_.internDomain(in.kindText.substr(0, in.kindText.find(':')));
  in.qualified = model_.domain(in.domain).name + ":" + in.name;
  return in;
}

void InstanceLoader::refs(const Instance& instance) {
  for (const auto& ref : instance.refs.items()) {
    if (!ref.value().is_array()) throw LoadError("instance " + instance.name + ": ref " + ref.key() + " is not a list");
    for (const Json& target : ref.value())
      if (!target.is_string()) throw LoadError("instance " + instance.name + ": ref " + ref.key() + " names a non-string");
  }
}

void InstanceLoader::refLocations(const Instance& instance) {
  const Json& by = instance.refLocations;
  bool shaped = by.is_object();
  for (auto ref = by.begin(); shaped && ref != by.end(); ++ref) {
    shaped = ref.value().is_object();
    for (auto at = ref.value().begin(); shaped && at != ref.value().end(); ++at) shaped = located(at.value());
  }
  if (!shaped) throw LoadError("instance " + instance.name + ": ref_locations is not {ref: {target: {file, line}}}");
}

bool InstanceLoader::located(const Json& l) {
  return l.is_object() && l.contains("file") && l.at("file").is_string() && l.contains("line") && l.at("line").is_number_integer();
}

void InstanceLoader::location(const Json& written, Instance& instance) {
  if (!written.contains("location")) return;
  const Json& l = written.at("location");
  if (!located(l)) throw LoadError("instance " + instance.name + ": bad location");
  instance.located = true;
  instance.location.file = l.at("file").get<std::string>();
  instance.location.line = l.at("line").get<int>();
}

}  // namespace dd
}  // namespace drift
