#ifndef DRIFTDOMAIN_DD_STORE_VALUES_HPP
#define DRIFTDOMAIN_DD_STORE_VALUES_HPP

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Skip.hpp"

namespace drift {
namespace dd {
namespace store {

/// The calls a generated check makes on values: a name's base and revision, a name's stem and whether two names are one
/// edit apart, a text split and a list made unique, whether two collections meet, the keys two maps differ on, and a message's text. The engine makes the
/// same calls through these, so the two judge alike.
class Values {
 public:
  /// base(x): the text up to its last '-' when what follows is one or more digits, else the whole text.
  static std::string baseOf(const std::string& t) {
    const auto dash = t.rfind('-');
    if (dash == std::string::npos || dash + 1 == t.size()) return t;
    for (std::size_t i = dash + 1; i < t.size(); ++i)
      if (t[i] < '0' || t[i] > '9') return t;
    return t.substr(0, dash);
  }

  /// revision(x): that trailing number; none (the read is absent: Skip) when the text has no such tail.
  static std::int64_t revisionOf(const std::string& t) {
    if (baseOf(t) == t) throw Skip{};
    return std::stoll(t.substr(t.rfind('-') + 1));
  }

  /// stem(x): the text without a trailing version, the digits at its end, keeping one character: python3 -> python.
  static std::string stem(const std::string& t) {
    std::string out = t;
    while (out.size() > 1 && out.back() >= '0' && out.back() <= '9') out.pop_back();
    return out;
  }

  /// one-edit-apart(a, b): two different texts one insertion, deletion, substitution or swap of two neighbours apart,
  /// as ds's Spelling::oneEditApart judges a misspelling.
  static bool oneEditApart(const std::string& a, const std::string& b) {
    if (a == b) return false;
    if (a.size() == b.size()) {
      std::vector<std::size_t> differ;
      for (std::size_t i = 0; i < a.size() && differ.size() < 3; ++i)
        if (a[i] != b[i]) differ.push_back(i);
      if (differ.size() == 1) return true;
      return differ.size() == 2 && differ[1] == differ[0] + 1 && a[differ[0]] == b[differ[1]] && a[differ[1]] == b[differ[0]];
    }
    const std::string& longer = a.size() > b.size() ? a : b;
    const std::string& shorter = a.size() > b.size() ? b : a;
    if (longer.size() != shorter.size() + 1) return false;
    std::size_t i = 0;
    while (i < shorter.size() && shorter[i] == longer[i]) ++i;
    return shorter.compare(i, std::string::npos, longer, i + 1, std::string::npos) == 0;
  }

  /// split(x, sep): the text cut at each sep, each part without the spaces around it, the empty ones dropped.
  static std::vector<std::string> split(const std::string& t, const std::string& sep) {
    std::vector<std::string> out;
    std::size_t from = 0;
    while (true) {
      const std::size_t at = sep.empty() ? std::string::npos : t.find(sep, from);
      const std::string part = t.substr(from, at == std::string::npos ? std::string::npos : at - from);
      const std::size_t first = part.find_first_not_of(" \t");
      if (first != std::string::npos) out.push_back(part.substr(first, part.find_last_not_of(" \t") - first + 1));
      if (at == std::string::npos) return out;
      from = at + sep.size();
    }
  }

  /// unique(xs): each member once, sorted.
  template <class T>
  static std::vector<T> unique(std::vector<T> xs) {
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    return xs;
  }

  /// intersects(a, b) on two sets of entities: they share an id.
  static bool intersects(const std::vector<int>& a, const std::vector<int>& b) {
    for (int x : a)
      if (std::find(b.begin(), b.end(), x) != b.end()) return true;
    return false;
  }
  /// intersects(a, b) on two collections of values: they share a member, compared by its JSON.
  template <class A, class B>
  static bool intersects(const A& a, const B& b) {
    using X = std::decay_t<decltype(*std::begin(a))>;
    using Y = std::decay_t<decltype(*std::begin(b))>;
    if constexpr (std::is_same_v<X, Y>) {
      // the same type on both sides: compared directly (their JSON would be equal exactly when they are)
      for (const auto& x : a)
        for (const auto& y : b)
          if (x == y) return true;
      return false;
    } else {
      for (const auto& x : a)
        for (const auto& y : b)
          if (Ojson(x) == Ojson(y)) return true;
      return false;
    }
  }

  /// changed-keys(a, b, except): the keys whose values differ between two maps (a key on one side only counts), sorted,
  /// the excepted ones left out.
  static std::vector<std::string> changedKeys(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b,
                                              const std::vector<std::string>& except) {
    std::set<std::string> keys;
    for (const auto& [k, v] : a) keys.insert(k);
    for (const auto& [k, v] : b) keys.insert(k);
    std::vector<std::string> out;
    for (const auto& k : keys) {
      if (std::find(except.begin(), except.end(), k) != except.end()) continue;
      auto x = a.find(k), y = b.find(k);
      if (x == a.end() || y == b.end() || x->second != y->second) out.push_back(k);
    }
    return out;
  }

  /// A list's text in a message: its members joined by ", ".
  static std::string joined(const std::vector<std::string>& xs) {
    std::string out;
    for (const auto& x : xs) out += (out.empty() ? "" : ", ") + x;
    return out;
  }

  /// join(list, separator): the members with the separator between each two, as the engine's Calls::join (an empty
  /// member keeps its separators).
  /// same(a, b): the two lists hold the same values, each counted once, in any order.
  template <class T>
  static bool same(std::vector<T> a, std::vector<T> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    b.erase(std::unique(b.begin(), b.end()), b.end());
    return a == b;
  }

  /// first(list): its first value; an empty list reads as absent (Calls::firstOrRest).
  template <class T>
  static const T& first(const std::vector<T>& xs) {
    if (xs.empty()) throw Skip{};
    return xs.front();
  }

  /// rest(list): every value but the first; an empty list reads as absent.
  template <class T>
  static std::vector<T> rest(const std::vector<T>& xs) {
    if (xs.empty()) throw Skip{};
    return std::vector<T>(xs.begin() + 1, xs.end());
  }

  static std::string join(const std::vector<std::string>& xs, const std::string& separator) {
    std::string out;
    for (std::size_t k = 0; k < xs.size(); ++k) out += (k ? separator : "") + xs[k];
    return out;
  }

  /// A message template filled: {key} replaced by what `value` gives for key.
  template <class F>
  static std::string fill(const std::string& text, F value) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
      if (text[i] == '{') {
        const std::size_t end = text.find('}', i);
        if (end != std::string::npos) {
          out += value(text.substr(i + 1, end - i - 1));
          i = end;
          continue;
        }
      }
      out += text[i];
    }
    return out;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_VALUES_HPP
