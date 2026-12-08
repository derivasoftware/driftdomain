#include "drift/dd/Reader.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"

// The PoC's reader (spike/dd-poc-syntax, syntax/reader/dd_read.py) in C++, function for function, so its document is
// the same key for key and in the same order. Each function says which of the reader's it is.

namespace drift {
namespace dd {
namespace {

using drift::core::parse::ParsedFile;

// One parsed file (Tree): the text of a node, its named children, a field's child.
struct Tree {
  const ParsedFile* file;
  TSNode root;

  const std::string& path() const { return file->path; }
  std::string text(TSNode node) const {
    const std::uint32_t start = ts_node_start_byte(node);
    return file->text.substr(start, ts_node_end_byte(node) - start);
  }
  static std::string type(TSNode node) { return ts_node_type(node); }
  static bool null(TSNode node) { return ts_node_is_null(node); }
  // the named children, of the types given (all when none)
  static std::vector<TSNode> named(TSNode node, std::initializer_list<const char*> types = {}) {
    std::vector<TSNode> out;
    const std::uint32_t n = ts_node_named_child_count(node);
    for (std::uint32_t i = 0; i < n; ++i) {
      const TSNode c = ts_node_named_child(node, i);
      if (types.size() == 0 || std::any_of(types.begin(), types.end(), [&c](const char* t) { return type(c) == t; })) out.push_back(c);
    }
    return out;
  }
  static TSNode field(TSNode node, const char* name) {
    return ts_node_child_by_field_name(node, name, static_cast<std::uint32_t>(std::strlen(name)));
  }
  static std::vector<TSNode> fields(TSNode node, const char* name) {
    std::vector<TSNode> out;
    TSTreeCursor cursor = ts_tree_cursor_new(node);
    if (ts_tree_cursor_goto_first_child(&cursor)) {
      do {
        const char* f = ts_tree_cursor_current_field_name(&cursor);
        if (f != nullptr && std::strcmp(f, name) == 0) out.push_back(ts_tree_cursor_current_node(&cursor));
      } while (ts_tree_cursor_goto_next_sibling(&cursor));
    }
    ts_tree_cursor_delete(&cursor);
    return out;
  }
  // kids: the named children without comments (a comment is an extra: it may sit anywhere)
  static std::vector<TSNode> kids(TSNode node) {
    std::vector<TSNode> out;
    for (const TSNode c : named(node))
      if (type(c) != "comment") out.push_back(c);
    return out;
  }
  // _walk: the node and every named node under it, in pre-order
  static void walk(TSNode node, const std::function<void(TSNode)>& visit) {
    visit(node);
    for (const TSNode c : named(node)) walk(c, visit);
  }
};

// string_value: \" and \\ unescaped, any other backslash kept (a regex's \d stays \d)
std::string stringValue(const Tree& tree, TSNode node) {
  const std::string text = tree.text(node);
  const std::string raw = text.substr(1, text.size() - 2);
  std::string out;
  for (std::size_t i = 0; i < raw.size();) {
    if (raw[i] == '\\' && i + 1 < raw.size() && (raw[i + 1] == '"' || raw[i + 1] == '\\')) {
      out += raw[i + 1];
      i += 2;
    } else {
      out += raw[i++];
    }
  }
  return out;
}

// number_value: a float when written with a point
Json numberValue(const Tree& tree, TSNode node) {
  const std::string t = tree.text(node);
  if (t.find('.') != std::string::npos) return std::stod(t);
  return std::stoll(t);
}

// key_name: a key without its colon
std::string keyName(const Tree& tree, TSNode node) {
  const std::string t = tree.text(node);
  return t.substr(0, t.size() - 1);
}

std::string joined(const std::vector<std::string>& parts, const std::string& by) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); ++i) out += (i ? by : "") + parts[i];
  return out;
}

std::vector<std::string> plus(std::vector<std::string> path, const std::string& more) {
  path.push_back(more);
  return path;
}

class DomainReader;

// Expressions: an expression node to its JSON tree. A bare name is an enum value when it is one and nothing else names it.
class Expressions {
 public:
  Expressions(const Tree& tree, const std::set<std::string>& enumValues, std::set<std::string> names, const DomainReader& reader)
      : tree_(tree), enumValues_(enumValues), names_(std::move(names)), reader_(reader) {}
  Json operator()(TSNode node) const;

 private:
  Json path(TSNode node) const {
    if (Tree::type(node) == "member") {
      Json out = path(Tree::field(node, "object"));
      out.push_back(tree_.text(Tree::field(node, "member")));
      return out;
    }
    return Json::array({tree_.text(node)});
  }
  const Tree& tree_;
  const std::set<std::string>& enumValues_;
  std::set<std::string> names_;
  const DomainReader& reader_;
};

