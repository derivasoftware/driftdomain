#ifndef DRIFTDOMAIN_DD_STORE_REOPENINGS_HPP
#define DRIFTDOMAIN_DD_STORE_REOPENINGS_HPP

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/MergeSpec.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Reopened.hpp"

namespace drift {
namespace dd {
namespace store {

/// An instance written more than once, one kind and one name, read as one (DS-955), as ds reads a box reopened: the
/// engine's loader and a generated store's load both read the document through it, so both read the same instances.
/// The instance stands where it was first written, at that place. An attribute the first did not write is taken; one
/// written equal is one; a text written differently joins ("a, b", ds's Model::addUp: a value already one of the parts
/// is not added again); a list's or a set's members gather, each once, first seen first; any other value written
/// differently keeps the first, and is said (W-ATTR-REOPENED). Refs gather their targets, each once, in the order
/// written. The same name under another kind is not the same instance: both stand, as they do without this.
class Reopenings {
 public:
  using Specs = std::map<std::string, MergeSpec>;                     ///< by kind, as an instance writes it
  using Conflicts = std::vector<Reopened>;                            ///< each at its instance's place among the merged

  /// The document with each instance written more than once read as one; none when no instance is.
  static std::optional<Ojson> merged(const Ojson& document, const Specs& specs, Conflicts& conflicts) {
    const Ojson& written = document.at("instances");
    std::map<std::pair<std::string, std::string>, std::size_t> first;  // (kind, name) -> its place among the merged
    bool any = false;
    for (const Ojson& in : written) any = !first.emplace(key(in), first.size()).second || any;
    if (!any) return std::nullopt;
    first.clear();
    Ojson out = document;
    out["instances"] = Ojson::array();
    for (const Ojson& in : written) {
      const auto placed = first.emplace(key(in), out["instances"].size());
      if (placed.second) {
        out["instances"].push_back(in);
        continue;
      }
      const auto spec = specs.find(in.value("kind", ""));
      add(out["instances"][placed.first->second], in, spec == specs.end() ? MergeSpec{} : spec->second, placed.first->second, conflicts);
    }
    return out;
  }

  /// A text written again, as ds adds it up: taken when none is kept, else joined by ", " unless it is one of the parts
  /// (a whole comma part: "c" is not one of "cpp, python").
  static std::string joined(const std::string& kept, const std::string& value) {
    if (kept.empty()) return value;
    if (kept == value || (", " + kept + ",").find(", " + value + ",") != std::string::npos) return kept;
    return kept + ", " + value;
  }

 private:
  static std::pair<std::string, std::string> key(const Ojson& in) {
    return {in.is_object() ? in.value("kind", "") : "", in.is_object() ? in.value("name", "") : ""};
  }

  // a later writing of the instance added to the kept one
  static void add(Ojson& kept, const Ojson& later, const MergeSpec& spec, std::size_t at, Conflicts& conflicts) {
    if (!later.is_object() || !kept.is_object()) return;  // the loader refuses either
    if (later.contains("attributes") && later["attributes"].is_object())
      for (const auto& a : later["attributes"].items()) attribute(kept, later, a.key(), a.value(), spec, at, conflicts);
    if (later.contains("refs") && later["refs"].is_object())
      for (const auto& r : later["refs"].items()) gathered(kept["refs"][r.key()], r.value());
    if (later.contains("ref_locations") && later["ref_locations"].is_object())  // where each target is first written (DS-1048)
      for (const auto& r : later["ref_locations"].items())
        for (const auto& t : r.value().items())
          if (!kept["ref_locations"][r.key()].contains(t.key())) kept["ref_locations"][r.key()][t.key()] = t.value();
    if (!kept.contains("location") && later.contains("location")) kept["location"] = later["location"];
    if (!kept.contains("history") && later.contains("history")) kept["history"] = later["history"];
  }

  static void attribute(Ojson& kept, const Ojson& later, const std::string& name, const Ojson& value, const MergeSpec& spec,
                        std::size_t at, Conflicts& conflicts) {
    Ojson& attributes = kept["attributes"];
    if (!attributes.contains(name)) {
      attributes[name] = value;
      return;
    }
    Ojson& have = attributes[name];
    if (have == value) return;
    if (spec.joined.count(name) && have.is_string() && value.is_string()) {
      have = joined(have.get<std::string>(), value.get<std::string>());
    } else if (spec.listed.count(name) && have.is_array() && value.is_array()) {
      gathered(have, value);
    } else {
      conflicts.push_back({static_cast<int>(at), name, kept.value("name", "") + " writes " + name + " as " + text(have) + place(kept) + " and as " +
                                   text(value) + place(later)});
    }
  }

  // each member of `more` not already in `into`, in order
  static void gathered(Ojson& into, const Ojson& more) {
    if (!more.is_array()) return;
    if (!into.is_array()) into = Ojson::array();
    for (const Ojson& m : more)
      if (std::find(into.begin(), into.end(), m) == into.end()) into.push_back(m);
  }

  static std::string text(const Ojson& value) { return value.is_string() ? value.get<std::string>() : value.dump(); }

  static std::string place(const Ojson& in) {
    if (!in.contains("location") || !in["location"].is_object()) return "";
    const Ojson& l = in["location"];
    return " (" + l.value("file", "") + ":" + std::to_string(l.value("line", 0)) + ")";
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_REOPENINGS_HPP
