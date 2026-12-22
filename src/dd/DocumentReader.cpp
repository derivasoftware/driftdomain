#include "drift/dd/DocumentReader.hpp"

#include <algorithm>
#include <set>
#include <utility>

#include "drift/dd/DiagnosticUses.hpp"
#include "drift/dd/Duplicates.hpp"
#include "drift/dd/ExtensionClashes.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/TagUses.hpp"

namespace drift {
namespace dd {

Json DocumentReader::document() {
  Duplicates::check(trees_);
  // the core's bases ride in the document, so a reader of the IR (the Python generator) takes them from it (DS-1203)
  Json out = Json::object({{"ir", "dd-ir/0"}, {"bases", Model::bases()}, {"traits", Json::array()}, {"domains", Json::array()},
                           {"layers", Json::array()}});
  std::map<std::string, std::size_t> read;  // a domain's place in the document, by its name
  for (const SyntaxTree& tree : trees_) {
    for (const TSNode node : SyntaxTree::named(tree.root())) {
      const std::string t = SyntaxTree::type(node);
      if (t == "trait") out["traits"].push_back(KindReader(names_).trait(tree, node, Scope()));
      if (t == "layer") out["layers"].push_back(domains_.layer(tree, node));
      if (t == "style") {  // kept whole with where its brace is, for driftcore to read (DS-1336); only when written
        const TSNode body = SyntaxTree::field(node, "body");
        const std::string text = tree.text(body);
        if (!out.contains("styles")) out["styles"] = Json::array();
        out["styles"].push_back(Json::object({{"file", tree.source()},
                                              {"line", ts_node_start_point(body).row + 1},
                                              {"text", text.size() < 2 ? std::string() : text.substr(1, text.size() - 2)}}));
      }
      if (t != "domain") continue;
      Json part = domains_.domain(tree, node);
      const auto first = read.emplace(part["name"].get<std::string>(), out["domains"].size());
      if (first.second)
        out["domains"].push_back(std::move(part));
      else
        merge(out["domains"][first.first->second], part);
    }
  }
  // every bare name a check reads through no variable (DS-1001) and every extend that would change another domain's
  // entity or names none (DS-1004), all at once
  std::vector<std::string> refused = domains_.refused();
  for (std::string& clash : ExtensionClashes::found(trees_, out)) refused.push_back(std::move(clash));
  for (std::string& tag : TagUses::refused(trees_)) refused.push_back(std::move(tag));  // DS-1376
  for (std::string& use : DiagnosticUses::refused(trees_)) refused.push_back(std::move(use));  // DS-1379
  refuse(refused);
  for (Json& domain : out["domains"]) {
    severities(domain);
    overTraits(out, domain);
    for (Json& predicate : logic_.predicates(domain["name"].get<std::string>())) domain["predicates"].push_back(std::move(predicate));
  }
  applyOrders(out, domains_.orders());
  return out;
}

void DocumentReader::merge(Json& whole, const Json& part) {
  for (const char* key : {"enums", "traits", "entities", "checks", "relations", "types", "codes", "severities", "renames", "predicates", "tags", "rules", "definitions"}) {
    if (!part.contains(key) || part[key].empty()) continue;
    if (!whole.contains(key)) whole[key] = Json::array();
    for (const Json& item : part[key]) whole[key].push_back(item);
  }
  for (const auto& entry : part["words"].items()) whole["words"][entry.key()] = entry.value();
  std::set<std::string> uses = whole["uses"].get<std::set<std::string>>();
  for (const Json& u : part["uses"]) uses.insert(u.get<std::string>());
  whole["uses"] = Json(std::vector<std::string>(uses.begin(), uses.end()));
}

void DocumentReader::severities(Json& domain) {
  std::map<std::string, Json> declared;
  if (domain.contains("codes"))
    for (const Json& c : domain["codes"]) declared.emplace(c["code"].get<std::string>(), c["severity"]);
  for (Json& check : domain["checks"])
    if (check["severity"] == "") check["severity"] = declared.at(check["code"].get<std::string>());
}

void DocumentReader::overTraits(const Json& document, Json& domain) {
  std::map<std::string, const Json*> entities;
  std::set<std::string> traits;
  for (const Json& e : domain["entities"]) entities[e["name"].get<std::string>()] = &e;
  for (const Json* list : {&std::as_const(domain)["traits"], &document["traits"]})
    for (const Json& t : *list) traits.insert(t["name"].get<std::string>());
  const auto uses = [&](const std::string& entity, const std::string& trait) {
    const Json& own = (*entities.at(entity))["traits"];
    return std::find(own.begin(), own.end(), trait) != own.end();
  };
  std::vector<Json> todo(domain["checks"].begin(), domain["checks"].end());
  Json out = Json::array();
  while (!todo.empty()) {
    Json check = std::move(todo.front());
    todo.erase(todo.begin());
    const auto over = std::find_if(check["for"].begin(), check["for"].end(), [&](const Json& b) {
      return b.contains("entity") && !entities.count(b["entity"].get<std::string>()) && traits.count(b["entity"].get<std::string>());
    });
    if (over == check["for"].end()) {
      out.push_back(std::move(check));
      continue;
    }
    const std::string trait = (*over)["entity"].get<std::string>();
    std::vector<Json> each;
    for (const Json& e : domain["entities"]) {
      const std::string name = e["name"].get<std::string>();
      if (!uses(name, trait)) continue;
      std::set<std::string> seen{name};
      bool inherited = false;
      for (std::string up = e.value("parent", std::string()); entities.count(up) && seen.insert(up).second; up = entities.at(up)->value("parent", std::string()))
        inherited = inherited || uses(up, trait);
      if (inherited) continue;
      (*over)["entity"] = name;
      each.push_back(check);
    }
    todo.insert(todo.begin(), each.begin(), each.end());
  }
  domain["checks"] = std::move(out);
}

void DocumentReader::refuse(const std::vector<std::string>& refused) {
  if (refused.empty()) return;
  std::string message;
  for (const std::string& r : refused) message += (message.empty() ? "" : "\n") + r;
  throw ReadError(message);
}

void DocumentReader::applyOrders(Json& document, const Orders& orders) {
  std::vector<std::string> errors;
  for (Json& domain : document["domains"]) {
    const auto listed = orders.find(domain["name"].get<std::string>());
    if (listed != orders.end() && !listed->second.empty()) domain["entities"] = ordered(domain, listed->second, errors);
  }
  if (errors.empty()) return;
  std::string message;
  for (const std::string& error : errors) message += (message.empty() ? "" : "\n") + error;
  throw ReadError(message);
}

// a name listed twice, or naming no entity of the domain, is reported where it is written
Json DocumentReader::ordered(const Json& domain, const std::vector<std::pair<std::string, std::string>>& listed,
                             std::vector<std::string>& errors) {
  std::map<std::string, const Json*> byName;
  for (const Json& e : domain["entities"]) byName.emplace(e["name"].get<std::string>(), &e);
  std::map<std::string, std::string> seen;  // listed -> where first
  Json out = Json::array();
  for (const auto& [name, at] : listed) {
    if (byName.find(name) == byName.end())
      errors.push_back(at + ": order names " + name + ", which no entity of domain " + domain["name"].get<std::string>() + " is");
    else if (seen.count(name))
      errors.push_back(at + ": order lists " + name + " twice; first at " + seen[name]);
    else {
      seen[name] = at;
      out.push_back(*byName[name]);
    }
  }
  for (const Json& e : domain["entities"])
    if (!seen.count(e["name"].get<std::string>())) out.push_back(e);
  return out;
}

}  // namespace dd
}  // namespace drift
