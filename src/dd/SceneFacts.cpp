#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

SceneFacts::SceneFacts(const Json& domain, const Json& instances) {
  for (const Json& e : SceneFacts::list(domain, "entities")) parent_[e.at("name")] = SceneFacts::text(e, "parent");
  if (!instances.is_object() || !instances.contains("instances")) return;
  counting_ = true;
  const std::string prefix = SceneFacts::text(domain, "name") + ":";
  for (const Json& i : instances.at("instances")) {
    const std::string kind = SceneFacts::text(i, "kind");
    if (kind.compare(0, prefix.size(), prefix) == 0) ++counted_[kind.substr(prefix.size())];
  }
}

std::string SceneFacts::perspective(const std::string& entity) const {
  std::string at = entity;
  for (auto it = parent_.find(at); it != parent_.end() && !it->second.empty(); it = parent_.find(at)) at = it->second;
  return at == entity ? std::string() : at;
}

std::string SceneFacts::unit(const std::string& name) const {
  if (!counting_ || !parent_.count(name)) return own(name);
  const auto it = counted_.find(name);
  const int n = it == counted_.end() ? 0 : it->second;
  return own(name) + " · " + std::to_string(n);
}

ScenePart SceneFacts::attribute(const Json& a) {
  ScenePart p;
  p.member.name = SceneFacts::text(a, "name");
  p.member.type = typeName(a.value("type", Json()));
  if (a.value("optional", false)) p.member.multiplicity = "?";  // as dd writes an optional attribute
  if (a.contains("default")) p.member.defaultValue = a.at("default").is_string() ? a.at("default").get<std::string>() : a.at("default").dump();
  p.tags = tagsOf(SceneFacts::text(a, "source"));
  return p;
}

std::vector<drift::core::scene::Tag> SceneFacts::tagsOf(const std::string& source) {
  if (source.empty()) return {};
  const std::size_t space = source.find(' ');
  if (space == std::string::npos) return {{source, ""}};
  return {{source.substr(0, space), source.substr(space + 1)}};  // layer NAME: the word layer, its value the layer
}

std::vector<std::pair<std::string, std::string>> SceneFacts::values(const Json& declared) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const Json& v : list(declared, "values")) {
    const std::string value = v.is_string() ? v.get<std::string>() : v.dump();
    if (!out.empty() && out.back().second.size() + 2 + value.size() <= kValuesWide) {
      out.back().second += ", " + value;
      continue;
    }
    out.emplace_back(value, value);
  }
  return out;
}

ScenePart SceneFacts::ref(const Json& r) {
  ScenePart p;
  for (const std::string& t : SceneFacts::targets(r)) p.member.type += (p.member.type.empty() ? "" : " | ") + own(t);
  const Json& most = r.value("max", Json());
  const std::string least = std::to_string(r.value("min", 0));
  p.member.name = SceneFacts::text(r, "name");
  p.member.multiplicity = most.is_null() ? least + "..*" : most.dump() == least ? least : least + ".." + most.dump();
  p.member.detail = SceneFacts::text(r, "base");
  if (r.value("derived", false)) p.tags.push_back({"derived", ""});  // marked as an attribute's source is (DS-1084, DS-1091)
  return p;
}

ScenePart SceneFacts::relation(const Json& rel, const std::string& layer) {
  ScenePart p;
  p.member.name = text(rel, "name");
  p.member.type = end(rel, "to");
  p.member.multiplicity = std::string("0..") + (reach(rel) == "*" ? "*" : "1");
  p.member.detail = text(rel, "base");
  p.tags.push_back({"layer", layer});
  return p;
}

std::string SceneFacts::end(const Json& rel, const char* side) {
  return rel.is_object() && rel.contains(side) ? text(rel.at(side), "entity") : std::string();
}

std::string SceneFacts::reach(const Json& rel) {
  const bool many = rel.is_object() && rel.contains("to") && rel.at("to").is_object() ? rel.at("to").value("many", true) : true;
  return many ? "*" : "0..1";
}

std::string SceneFacts::multiplicity(const Json& r) {
  const int least = r.value("min", 0);
  const Json& most = r.value("max", Json());
  if (most.is_null()) return "*";
  if (most.get<int>() == 1) return least == 1 ? "1" : "0..1";
  return std::to_string(least) + ".." + most.dump();
}

std::vector<std::string> SceneFacts::targets(const Json& r) {
  const Json& target = r.value("target", Json());
  if (target.is_array()) return target.get<std::vector<std::string>>();
  std::vector<std::string> out;
  const std::string text = target.is_string() ? target.get<std::string>() : std::string();
  for (std::size_t from = 0; from <= text.size();) {
    const std::size_t bar = text.find('|', from);
    std::string one = text.substr(from, bar == std::string::npos ? std::string::npos : bar - from);
    one.erase(0, one.find_first_not_of(' '));
    one.erase(one.find_last_not_of(' ') + 1);
    if (!one.empty()) out.push_back(one);
    if (bar == std::string::npos) break;
    from = bar + 1;
  }
  return out;
}

std::string SceneFacts::typeName(const Json& type) {
  if (type.is_string()) return type.get<std::string>();
  if (type.is_object() && type.size() == 1 && type.begin()->is_string()) return own(type.begin()->get<std::string>());
  return type.dump();
}

const Json& SceneFacts::list(const Json& holder, const char* key) {
  static const Json kNone = Json::array();
  return holder.is_object() && holder.contains(key) && holder.at(key).is_array() ? holder.at(key) : kNone;
}

std::string SceneFacts::text(const Json& holder, const std::string& key) {
  return holder.is_object() && holder.contains(key) && holder.at(key).is_string() ? holder.at(key).get<std::string>() : std::string();
}

std::string SceneFacts::own(const std::string& name) { return name.substr(name.rfind('.') + 1); }

}  // namespace dd
}  // namespace drift