// DomainReader: the files' traits, domains and layers, as dd-ir/0's domain document
class DomainReader {
 public:
  explicit DomainReader(const std::vector<Tree>& trees) : trees_(trees) {
    for (const Tree& tree : trees_) {
      Tree::walk(tree.root, [&](TSNode node) {
        if (Tree::type(node) == "enum") {  // its values: the names after its own, its family left out
          const TSNode fam = Tree::field(node, "family");
          const std::vector<TSNode> names = Tree::named(node, {"name"});
          for (std::size_t i = 1; i < names.size(); ++i)
            if (Tree::null(fam) || !ts_node_eq(names[i], fam)) enumValues_.insert(tree.text(names[i]));
        }
        if (Tree::type(node) == "attribute" || Tree::type(node) == "ref") names_.insert(tree.text(Tree::field(node, "name")));
      });
    }
    for (const Tree& tree : trees_) {
      for (const TSNode node : Tree::named(tree.root, {"domain"})) {
        const std::string dom = tree.text(Tree::field(node, "name"));
        std::set<std::string>& refs = domainRefs_[dom];
        Tree::walk(node, [&](TSNode e) {
          if (Tree::type(e) == "entity" || Tree::type(e) == "trait")  // a trait's refs are its entities' refs
            for (const TSNode r : Tree::named(e, {"ref"})) refs.insert(tree.text(Tree::field(r, "name")));
        });
        declare(tree, node, decls_[dom], {});
      }
    }
  }

  // resolve: a name as written to the name the IR uses, searched in the current module, then outwards to the domain's
  // root; `d:path` is another domain's, kept; a name nothing declares is kept (the engine reports it)
  std::string resolve(const std::string& text, const std::string& kind) const {
    if (!where_.first || text.find(':') != std::string::npos) return text;
    const auto found = decls_.find(*where_.first);
    if (found == decls_.end()) return text;
    const std::vector<std::string>& path = where_.second;
    for (std::size_t i = path.size() + 1; i-- > 0;) {
      std::vector<std::string> cand(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(i));
      cand.push_back(text);
      const auto hit = found->second.find(joined(cand, "."));
      if (hit != found->second.end() && hit->second == kind) return hit->first;
    }
    return text;
  }

  const std::set<std::string>& enumValues() const { return enumValues_; }

  Json document() {
    duplicates();
    Json out = Json::object();
    out["ir"] = "dd-ir/0";
    out["traits"] = Json::array();
    out["domains"] = Json::array();
    out["layers"] = Json::array();
    std::map<std::string, std::size_t> byName;  // a domain reopened in several files is one domain
    for (const Tree& tree : trees_) {
      for (const TSNode node : Tree::named(tree.root)) {
        const std::string t = Tree::type(node);
        if (t == "trait") {
          out["traits"].push_back(trait(tree, node));
        } else if (t == "domain") {
          Json part = domain(tree, node);
          const std::string name = part["name"];
          const auto at = byName.find(name);
          if (at == byName.end()) {
            byName[name] = out["domains"].size();
            out["domains"].push_back(std::move(part));
            continue;
          }
          Json& whole = out["domains"][at->second];
          for (const char* key : {"enums", "traits", "entities", "checks", "relations", "types", "codes", "severities", "renames", "predicates"}) {
            if (part.contains(key) && !part[key].empty()) {
              if (!whole.contains(key)) whole[key] = Json::array();
              for (const Json& item : part[key]) whole[key].push_back(item);
            }
          }
          for (const char* key : {"words", "notation", "palette"})
            for (const auto& [k, v] : part[key].items()) whole[key][k] = v;
          std::set<std::string> uses;
          for (const Json& u : whole["uses"]) uses.insert(u.get<std::string>());
          for (const Json& u : part["uses"]) uses.insert(u.get<std::string>());
          whole["uses"] = Json(std::vector<std::string>(uses.begin(), uses.end()));
        } else if (t == "layer") {
          out["layers"].push_back(layer(tree, node));
        }
      }
    }
    applyOrders(out);
    return out;
  }

  Expressions expressions(const Tree& tree, const std::vector<std::string>& extra = {}) const {
    std::set<std::string> names = names_;
    names.insert(extra.begin(), extra.end());
    return Expressions(tree, enumValues_, names, *this);
  }

 private:
  void declare(const Tree& tree, TSNode node, std::map<std::string, std::string>& decls, const std::vector<std::string>& path) {
    for (const TSNode item : Tree::named(node)) {
      const std::string t = Tree::type(item);
      if (t == "module") {
        declare(tree, item, decls, plus(path, tree.text(Tree::field(item, "name"))));
      } else if (t == "entity" || t == "trait" || t == "enum") {
        const TSNode n = t == "enum" ? Tree::named(item, {"name"})[0] : Tree::field(item, "name");
        decls[joined(plus(path, tree.text(n)), ".")] = t;
      }
    }
  }

  // canonical: a name declared in the current module, as the IR writes it
  std::string canonical(const std::string& name) const { return joined(plus(where_.second, name), "."); }

  static std::string place(const Tree& tree, TSNode node) {
    const TSPoint p = ts_node_start_point(node);
    return tree.path() + ":" + std::to_string(p.row + 1) + ":" + std::to_string(p.column + 1);
  }

