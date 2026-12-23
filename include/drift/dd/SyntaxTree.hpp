#ifndef DRIFTDOMAIN_DD_SYNTAXTREE_HPP
#define DRIFTDOMAIN_DD_SYNTAXTREE_HPP

#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/Json.hpp"
#include "tree_sitter/api.h"

namespace drift {
namespace dd {

/// One parsed .dd file as the reader reads it: the text of a node, its named children, a field's child, and the
/// values written in it (a string unescaped, a number, a key without its colon, a meaning).
class SyntaxTree {
 public:
  /// The tree of `file`, which outlives it.
  explicit SyntaxTree(const drift::core::parse::ParsedFile& file);

  const std::string& path() const { return file_->path; }
  /// The file as the domain names it in the document: its path under the folder of the files read together (DS-1328);
  /// the path itself until the reader names it.
  const std::string& source() const { return source_.empty() ? file_->path : source_; }
  void source(std::string name) { source_ = std::move(name); }
  /// Whether the document carries each check's clauses as written (DS-1374); not until the reader asks for them.
  bool clauses() const { return clauses_; }
  void clauses(bool wanted) { clauses_ = wanted; }
  /// Where a declaration is written, as the document carries it: {"file": source(), "line", "end_line"}, 1-based,
  /// the last line the one its node ends on (DS-1328).
  Json location(TSNode node) const;
  TSNode root() const { return root_; }
  std::string text(TSNode node) const;
  /// `file:line:column` of a node, 1-based.
  std::string place(TSNode node) const;

  /// A string's content: \" and \\ unescaped, any other backslash kept (a regex's \d stays \d).
  std::string string(TSNode node) const;
  /// A number: a float when written with a point.
  Json number(TSNode node) const;
  /// A key without its colon.
  std::string key(TSNode node) const;
  /// A literal: a string, a number, a boolean, or the text of anything else.
  Json literal(TSNode node) const;
  /// A meaning: its strings joined as written one after the other.
  std::string meaning(TSNode node) const;

  static std::string type(TSNode node) { return ts_node_type(node); }
  static bool absent(TSNode node) { return ts_node_is_null(node); }
  /// The named children, of the types given (every one when none is given).
  static std::vector<TSNode> named(TSNode node, std::initializer_list<const char*> types = {});
  /// The named children without comments (a comment is an extra: it may sit anywhere).
  static std::vector<TSNode> kids(TSNode node);
  static TSNode field(TSNode node, const char* name);
  static std::vector<TSNode> fields(TSNode node, const char* name);
  /// The node and every named node under it, in pre-order.
  static void walk(TSNode node, const std::function<void(TSNode)>& visit);
  /// What a tree with an error says, at its place: where it stops parsing; or, where it writes check or code, which left
  /// the language (DS-1379), what to write instead.
  std::string syntaxError() const;
  /// Where a tree with errors stops: its first error or missing node, as the PoC's reader finds it.
  static TSNode firstError(TSNode node);

 private:
  const drift::core::parse::ParsedFile* file_;
  TSNode root_;
  std::string source_;
  bool clauses_ = false;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SYNTAXTREE_HPP
