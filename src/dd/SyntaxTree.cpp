#include "drift/dd/SyntaxTree.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <unordered_map>

#include "drift/dd/DdLanguage.hpp"

namespace drift {
namespace dd {

SyntaxTree::SyntaxTree(const drift::core::parse::ParsedFile& file) : file_(&file), root_(ts_tree_root_node(file.tree.get())) {}

std::string SyntaxTree::text(TSNode node) const {
  const std::uint32_t start = ts_node_start_byte(node);
  return file_->text.substr(start, ts_node_end_byte(node) - start);
}

std::string SyntaxTree::place(TSNode node) const {
  const TSPoint p = ts_node_start_point(node);
  return path() + ":" + std::to_string(p.row + 1) + ":" + std::to_string(p.column + 1);
}

Json SyntaxTree::location(TSNode node) const {
  return Json::object({{"file", source()},
                       {"line", ts_node_start_point(node).row + 1},
                       {"end_line", ts_node_end_point(node).row + 1}});
}

std::string SyntaxTree::string(TSNode node) const {
  const std::string written = text(node);
  const std::string raw = written.substr(1, written.size() - 2);
  std::string out;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const bool escaped = raw[i] == '\\' && i + 1 < raw.size() && (raw[i + 1] == '"' || raw[i + 1] == '\\');
    if (escaped) ++i;
    out += raw[i];
  }
  return out;
}

Json SyntaxTree::number(TSNode node) const {
  const std::string written = text(node);
  if (written.find('.') != std::string::npos) return std::stod(written);
  return std::stoll(written);
}

std::string SyntaxTree::key(TSNode node) const {
  const std::string written = text(node);
  return written.substr(0, written.size() - 1);
}

Json SyntaxTree::literal(TSNode node) const {
  const std::string t = type(node);
  if (t == "string") return string(node);
  if (t == "number") return number(node);
  if (t == "boolean") return text(node) == "true";
  return text(node);
}

std::string SyntaxTree::meaning(TSNode node) const {
  std::string out;
  for (const TSNode s : named(node, {"string"})) out += string(s);
  return out;
}

std::vector<TSNode> SyntaxTree::named(TSNode node, std::initializer_list<const char*> types) {
  std::vector<TSNode> out;
  const std::uint32_t count = ts_node_named_child_count(node);
  for (std::uint32_t i = 0; i < count; ++i) {
    const TSNode child = ts_node_named_child(node, i);
    const char* t = ts_node_type(child);  // compared where it is: a text of it a child is what reading a domain costs most
    if (types.size() == 0 || std::any_of(types.begin(), types.end(), [t](const char* wanted) { return std::strcmp(t, wanted) == 0; }))
      out.push_back(child);
  }
  return out;
}

std::vector<TSNode> SyntaxTree::kids(TSNode node) {
  std::vector<TSNode> out;
  for (const TSNode child : named(node))
    if (type(child) != "comment") out.push_back(child);
  return out;
}

TSNode SyntaxTree::field(TSNode node, const char* name) {
  // the grammar's fields by their names, once: tree-sitter looks for a name among all of them at each call (DS-1379)
  static const std::unordered_map<std::string_view, TSFieldId> kIds = [] {
    std::unordered_map<std::string_view, TSFieldId> ids;
    const TSLanguage* grammar = DdLanguage::language()->grammar;
    for (std::uint32_t id = 1; id <= ts_language_field_count(grammar); ++id)
      ids.emplace(ts_language_field_name_for_id(grammar, static_cast<TSFieldId>(id)), static_cast<TSFieldId>(id));
    return ids;
  }();
  const auto id = kIds.find(name);
  return id == kIds.end() ? TSNode{} : ts_node_child_by_field_id(node, id->second);
}

std::vector<TSNode> SyntaxTree::fields(TSNode node, const char* name) {
  std::vector<TSNode> out;
  TSTreeCursor cursor = ts_tree_cursor_new(node);
  bool more = ts_tree_cursor_goto_first_child(&cursor);
  while (more) {
    const char* at = ts_tree_cursor_current_field_name(&cursor);
    if (at != nullptr && std::strcmp(at, name) == 0) out.push_back(ts_tree_cursor_current_node(&cursor));
    more = ts_tree_cursor_goto_next_sibling(&cursor);
  }
  ts_tree_cursor_delete(&cursor);
  return out;
}

void SyntaxTree::walk(TSNode node, const std::function<void(TSNode)>& visit) {
  visit(node);
  const std::uint32_t count = ts_node_named_child_count(node);
  for (std::uint32_t i = 0; i < count; ++i) walk(ts_node_named_child(node, i), visit);
}

std::string SyntaxTree::syntaxError() const {
  std::string said;
  walk(root(), [&](TSNode node) {
    if (!said.empty() || type(node) != "name") return;
    const std::string word = text(node);
    if (word != "check" && word != "code") return;
    // the parser recovers from one as an instance or as loose names: it is told by its line, `check CODE :`
    const std::string& whole = file_->text;
    const std::size_t start = ts_node_start_byte(node);
    const std::size_t before = whole.find_last_not_of(" \t", start == 0 ? 0 : start - 1);
    if (start != 0 && before != std::string::npos && before < start && std::string("\r\n{}").find(whole[before]) == std::string::npos) return;
    const std::size_t code = whole.find_first_not_of(" \t", ts_node_end_byte(node));
    const std::size_t end = whole.find_first_of(" \t\r\n:{", code);
    if (code == std::string::npos || end == std::string::npos || end == code) return;
    const std::size_t colon = whole.find_first_not_of(" \t", end);
    if (colon == std::string::npos || whole[colon] != ':') return;
    said = place(node) + ": " + word + " is no longer written: a diagnostic declares its code and its case, diagnostic " +
           whole.substr(code, end - code) + " : warning \"what it means\"" + (word == "check" ? " { for ... holds or never ... message ... }" : "");
  });
  return said.empty() ? place(firstError(root())) + ": syntax error" : said;
}

TSNode SyntaxTree::firstError(TSNode node) {
  if (ts_node_is_error(node) || ts_node_is_missing(node)) return node;
  const std::uint32_t count = ts_node_child_count(node);
  for (std::uint32_t i = 0; i < count; ++i) {
    const TSNode child = ts_node_child(node, i);
    if (ts_node_has_error(child) || ts_node_is_missing(child)) return firstError(child);
  }
  return node;
}

}  // namespace dd
}  // namespace drift
