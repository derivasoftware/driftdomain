#include "drift/dd/SceneWords.hpp"

#include <functional>
#include <set>
#include <string>

#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

using drift::core::scene::Role;
using drift::core::scene::SceneKind;
using drift::core::scene::SceneTag;

const std::string& SceneWords::style() {
  static const std::string layer =
      "kind entity: letter E, chip ENT, accent hue-1\n"
      "kind trait: letter T, chip TRT, accent hue-2\n"
      "kind enum: letter E, chip ENM, accent hue-4\n";
  return layer;
}

std::vector<SceneKind> SceneWords::kinds() {
  return {{"domain", Role::Container, "", ""},
          {"module", Role::Container, "", ""},
          {"entity", Role::Type, "", ""},
          {"trait", Role::Contract, "", ""},
          {"enum", Role::Value, "", ""},
          {"attribute", Role::Member, "", "{name}: {type}{mult}{ = default}"},
          {"ref", Role::Member, "", "{name} -> {type} [{mult}]{ : detail}"},
          {"value", Role::Member, "", "{name}"}};
}

std::vector<SceneTag> SceneWords::tags(const Json& ir) {
  std::set<std::string> words = {"syntax", "derived", "layer"};
  std::function<void(const Json&)> walk = [&](const Json& j) {  // every attribute's source, wherever the IR holds it
    if (j.is_object()) {
      const auto source = j.find("source");
      if (source != j.end() && source->is_string())
        for (const auto& t : SceneFacts::tagsOf(source->get<std::string>())) words.insert(t.name);
      for (const auto& [key, value] : j.items()) walk(value);
    } else if (j.is_array()) {
      for (const Json& v : j) walk(v);
    }
  };
  walk(ir);
  std::vector<SceneTag> out;
  for (const std::string& w : words) out.push_back({w, true});
  out.push_back({"perspective", false});  // a kind's: static, dynamic, logic, view or another root
  return out;
}

drift::core::scene::SceneDocument SceneWords::declared(const Json& ir) {
  drift::core::scene::SceneDocument d;
  d.kinds = kinds();
  d.tags = tags(ir);
  return d;
}

}  // namespace dd
}  // namespace drift
