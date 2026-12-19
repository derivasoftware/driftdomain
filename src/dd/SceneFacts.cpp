#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

SceneFacts::SceneFacts(const Json& domain, const Json& instances) {
  for (const Json& e : SceneFacts::list(domain, "entities")) parent_[e.at("name")] = SceneFacts::text(e, "parent");
  for (const Json& t : SceneFacts::list(domain, "traits")) traits_.push_back(t.at("name"));
  for (const Json& e : SceneFacts::list(domain, "enums")) enums_.push_back(e.at("name"));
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

std::vector<std::pair<std::string, std::string>> SceneFacts::categories() const {
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& [kind, base] : parent_) out.emplace_back(kind, perspective(kind));
  for (const std::string& t : traits_) out.emplace_back(t, "trait");
  for (const std::string& e : enums_) out.emplace_back(e, "enum");
  return out;
}

std::string SceneFacts::unit(const std::string& name) const {
  if (!counting_ || !parent_.count(name)) return own(name);
  const auto it = counted_.find(name);
  const int n = it == counted_.end() ? 0 : it->second;
  return own(name) + " · " + std::to_string(n);
}

std::string SceneFacts::attribute(const Json& a) {
  const Json& type = a.value("type", Json());
  std::string out = SceneFacts::text(a, "name") + ": " + typeName(type);
  if (a.value("optional", false)) out += "?";
  if (a.contains("default")) out += " = " + (a.at("default").is_string() ? a.at("default").get<std::string>() : a.at("default").dump());
  const std::string source = SceneFacts::text(a, "source");
  return source.empty() ? out : out + "  «" + source + "»";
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

std::string SceneFacts::ref(const Json& r) {
  std::string targets;
  for (const std::string& t : SceneFacts::targets(r)) targets += (targets.empty() ? "" : " | ") + own(t);
  const Json& most = r.value("max", Json());
  const std::string least = std::to_string(r.value("min", 0));
  const std::string bounds = most.is_null() ? least + "..*" : most.dump() == least ? least : least + ".." + most.dump();
  const std::string base = SceneFacts::text(r, "base");
  const std::string row = SceneFacts::text(r, "name") + " -> " + targets + " [" + bounds + "]" + (base.empty() ? "" : " : " + base);
  return r.value("derived", false) ? row + "  «derived»" : row;  // marked as an attribute's source is (DS-1084, DS-1091)
}

std::string SceneFacts::relation(const Json& rel, const std::string& layer) {
  const std::string most = reach(rel) == "*" ? "*" : "1";
  return text(rel, "name") + " -> " + end(rel, "to") + " [0.." + most + "] : " + text(rel, "base") + "  «layer " + layer + "»";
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