  // apply_orders: a domain's `order` lists its entities first, in that order; the rest follow in the order read
  void applyOrders(Json& doc) const {
    std::vector<std::string> errors;
    for (Json& d : doc["domains"]) {
      const auto listed = orders_.find(d["name"].get<std::string>());
      if (listed == orders_.end() || listed->second.empty()) continue;
      std::map<std::string, Json> byName;
      for (const Json& e : d["entities"]) byName.emplace(e["name"].get<std::string>(), e);
      std::vector<std::pair<std::string, std::string>> seen;
      auto seenAt = [&seen](const std::string& n) -> const std::string* {
        for (const auto& s : seen)
          if (s.first == n) return &s.second;
        return nullptr;
      };
      for (const auto& [name, at] : listed->second) {
        if (byName.find(name) == byName.end())
          errors.push_back(at + ": order names " + name + ", which no entity of domain " + d["name"].get<std::string>() + " is");
        else if (const std::string* first = seenAt(name))
          errors.push_back(at + ": order lists " + name + " twice; first at " + *first);
        else
          seen.emplace_back(name, at);
      }
      Json entities = Json::array();
      for (const auto& s : seen) entities.push_back(byName[s.first]);
      for (const Json& e : d["entities"])
        if (!seenAt(e["name"].get<std::string>())) entities.push_back(e);
      d["entities"] = entities;
    }
    if (!errors.empty()) throw ReadError(joined(errors, "\n"));
  }

  // duplicates: a name declared twice (in one file or across the files) is reported at both places
  void duplicates() const {
    std::map<std::string, std::string> seen;
    std::vector<std::string> errors;
    auto declareAt = [&](const std::string& key, const std::string& what, const Tree& tree, TSNode node) {
      const auto found = seen.find(key);
      if (found != seen.end()) {
        errors.push_back(place(tree, node) + ": duplicate " + what + "; first declared at " + found->second);
        errors.push_back(found->second + ": " + what + " declared again at " + place(tree, node));
      } else {
        seen[key] = place(tree, node);
      }
    };
    for (const Tree& tree : trees_) {
      for (const TSNode node : Tree::named(tree.root)) {
        const std::string t = Tree::type(node);
        if (t == "trait" || t == "layer") {
          const std::string n = tree.text(Tree::field(node, "name"));
          declareAt(t + "\x1f" + n, t + " " + n, tree, Tree::field(node, "name"));
        } else if (t == "domain") {
          const std::string dom = tree.text(Tree::field(node, "name"));
          std::function<void(TSNode, const std::vector<std::string>&)> walk = [&](TSNode scope, const std::vector<std::string>& path) {
            for (const TSNode item : Tree::named(scope)) {
              const std::string it = Tree::type(item);
              if (it == "module") {
                walk(item, plus(path, tree.text(Tree::field(item, "name"))));
              } else if (it == "enum" || it == "trait" || it == "entity") {
                const TSNode nameNode = it == "enum" ? Tree::named(item, {"name"})[0] : Tree::field(item, "name");
                const std::string n = joined(plus(path, tree.text(nameNode)), ".");
                declareAt(dom + "\x1f" + it + "\x1f" + n, it + " " + n + " in domain " + dom, tree, nameNode);
              } else if (it == "words" || it == "notation" || it == "palette") {
                for (const TSNode e : Tree::named(item)) {
                  const TSNode k = Tree::field(e, "key");
                  if (Tree::null(k)) continue;
                  const std::string kt = tree.text(k);
                  const std::string n = joined(plus(path, kt.substr(0, kt.size() - 1)), ".");
                  declareAt(dom + "\x1f" + it + "\x1f" + n, it + " entry " + n + " in domain " + dom, tree, k);
                }
              }
            }
          };
          walk(node, {});
        }
      }
    }
    if (!errors.empty()) throw ReadError(joined(errors, "\n"));
  }

  Json enumOf(const Tree& tree, TSNode node) const {
    const TSNode fam = Tree::field(node, "family");
    std::vector<TSNode> names;
    for (const TSNode n : Tree::named(node, {"name"}))
      if (Tree::null(fam) || !ts_node_eq(n, fam)) names.push_back(n);
    Json out = Json::object();
    out["name"] = tree.text(names[0]);
    out["values"] = Json::array();
    for (std::size_t i = 1; i < names.size(); ++i) out["values"].push_back(tree.text(names[i]));
    if (!Tree::null(fam)) out["family"] = tree.text(fam);  // PROVISIONAL: its field type family
    return out;
  }

  Json trait(const Tree& tree, TSNode node) const {
    Json out = Json::object();
    out["name"] = tree.text(Tree::field(node, "name"));
    out["enums"] = Json::array();
    for (const TSNode n : Tree::named(node, {"enum"})) out["enums"].push_back(enumOf(tree, n));
    out["attributes"] = Json::array();
    for (const TSNode n : Tree::named(node, {"attribute"})) out["attributes"].push_back(attribute(tree, n));
    // a trait's refs: declared once, on the trait; every entity using it has them (an inverse gathers all)
    const std::vector<TSNode> refs = Tree::named(node, {"ref"});
    if (!refs.empty()) {
      out["refs"] = Json::array();
      for (const TSNode n : refs) out["refs"].push_back(ref(tree, n));
    }
    out["transitions"] = Json::array();
    for (const TSNode n : Tree::named(node, {"transitions"})) out["transitions"].push_back(transitions(tree, n));
    out["rules"] = Json::array();
    for (const TSNode n : Tree::named(node, {"rule"})) out["rules"].push_back(rule(tree, n, "", 1));
    return out;
  }

