#include "drift/dd/DrawnReader.hpp"

#include <cctype>
#include <map>
#include <vector>

#include "drift/core/scene/StyleSheet.hpp"
#include "drift/core/viewer/ViewerPalette.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

namespace {

const std::set<std::string> kColours = {"accent", "fill", "stroke", "text"};
const std::set<std::string> kFlags = {"italic", "bold", "dim"};

bool literal(const std::string& v) {  // #rrggbb, as driftcore REQ-01741-1 writes a colour
  if (v.size() != 7 || v[0] != '#') return false;
  for (std::size_t i = 1; i < v.size(); ++i)
    if (!std::isxdigit(static_cast<unsigned char>(v[i]))) return false;
  return true;
}

}  // namespace

const std::set<std::string>& DrawnReader::keys() {
  // the properties of driftcore's rule language a domain gives the nodes of its kinds: no hidden, no selector
  static const std::set<std::string> keys = {"letter", "chip", "accent", "fill", "stroke", "text", "italic", "bold", "dim", "dash", "layout"};
  return keys;
}

const std::set<std::string>& DrawnReader::tokens() {
  static const std::set<std::string> tokens = [] {
    std::set<std::string> out;
    // pages() gives its map by value: kept here, as a range-for over .at() of the temporary would read it destroyed
    const auto pages = drift::core::viewer::ViewerPalette::pages();
    for (const auto& token : pages.at("viewer")) out.insert(token.name);
    return out;
  }();
  return tokens;
}

Json DrawnReader::block(const SyntaxTree& tree, TSNode entity, const std::string& name) {
  const std::vector<TSNode> blocks = SyntaxTree::named(entity, {"drawn"});
  if (blocks.empty()) return Json();
  if (blocks.size() > 1)
    throw ReadError(tree.place(blocks[1]) + ": drawn: " + name + " is drawn already at line " +
                    std::to_string(ts_node_start_point(blocks[0]).row + 1) + ": an entity writes one drawn block");
  Json out = Json::object();
  std::map<std::string, std::uint32_t> written;
  for (const TSNode f : SyntaxTree::named(blocks[0], {"field"})) {
    const std::string key = tree.key(SyntaxTree::field(f, "key"));
    const std::uint32_t line = ts_node_start_point(f).row + 1;
    if (!keys().count(key))
      throw ReadError(tree.place(f) + ": drawn: there is no property '" + key +
                      "' a domain gives its kinds: letter, chip, accent, fill, stroke, text, italic, bold, dim, dash, layout");
    if (written.count(key))
      throw ReadError(tree.place(f) + ": drawn: " + key + " is written already at line " + std::to_string(written[key]));
    written[key] = line;
    const Json value = field(tree, f, key);
    check(tree, f, name, key, value);
    out[key] = value;
  }
  out["location"] = tree.location(blocks[0]);
  return out;
}

Json DrawnReader::field(const SyntaxTree& tree, TSNode f, const std::string& key) {
  const TSNode v = SyntaxTree::field(f, "value");
  const std::string type = SyntaxTree::type(v);
  const auto refuse = [&](const std::string& why) { throw ReadError(tree.place(f) + ": drawn: " + key + " " + why); };
  if (kColours.count(key)) {
    if (type == "name") {
      const std::string token = tree.text(v);
      if (!tokens().count(token)) refuse("takes a token of the viewer's palette or \"#rrggbb\": '" + token + "' is no token of the palette");
      return token;
    }
    if (type == "string") {
      const std::string written = tree.string(v);
      if (tokens().count(written)) refuse("takes a token written as a name, " + written + ", not as a string");
      if (!literal(written)) refuse("takes a token of the viewer's palette or \"#rrggbb\", not \"" + written + "\"");
      return written;
    }
    refuse("takes a token of the viewer's palette, written as a name, or \"#rrggbb\", written as a string");
  }
  if (kFlags.count(key)) {
    if (type != "boolean") refuse("takes true or false");
    return tree.text(v) == "true";
  }
  if (key == "dash") {
    if (type != "list") refuse("takes a list of numbers, [5, 4]");
    Json out = Json::array();
    for (const TSNode n : SyntaxTree::kids(v)) {
      if (SyntaxTree::type(n) != "number") refuse("takes a list of numbers, [5, 4]");
      out.push_back(tree.text(n));
    }
    return out;
  }
  if (type == "name") return tree.text(v);  // letter, chip, layout
  if (type == "string") return tree.string(v);
  refuse("takes a name or a string");
  return Json();
}

std::string DrawnReader::ruleValue(const Json& value) {
  if (value.is_boolean()) return value.get<bool>() ? "yes" : "no";
  if (value.is_array()) {
    std::string out;
    for (const Json& n : value) out += (out.empty() ? "" : " ") + n.get<std::string>();
    return out;
  }
  const std::string text = value.get<std::string>();
  return text.find_first_of(" ,") == std::string::npos ? text : "\"" + text + "\"";
}

// the field as driftcore reads a rule of a tool's layer: what it cannot read refuses the domain at the field's line
void DrawnReader::check(const SyntaxTree& tree, TSNode f, const std::string& entity, const std::string& key, const Json& value) {
  const std::string word = entity.substr(entity.rfind('.') == std::string::npos ? 0 : entity.rfind('.') + 1);
  const drift::core::scene::StyleSource source{drift::core::scene::StyleLayer::Tool, tree.source(),
                                               static_cast<int>(ts_node_start_point(f).row + 1),
                                               "kind " + word + ": " + key + " " + ruleValue(value) + "\n"};
  const drift::core::scene::StyleSheet sheet({source});
  if (!sheet.problems().empty()) throw ReadError(tree.place(f) + ": drawn: " + sheet.problems().front().message);
}

}  // namespace dd
}  // namespace drift
