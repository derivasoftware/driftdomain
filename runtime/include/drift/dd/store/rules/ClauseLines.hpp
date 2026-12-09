#ifndef DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_LINES_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_LINES_HPP

#include <string>
#include <vector>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/rules/ClausePlace.hpp"
#include "drift/dd/store/rules/Part.hpp"
#include "drift/dd/store/rules/WrittenClause.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// A formula's clause lines as an instance document writes them, under "clauses" (DS-1019, ds export's shape): each
/// {"key", "location", "parts": [location]}, a location {"file", "line"}; and the place of a part among them. The
/// engine's RuleLanguage and a generated store both read them here, so both place a finding alike.
class ClauseLines {
 public:
  /// The lines written; none when the instance writes no clauses, or writes them in another shape.
  static std::vector<WrittenClause> of(const Ojson& clauses) {
    std::vector<WrittenClause> out;
    if (!clauses.is_array()) return out;
    for (const Ojson& c : clauses) {
      if (!c.is_object() || !c.contains("key") || !c["key"].is_string()) return {};
      WrittenClause line{c["key"].get<std::string>(), placeOf(c.value("location", Ojson())), {}};
      if (c.contains("parts") && c["parts"].is_array())
        for (const Ojson& p : c["parts"]) line.parts.push_back(placeOf(p));
      out.push_back(std::move(line));
    }
    return out;
  }

  /// How many parts the lines of a key write, every line of it counted.
  static std::size_t parts(const std::vector<WrittenClause>& lines, const std::string& key) {
    std::size_t n = 0;
    for (const WrittenClause& line : lines) n += line.key == key ? line.parts.size() : 0;
    return n;
  }

  /// Where a part is written: the index-th part of its key, every line of the key counted in order; null when the lines
  /// do not hold it (none written, or a formula read otherwise than ds read it).
  static const ClausePlace* place(const std::vector<WrittenClause>& lines, const Part& part) {
    if (part.index < 0) return nullptr;
    std::size_t left = static_cast<std::size_t>(part.index);
    for (const WrittenClause& line : lines) {
      if (line.key != part.key) continue;
      if (left < line.parts.size()) return line.parts[left].file.empty() ? nullptr : &line.parts[left];
      left -= line.parts.size();
    }
    return nullptr;
  }

 private:
  static ClausePlace placeOf(const Ojson& location) {
    if (!location.is_object() || !location.contains("file") || !location["file"].is_string()) return {};
    const Ojson line = location.value("line", Ojson());
    return {location["file"].get<std::string>(), line.is_number_integer() ? line.get<int>() : 0};
  }
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_CLAUSE_LINES_HPP