  Json transitions(const Tree& tree, TSNode node) const {
    Json edges = Json::array();
    for (const TSNode chain : Tree::named(node, {"chain"})) {
      const std::vector<TSNode> states = Tree::named(chain, {"name"});
      for (std::size_t i = 0; i + 1 < states.size(); ++i) edges.push_back(Json::array({tree.text(states[i]), tree.text(states[i + 1])}));
    }
    Json out = Json::object();
    out["attribute"] = tree.text(Tree::field(node, "attribute"));
    out["edges"] = edges;
    return out;
  }

  // type: the type as the IR writes it, and whether it is optional
  std::pair<Json, bool> type(const Tree& tree, TSNode node, const std::set<std::string>& enums) const {
    const std::string name = tree.text(Tree::field(node, "name"));
    const std::vector<TSNode> args = Tree::named(node, {"type"});
    Json text;
    if (!args.empty()) {
      std::vector<std::string> parts;
      for (const TSNode a : args) parts.push_back(typeText(tree, a));
      text = name + "<" + joined(parts, ", ") + ">";
    } else if (resolve(name, "enum") != name) {
      text = Json::object({{"enum", resolve(name, "enum")}});  // an enum of a module, by its name through the modules
    } else if (enums.count(name)) {
      text = Json::object({{"enum", name}});
    } else {
      text = name;
    }
    return {text, !Tree::null(Tree::field(node, "optional"))};
  }

  std::string typeText(const Tree& tree, TSNode node) const {
    const std::vector<TSNode> args = Tree::named(node, {"type"});
    std::string name = tree.text(Tree::field(node, "name"));
    if (args.empty()) return name;
    std::vector<std::string> parts;
    for (const TSNode a : args) parts.push_back(typeText(tree, a));
    return name + "<" + joined(parts, ", ") + ">";
  }

 public:
  static Json literal(const Tree& tree, TSNode node) {
    const std::string t = Tree::type(node);
    if (t == "string") return stringValue(tree, node);
    if (t == "number") return numberValue(tree, node);
    if (t == "boolean") return tree.text(node) == "true";
    return tree.text(node);
  }

 private:
  Json rulesOf(const Tree& tree, TSNode node, const std::string& owner) const {
    Json out = Json::array();
    const std::vector<TSNode> block = Tree::named(node, {"rule_block"});
    if (block.empty()) return out;
    int index = 0;
    for (const TSNode r : Tree::named(block[0], {"rule"})) out.push_back(rule(tree, r, owner, ++index));
    return out;
  }

  Json rule(const Tree& tree, TSNode node, const std::string& owner, int index) const {
    const Expressions exprs = expressions(tree);
    Json expr;
    if (!Tree::null(Tree::field(node, "when")))
      expr = Json::object({{"op", "implies"}, {"l", exprs(Tree::field(node, "when"))}, {"r", exprs(Tree::field(node, "then"))}});
    else
      expr = exprs(Tree::field(node, "expression"));
    Json out = Json::object();
    if (!Tree::null(Tree::field(node, "name")))
      out["name"] = tree.text(Tree::field(node, "name"));
    else if (expr.contains("call"))
      out["name"] = expr["call"];  // an unnamed rule that is a call is named after it: no-cycle(refines)
    else
      out["name"] = owner.empty() ? "rule-" + std::to_string(index) : owner + "-" + std::to_string(index);
    out["severity"] = Tree::null(Tree::field(node, "severity")) ? std::string("error") : tree.text(Tree::field(node, "severity"));
    out["expr"] = expr;
    if (!Tree::null(Tree::field(node, "message"))) out["message"] = stringValue(tree, Tree::field(node, "message"));
    return out;
  }

  Json attribute(const Tree& tree, TSNode node) const {
    const std::string name = tree.text(Tree::field(node, "name"));
    const auto [kind, optional] = type(tree, Tree::field(node, "type"), enumNames());
    Json out = Json::object();
    out["name"] = name;
    out["type"] = kind;
    out["optional"] = optional;
    std::set<std::string> mods;
    for (const TSNode m : Tree::fields(node, "modifier")) mods.insert(tree.text(m));
    if (mods.count("syntax") || mods.count("derived")) out["source"] = mods.count("syntax") ? "syntax" : "derived";  // PROVISIONAL
    if (mods.count("identity")) out["identity"] = true;
    if (!Tree::null(Tree::field(node, "meaning"))) out["meaning"] = doc(tree, Tree::field(node, "meaning"));
    const TSNode d = Tree::field(node, "default");
    if (!Tree::null(d)) {
      if (Tree::type(d) == "list") {  // `= []` or `= [a, b]`: a collection's default, its members literals
        Json list = Json::array();
        for (const TSNode c : Tree::kids(d)) list.push_back(literal(tree, c));
        out["default"] = list;
      } else if (Tree::type(d) == "map") {  // `= {}` or `= { a: 1 }`
        Json map = Json::object();
        const std::vector<TSNode> keys = Tree::fields(d, "key");
        const std::vector<TSNode> values = Tree::fields(d, "value");
        for (std::size_t i = 0; i < keys.size() && i < values.size(); ++i) map[keyName(tree, keys[i])] = literal(tree, values[i]);
        out["default"] = map;
      } else {
        out["default"] = literal(tree, d);
      }
    }
    out["rules"] = rulesOf(tree, node, name);
    return out;
  }

