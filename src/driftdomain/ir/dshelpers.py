"""DsHelpers: the private static members a generated class of ds's checker writes beside its checks (DS-1029, DS-1033)."""
from __future__ import annotations


class DsHelpers:
    """What the checks' expressions call beside ds's own model, written once per class and only where used: each is
    (its declaration, its definition, the headers its declaration needs). Each does
    what the engine's Values does of the same name, so a generated check says what dd check says."""

    TABLE = {
        "pieces": (
            "  /// count(split(t, sep)): the parts of t at sep with more than spaces, as many as split gives (DS-1029).\n"
            "  static std::size_t pieces(std::string_view t, std::string_view sep);\n",
            "std::size_t {name}::pieces(std::string_view t, std::string_view sep) {{\n"
            "  std::size_t n = 0;\n  std::size_t from = 0;\n  while (true) {{\n"
            "    const std::size_t at = sep.empty() ? std::string_view::npos : t.find(sep, from);\n"
            "    const std::string_view part = t.substr(from, at == std::string_view::npos ? std::string_view::npos : at - from);\n"
            "    if (part.find_first_not_of(\" \\t\") != std::string_view::npos) ++n;\n"
            "    if (at == std::string_view::npos) return n;\n    from = at + sep.size();\n  }}\n}}\n",
            ["cstddef"]),
        "quoted_pieces": (
            "  /// count(split-outside-quotes(t, sep)): as pieces, a sep between double quotes not cutting; nothing escapes a\n"
            "  /// quote and one left open runs to the end (Values::splitOutsideQuotes, DS-1088).\n"
            "  static std::size_t piecesOutsideQuotes(std::string_view t, std::string_view sep);\n",
            "std::size_t {name}::piecesOutsideQuotes(std::string_view t, std::string_view sep) {{\n"
            "  std::size_t n = 0;\n  std::size_t from = 0;\n  bool quoted = false;\n"
            "  const auto keep = [&n](std::string_view part) {{\n"
            "    if (part.find_first_not_of(\" \\t\") != std::string_view::npos) ++n;\n  }};\n"
            "  for (std::size_t i = 0; i < t.size() && !sep.empty();) {{\n"
            "    if (t[i] == '\"') {{\n      quoted = !quoted;\n      ++i;\n"
            "    }} else if (!quoted && t.compare(i, sep.size(), sep) == 0) {{\n"
            "      keep(t.substr(from, i - from));\n      from = i += sep.size();\n"
            "    }} else {{\n      ++i;\n    }}\n  }}\n"
            "  keep(t.substr(from));\n  return n;\n}}\n",
            ["cstddef"]),
        "parts": (
            "  /// unique(split(t, sep)): the parts of t at sep without the spaces around them, the empty ones dropped, each\n"
            "  /// once and sorted, as the engine's Values::unique of Values::split (DS-1033).\n"
            "  static std::set<std::string> parts(std::string_view t, std::string_view sep);\n",
            "std::set<std::string> {name}::parts(std::string_view t, std::string_view sep) {{\n"
            "  std::set<std::string> out;\n  std::size_t from = 0;\n  while (true) {{\n"
            "    const std::size_t at = sep.empty() ? std::string_view::npos : t.find(sep, from);\n"
            "    const std::string_view part = t.substr(from, at == std::string_view::npos ? std::string_view::npos : at - from);\n"
            "    const std::size_t first = part.find_first_not_of(\" \\t\");\n"
            "    if (first != std::string_view::npos) out.emplace(part.substr(first, part.find_last_not_of(\" \\t\") - first + 1));\n"
            "    if (at == std::string_view::npos) return out;\n    from = at + sep.size();\n  }}\n}}\n",
            ["set", "string", "string_view"]),
        "first": (
            "  /// first(xs): its first value; none, and the binding is absent: no finding (Values::first, DS-1033).\n"
            "  static const std::string& first(const std::set<std::string>& xs, bool& absent);\n",
            "const std::string& {name}::first(const std::set<std::string>& xs, bool& absent) {{\n"
            "  static const std::string kNone;\n  if (xs.empty()) {{\n    absent = true;\n    return kNone;\n  }}\n"
            "  return *xs.begin();\n}}\n",
            ["set", "string"]),
        "idea": (
            "  /// unqualified(t): t as the idea it commits to, no qualifiers and no spaces, as InterfaceContracts compares\n"
            "  /// two types (WrittenType::unqualified, DS-958; Values::unqualified mirrors it).\n"
            "  static std::string idea(const std::string& t);\n",
            "std::string {name}::idea(const std::string& t) {{\n"
            "  std::string out = model::WrittenType(t).unqualified();\n"
            "  out.erase(std::remove_if(out.begin(), out.end(), [](unsigned char c) {{ return std::isspace(c) != 0; }}), out.end());\n"
            "  return out;\n}}\n",
            ["string"]),
        "types": (
            "  /// join(unqualified(each(x.params, \"type\")), sep): the parameters' types, each as its idea, in order (DS-958).\n"
            "  static std::string types(const std::vector<model::Param>& params, std::string_view sep);\n",
            "std::string {name}::types(const std::vector<model::Param>& params, std::string_view sep) {{\n"
            "  std::string out;\n"
            "  for (std::size_t i = 0; i < params.size(); ++i) out += (i ? std::string(sep) : std::string()) + idea(params[i].type);\n"
            "  return out;\n}}\n",
            ["string", "string_view", "vector"]),
        "stem": (
            "  /// stem(t): t without the digits at its end, keeping one character: python3 is python (Values::stem, DS-1033).\n"
            "  static std::string stem(std::string t);\n",
            "std::string {name}::stem(std::string t) {{\n"
            "  while (t.size() > 1 && t.back() >= '0' && t.back() <= '9') t.pop_back();\n  return t;\n}}\n",
            ["string"]),
    }

    def __init__(self, uses: set):
        self.used: list[str] = [n for n in self.TABLE if n in uses]

    def declarations(self) -> str:
        return "".join(self.TABLE[n][0] for n in self.used)

    def definitions(self, name: str) -> str:
        return "".join("\n" + self.TABLE[n][1].format(name=name) for n in self.used)

    def headers(self) -> list[str]:
        """The headers the declarations need."""
        return sorted({h for n in self.used for h in self.TABLE[n][2]})
