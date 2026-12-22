#include "drift/dd/CheckClauses.hpp"

#include <algorithm>
#include <cstdint>
#include <set>

namespace drift {
namespace dd {

Json CheckClauses::of(const SyntaxTree& tree, TSNode node) {
  Json out = Json::array();
  const std::string check = tree.text(node);
  const std::uint32_t begin = ts_node_start_byte(node);
  const std::vector<TSNode> children = tokens(node);
  const std::size_t count = children.size();
  std::size_t brace = 0;  // the one that opens its body
  while (brace < count && SyntaxTree::type(children[brace]) != std::string("{")) ++brace;
  for (std::size_t i = 0; i < count; ++i) {
    const TSNode first = children[i];
    if (ts_node_is_named(first) || !begins(SyntaxTree::type(first))) continue;
    std::string word = SyntaxTree::type(first);
    TSNode last = first;
    TSNode keyword = first;
    // up to the next clause, or the brace that opens the check's body or closes it; a comment after it is no part of it
    for (std::size_t k = i + 1; k < count; ++k) {
      const TSNode child = children[k];
      const std::string type = SyntaxTree::type(child);
      if (!ts_node_is_named(child) && (begins(type) || k == brace || k + 1 == count)) break;
      if (type == "at" && !ts_node_is_named(child)) {
        word += " at";
        keyword = child;
      }
      if (type != "comment") last = child;
    }
    out.push_back(Json::array({word, between(check, ts_node_start_point(node).column, ts_node_start_byte(first) - begin,
                                                   ts_node_end_byte(keyword) - begin, ts_node_end_byte(last) - begin)}));
  }
  return out;
}

std::vector<TSNode> CheckClauses::tokens(TSNode node) {
  static const std::set<std::string> kNested = {"rule_where", "rule_holds", "rule_never"};
  std::vector<TSNode> out;
  for (std::uint32_t i = 0; i < ts_node_child_count(node); ++i) {
    const TSNode child = ts_node_child(node, i);
    if (kNested.count(SyntaxTree::type(child)))
      for (std::uint32_t k = 0; k < ts_node_child_count(child); ++k) out.push_back(ts_node_child(child, k));
    else
      out.push_back(child);
  }
  return out;
}

Json CheckClauses::ofRule(const SyntaxTree& tree, TSNode node) {
  static const std::set<std::string> kWords = {"rule", "when", "then", "message"};
  Json out = Json::array();
  const std::string rule = tree.text(node);
  const std::uint32_t begin = ts_node_start_byte(node);
  const std::uint32_t count = ts_node_child_count(node);
  std::string word;
  TSNode keyword = node;  // the clause's word; the clause's first node where it writes none
  TSNode last = node;
  const auto close = [&] {
    if (word.empty()) return;
    const std::uint32_t from = ts_node_start_byte(keyword) - begin;
    const std::uint32_t start = word == "holds" ? from : ts_node_end_byte(keyword) - begin;
    out.push_back(Json::array({word, between(rule, ts_node_start_point(node).column, from, start, ts_node_end_byte(last) - begin)}));
    word.clear();
  };
  for (std::uint32_t i = 0; i < count; ++i) {
    const TSNode child = ts_node_child(node, i);
    const std::string type = SyntaxTree::type(child);
    const bool named = ts_node_is_named(child);
    if (type == "comment") continue;
    if (!named && (kWords.count(type) > 0 || type == "{" || type == "}")) {
      close();
      if (kWords.count(type) > 0) word = type, keyword = child;
    } else if (word.empty()) {  // the condition of a rule's body, which has no word of its own
      word = "holds";
      keyword = child;
    }
    last = child;
  }
  close();
  return out;
}

bool CheckClauses::begins(const std::string& token) {
  static const std::set<std::string> kWords = {"check",  "diagnostic", "for",   "where", "never",   "always", "holds",  "values",
                                               "report", "place",      "binds", "message", "fix",     "note"};
  return kWords.count(token) > 0;
}

std::string CheckClauses::between(const std::string& check, std::size_t column, std::size_t from, std::size_t start, std::size_t end) {
  const std::size_t before = from == 0 ? std::string::npos : check.rfind('\n', from - 1);
  // the indentation of the line the clause begins on; the check's own line is indented by the column it begins at
  const std::size_t indent = before == std::string::npos ? column : check.find_first_not_of(" \t", before + 1) - before - 1;
  std::string out;
  for (std::size_t at = check.find_first_not_of(" \t\r\n", start); at < end;) {
    const std::size_t stop = std::min(check.find('\n', at), end);
    std::string line = check.substr(at, stop - at);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    out += (out.empty() ? "" : "\n") + line;
    at = stop + 1;
    for (std::size_t cut = 0; cut < indent && at < end && (check[at] == ' ' || check[at] == '\t'); ++cut) ++at;
  }
  return out;
}

}  // namespace dd
}  // namespace drift