  // enum_names: every enum's own name, over all the files
  std::set<std::string> enumNames() const {
    std::set<std::string> names;
    for (const Tree& tree : trees_)
      Tree::walk(tree.root, [&](TSNode node) {
        if (Tree::type(node) == "enum") names.insert(tree.text(Tree::named(node, {"name"})[0]));
      });
    return names;
  }

  Json ref(const Tree& tree, TSNode node) const {
    const TSNode mult = Tree::field(node, "multiplicity");
    const Json lo = numberValue(tree, Tree::field(mult, "min"));
    const TSNode hiNode = Tree::field(mult, "max");
    const Json hi = Tree::null(hiNode) ? lo : (tree.text(hiNode) == "*" ? Json(nullptr) : numberValue(tree, hiNode));
    Json out = Json::object();
    out["name"] = tree.text(Tree::field(node, "name"));
    out["target"] = target(tree, Tree::field(node, "target"));
    out["min"] = lo;
    out["max"] = hi;
    out["base"] = Tree::null(Tree::field(node, "base")) ? std::string("about") : tree.text(Tree::field(node, "base"));
    if (!Tree::null(Tree::field(node, "inverse"))) out["inverse"] = tree.text(Tree::field(node, "inverse"));
    if (!Tree::null(Tree::field(node, "meaning"))) out["meaning"] = doc(tree, Tree::field(node, "meaning"));
    out["rules"] = rulesOf(tree, node, out["name"].get<std::string>());
    return out;
  }

  // target: an entity or a trait by its name through the modules; a union a list of them (PROVISIONAL); `*` any kind
  Json target(const Tree& tree, TSNode node) const {
    if (Tree::type(node) == "any_kind") return "*";
    if (Tree::type(node) == "union") {
      Json out = Json::array();
      for (const TSNode n : Tree::kids(node)) out.push_back(target(tree, n));
      return out;
    }
    const std::string text = tree.text(node);
    const std::string hit = resolve(text, "entity");
    return hit != text ? hit : resolve(text, "trait");
  }

  // doc: a meaning, its strings joined as written one after the other
  static std::string doc(const Tree& tree, TSNode node) {
    std::string out;
    for (const TSNode s : Tree::named(node, {"string"})) out += stringValue(tree, s);
    return out;
  }

  Json entity(const Tree& tree, TSNode node) const {
    Json out = Json::object();
    out["name"] = canonical(tree.text(Tree::field(node, "name")));
    out["parent"] = Tree::null(Tree::field(node, "base")) ? std::string("static") : resolve(tree.text(Tree::field(node, "base")), "entity");
    out["traits"] = Json::array();
    for (const TSNode t : Tree::named(node, {"uses_trait"})) out["traits"].push_back(resolve(tree.text(Tree::field(t, "trait")), "trait"));
    if (!where_.second.empty()) out["module"] = where_.second;  // the modules it sits in, outermost first
    if (!Tree::null(Tree::field(node, "top"))) out["top"] = true;  // PROVISIONAL
    if (!Tree::null(Tree::field(node, "meaning"))) out["meaning"] = doc(tree, Tree::field(node, "meaning"));
    const std::vector<TSNode> pattern = Tree::named(node, {"name_rule"});
    if (!pattern.empty()) out["name_pattern"] = stringValue(tree, Tree::field(pattern[0], "pattern"));
    out["attributes"] = Json::array();
    for (const TSNode n : Tree::named(node, {"attribute"})) out["attributes"].push_back(attribute(tree, n));
    out["refs"] = Json::array();
    for (const TSNode n : Tree::named(node, {"ref"})) out["refs"].push_back(ref(tree, n));
    out["rules"] = Json::array();
    const std::string name = out["name"];
    for (const TSNode n : Tree::named(node, {"rule"})) out["rules"].push_back(rule(tree, n, name, 1));
    return out;
  }

