#include "drift/dd/SyntaxTree.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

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
    const std::string t = type(child);
    if (types.size() == 0 || std::any_of(types.begin(), types.end(), [&t](const char* wanted) { return t == wanted; }))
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
  return ts_node_child_by_field_name(node, name, static_cast<std::uint32_t>(std::strlen(name)));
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
  for (const TSNode child : named(node)) walk(child, visit);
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