  Json check(const Tree& tree, TSNode node) const {
    Json bindings = Json::array();
    std::vector<std::string> vars;
    for (const TSNode b : Tree::named(node)) {
      const std::string t = Tree::type(b);
      Json binding = Json::object();
      if (t == "binding") {
        binding["var"] = tree.text(Tree::field(b, "variable"));
        binding["entity"] = resolve(tree.text(Tree::field(b, "kind")), "entity");
      } else if (t == "group_binding") {  // each group of a kind's instances by a key, members in instance order
        const std::string member = tree.text(Tree::field(b, "member"));
        const Expressions keyx = expressions(tree, plus(vars, member));
        binding["var"] = tree.text(Tree::field(b, "variable"));
        Json groups = Json::object();
        groups["entity"] = resolve(tree.text(Tree::field(b, "kind")), "entity");
        groups["member"] = member;
        groups["by"] = keyx(Tree::field(b, "key"));
        binding["groups"] = groups;
      } else if (t == "cycle_binding") {  // each cycle of a ref over a kind, as its closed path
        binding["var"] = tree.text(Tree::field(b, "variable"));
        Json cycles = Json::object();
        cycles["entity"] = resolve(tree.text(Tree::field(b, "kind")), "entity");
        cycles["ref"] = tree.text(Tree::field(b, "ref"));
        binding["cycles"] = cycles;
      } else if (t == "element_binding") {  // its collection reads the variables bound before it
        const Expressions seen = expressions(tree, vars);
        binding["var"] = tree.text(Tree::field(b, "variable"));
        binding["in"] = seen(Tree::field(b, "collection"));
      } else {
        continue;
      }
      vars.push_back(binding["var"]);
      bindings.push_back(binding);
    }
    const Expressions exprs = expressions(tree, vars);
    Json out = Json::object();
    out["code"] = tree.text(Tree::field(node, "code"));
    out["severity"] = tree.text(Tree::field(node, "severity"));
    out["for"] = bindings;
    if (!Tree::null(Tree::field(node, "where"))) out["where"] = exprs(Tree::field(node, "where"));
    if (!Tree::null(Tree::field(node, "quantifier")))  // none: every binding that passes where is a finding
      out["assert"] = Json::object({{"mode", tree.text(Tree::field(node, "quantifier"))}, {"expr", exprs(Tree::field(node, "condition"))}});
    if (!Tree::null(Tree::field(node, "subject"))) out["subject"] = exprs(Tree::field(node, "subject"));  // PROVISIONAL
    const std::vector<TSNode> entries = Tree::named(node, {"value_entry"});
    if (!entries.empty()) {  // values { name: expr }: placeholders for the message
      Json values = Json::object();
      for (const TSNode v : entries) values[keyName(tree, Tree::field(v, "key"))] = exprs(Tree::field(v, "value"));
      out["values"] = values;
    }
    if (!Tree::null(Tree::field(node, "message"))) out["message"] = stringValue(tree, Tree::field(node, "message"));
    if (!Tree::null(Tree::field(node, "fix"))) out["fix"] = stringValue(tree, Tree::field(node, "fix"));
    return out;
  }

  Json domain(const Tree& tree, TSNode node) {
    const std::string name = tree.text(Tree::field(node, "name"));
    const std::set<std::string>& refs = domainRefs_[name];
    Json out = Json::object();
    out["name"] = name;
    out["uses"] = Json::array();
    for (const char* key : {"enums", "traits", "entities", "checks"}) out[key] = Json::array();
    for (const char* key : {"words", "notation", "palette"}) out[key] = Json::object();
    for (const char* key : {"relations", "types", "codes", "severities"}) out[key] = Json::array();
    where_ = {name, {}};
    items(tree, node, out, refs, {});
    where_ = {std::nullopt, {}};
    for (const char* key : {"relations", "types", "codes", "severities"})  // PROVISIONAL: only written when declared
      if (out[key].empty()) out.erase(key);
    // the other domains it names, by the qualified names written in it
    std::set<std::string> foreign;
    Tree::walk(node, [&](TSNode n) {
      if (Tree::type(n) == "qualified_name") {
        const std::string q = tree.text(n);
        foreign.insert(q.substr(0, q.find(':')));
      }
    });
    foreign.erase(name);
    out["uses"] = Json(std::vector<std::string>(foreign.begin(), foreign.end()));
    return out;
  }

  // items: a domain's or a module's items, in the order written; a module's go in with its path
  void items(const Tree& tree, TSNode node, Json& out, const std::set<std::string>& refs, const std::vector<std::string>& path) {
    for (const TSNode item : Tree::named(node)) {
      where_ = {out["name"].get<std::string>(), path};
      const std::string t = Tree::type(item);
      if (t == "module") {
        items(tree, item, out, refs, plus(path, tree.text(Tree::field(item, "name"))));
      } else if (t == "entity") {
        out["entities"].push_back(entity(tree, item));
      } else if (t == "enum") {
        Json e = enumOf(tree, item);
        e["name"] = canonical(e["name"].get<std::string>());
        out["enums"].push_back(e);
      } else if (t == "trait") {
        Json tr = trait(tree, item);
        tr["name"] = canonical(tr["name"].get<std::string>());
        out["traits"].push_back(tr);
      } else if (t == "check") {
        out["checks"].push_back(check(tree, item));
      } else if (t == "relation") {
        out["relations"].push_back(relation(tree, item, true));
      } else if (t == "type_alias") {
        Json ty = Json::object();
        ty["name"] = tree.text(Tree::field(item, "name"));
        ty["base"] = typeText(tree, Tree::field(item, "base"));
        out["types"].push_back(ty);
      } else if (t == "rename") {
        if (!out.contains("renames")) out["renames"] = Json::array();
        Json r = Json::object();
        r["core"] = tree.text(Tree::field(item, "core"));
        r["code"] = tree.text(Tree::field(item, "code"));
        r["severity"] = tree.text(Tree::field(item, "severity"));
        out["renames"].push_back(r);
      } else if (t == "predicate") {
        Json params = Json::array();
        std::vector<std::string> vars;
        for (const TSNode b : Tree::named(item, {"binding"})) {
          Json p = Json::object();
          p["var"] = tree.text(Tree::field(b, "variable"));
          p["entity"] = resolve(tree.text(Tree::field(b, "kind")), "entity");
          vars.push_back(p["var"]);
          params.push_back(p);
        }
        const Expressions ex = expressions(tree, vars);
        if (!out.contains("predicates")) out["predicates"] = Json::array();
        Json pr = Json::object();
        pr["name"] = tree.text(Tree::field(item, "name"));
        pr["params"] = params;
        pr["expr"] = ex(Tree::field(item, "expression"));
        out["predicates"].push_back(pr);
      } else if (t == "severity_row") {
        std::set<std::string> flags;
        for (const TSNode x : Tree::fields(item, "flag")) flags.insert(tree.text(x));
        Json s = Json::object();
        s["name"] = tree.text(Tree::field(item, "name"));
        s["fails"] = flags.count("fails") > 0;
        s["kept_apart"] = flags.count("kept-apart") > 0;
        s["editor"] = tree.text(Tree::field(item, "editor"));
        out["severities"].push_back(s);
      } else if (t == "order") {
        for (const TSNode n : Tree::kids(item)) orders_[out["name"].get<std::string>()].emplace_back(resolve(tree.text(n), "entity"), place(tree, n));
      } else if (t == "code") {
        Json c = Json::object();
        c["code"] = tree.text(Tree::field(item, "code"));
        c["severity"] = tree.text(Tree::field(item, "severity"));
        if (!Tree::null(Tree::field(item, "meaning"))) c["meaning"] = doc(tree, Tree::field(item, "meaning"));
        if (!Tree::null(Tree::field(item, "fix"))) c["fix"] = doc(tree, Tree::field(item, "fix"));
        out["codes"].push_back(c);
      } else if (t == "words") {
        for (const TSNode e : Tree::named(item, {"word_entry"})) out["words"][key(tree, e)] = stringValue(tree, Tree::field(e, "text"));
      } else if (t == "notation") {
        for (const TSNode e : Tree::named(item, {"notation_entry"})) {
          const std::string k = keyName(tree, Tree::field(e, "key"));
          const std::string shape = tree.text(Tree::field(e, "shape"));
          std::vector<std::string> flags{shape};
          for (const TSNode x : Tree::named(e, {"flag"})) flags.push_back(tree.text(x));
          const bool isRef = refs.count(k) > 0;
          Json entry = Json::object();
          if (isRef)
            entry["line"] = joined(flags, "-");
          else
            entry["shape"] = shape;
          for (const TSNode badge : Tree::named(e, {"badge"})) entry["badge"] = stringValue(tree, Tree::field(badge, "text"));
          for (const TSNode tip : Tree::named(e, {"tip"})) entry["tip"] = tree.text(Tree::field(tip, "style"));
          out["notation"][isRef ? k : resolve(k, "entity")] = entry;
        }
      } else if (t == "palette") {
        for (const TSNode e : Tree::named(item, {"palette_entry"})) out["palette"][key(tree, e)] = tree.text(Tree::field(e, "colour"));
      }
    }
  }

  // key: a words or palette key, an entity's name through the modules, or as written
  std::string key(const Tree& tree, TSNode entry) const { return resolve(keyName(tree, Tree::field(entry, "key")), "entity"); }

  // relation: a relation of a layer or (PROVISIONAL) of a domain; an end with no cardinality leaves `many` out
  Json relation(const Tree& tree, TSNode r, bool ownBase) const {
    std::map<std::string, Json> ends;
    for (const TSNode e : Tree::named(r, {"relation_end"})) {
      Json end = Json::object();
      end["entity"] = target(tree, Tree::field(e, "kind"));
      if (!Tree::null(Tree::field(e, "cardinality"))) end["many"] = tree.text(Tree::field(e, "cardinality")) == "many";
      ends[tree.text(Tree::field(e, "side"))] = end;
    }
    const std::string name = tree.text(Tree::field(r, "name"));
    Json out = Json::object();
    out["name"] = name;
    out["base"] = !Tree::null(Tree::field(r, "base")) ? tree.text(Tree::field(r, "base")) : (ownBase ? name : std::string("about"));
    if (!Tree::null(Tree::field(r, "meaning"))) out["meaning"] = doc(tree, Tree::field(r, "meaning"));
    if (!ends.empty()) {
      out["from"] = ends["from"];
      out["to"] = ends["to"];
    }
    return out;
  }

  Json layer(const Tree& tree, TSNode node) const {
    const std::vector<TSNode> names = Tree::named(node, {"name"});
    Json out = Json::object();
    out["name"] = tree.text(names[0]);
    out["uses"] = Json::array();
    for (std::size_t i = 1; i < names.size(); ++i) out["uses"].push_back(tree.text(names[i]));
    out["relations"] = Json::array();
    for (const TSNode r : Tree::named(node, {"relation"})) out["relations"].push_back(relation(tree, r, false));
    return out;
  }

  const std::vector<Tree>& trees_;
  std::set<std::string> enumValues_;
  std::set<std::string> names_{"name"};
  std::map<std::string, std::set<std::string>> domainRefs_;
  std::map<std::string, std::map<std::string, std::string>> decls_;
  std::pair<std::optional<std::string>, std::vector<std::string>> where_{std::nullopt, {}};
  std::map<std::string, std::vector<std::pair<std::string, std::string>>> orders_;
};

Json Expressions::operator()(TSNode node) const {
  const std::string t = Tree::type(node);
  auto f = [&node](const char* name) { return Tree::field(node, name); };
  if (t == "implies" || t == "or" || t == "and") return Json::object({{"op", t}, {"l", (*this)(f("left"))}, {"r", (*this)(f("right"))}});
  if (t == "not") return Json::object({{"op", "not"}, {"e", (*this)(f("operand"))}});
  if (t == "comparison") {
    const std::string op = tree_.text(f("operator"));
    if (op == "matches") return Json::object({{"call", "matches"}, {"args", Json::array({(*this)(f("left")), (*this)(f("right"))})}});
    return Json::object({{"op", op}, {"l", (*this)(f("left"))}, {"r", (*this)(f("right"))}});
  }
  if (t == "call") {
    const TSNode fn = f("function");
    Json args = Json::array();
    for (const TSNode a : Tree::kids(node))
      if (!ts_node_eq(a, fn)) args.push_back((*this)(a));
    return Json::object({{"call", tree_.text(fn)}, {"args", args}});
  }
  if (t == "member") return Json::object({{"path", path(node)}});
  if (t == "any" || t == "all") {
    const std::string var = tree_.text(f("variable"));
    Json out = Json::object();
    if (!Tree::null(f("collection"))) {  // some (every) member of a collection
      out["quant"] = t;
      out["in"] = (*this)(f("collection"));
      out["var"] = var;
    } else {
      out["quant"] = t;
      out["entity"] = reader_.resolve(tree_.text(f("kind")), "entity");
      out["var"] = var;
    }
    if (!Tree::null(f("where"))) {
      std::set<std::string> inner = names_;
      inner.insert(var);
      out["where"] = Expressions(tree_, enumValues_, inner, reader_)(f("where"));
    }
    return out;
  }
  if (t == "list") {  // ["status"]: a list literal
    Json lit = Json::array();
    for (const TSNode c : Tree::kids(node)) lit.push_back((*this)(c)["lit"]);
    return Json::object({{"lit", lit}});
  }
  if (t == "parenthesized") return (*this)(Tree::kids(node)[0]);
  if (t == "string") return Json::object({{"lit", stringValue(tree_, node)}});
  if (t == "number") return Json::object({{"lit", numberValue(tree_, node)}});
  if (t == "boolean") return Json::object({{"lit", tree_.text(node) == "true"}});
  if (t == "name") {
    const std::string name = tree_.text(node);
    if (enumValues_.count(name) && !names_.count(name)) return Json::object({{"enum", name}});
    return Json::object({{"path", Json::array({name})}});
  }
  throw ReadError("no expression " + t);
}

// Tree's syntax error: the first error node, as the PoC's reader finds it (_first_error)
TSNode firstError(TSNode node) {
  if (ts_node_is_error(node) || ts_node_is_missing(node)) return node;
  const std::uint32_t n = ts_node_child_count(node);
  for (std::uint32_t i = 0; i < n; ++i) {
    const TSNode c = ts_node_child(node, i);
    if (ts_node_has_error(c) || ts_node_is_missing(c)) return firstError(c);
  }
  return node;
}

}  // namespace

std::vector<std::string> Reader::files(const std::vector<std::string>& named) {
  std::vector<std::string> out;
  for (const std::string& a : named) {
    if (!std::filesystem::is_directory(a)) {
      out.push_back(a);
      continue;
    }
    std::vector<std::string> found;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(a))
      if (entry.is_regular_file() && entry.path().extension() == ".dd") found.push_back(entry.path().generic_string());
    std::sort(found.begin(), found.end());
    out.insert(out.end(), found.begin(), found.end());
  }
  return out;
}

Json Reader::document(const std::vector<std::string>& paths) {
  drift::core::parse::Parser parser(DdLanguage::language());
  std::vector<std::pair<std::string, std::string>> texts;
  for (const std::string& path : paths) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw ReadError(path + ": cannot be read");
    std::ostringstream text;
    text << in.rdbuf();
    texts.emplace_back(path, text.str());
  }
  const std::vector<ParsedFile> parsed = parser.parseAll(texts);
  std::vector<Tree> trees;
  for (const ParsedFile& file : parsed) {
    const TSNode root = ts_tree_root_node(file.tree.get());
    if (file.hasEncodingError) throw ReadError(file.path + ":" + std::to_string(file.errorLine) + ":" + std::to_string(file.errorColumn) + ": not UTF-8");
    if (ts_node_has_error(root)) {
      const TSPoint p = ts_node_start_point(firstError(root));
      throw ReadError(file.path + ":" + std::to_string(p.row + 1) + ":" + std::to_string(p.column + 1) + ": syntax error");
    }
    trees.push_back({&file, root});
  }
  return DomainReader(trees).document();
}

std::string Reader::written(const Json& document) { return document.dump(2, ' ', false) + "\n"; }

}  // namespace dd
}  // namespace drift
