"""DsCodes: the driftspec domain's catalogue of finding codes as ds's Code enum and its two builders (DS-1183)."""
from __future__ import annotations

import re

from driftdomain.ir.dsdomain import DsDomain


class DsCodes:
    """ds's catalogue from the domain's codes and severities, one source for both: include/drift/ds/model/Code.hpp,
    one Code value per code in the domain's order with the code's note as its comment, and src/ds/model/Codes.cpp,
    Metamodel::buildSeverities() (a row per severity, in the order of the domain's severity rows) and
    Metamodel::buildCodes() (a row per code: its Code, its printed code, its Severity, meaning and fix). A code is
    added to the domain, once; ds's Severity names the severities, so a severity row is one of its values."""

    HPP = "include/drift/ds/model/Code.hpp"
    CPP = "src/ds/model/Codes.cpp"
    CODE = re.compile(r"[EW]-[A-Z0-9]+(?:-[A-Z0-9]+)*")  # as ds prints it; its Code value is the same with - as _

    def __init__(self, domain: DsDomain):
        self.domain: DsDomain = domain

    @staticmethod
    def literal(text: str) -> str:
        """A C++ string literal of the text, in ASCII: a quote and a backslash escaped, a line break \\n, any other
        character outside ASCII as its universal character name (é is \\u00e9), as ds writes them."""
        out = []
        for ch in text:
            n = ord(ch)
            if ch in '"\\':
                out.append("\\" + ch)
            elif ch == "\n":
                out.append("\\n")
            elif n < 0x20 or n == 0x7F:
                out.append(f"\\{n:03o}")  # three octal digits: the escape takes no more
            elif n < 0x80:
                out.append(ch)
            elif n <= 0xFFFF:
                out.append(f"\\u{n:04x}")
            else:
                out.append(f"\\U{n:08x}")
        return '"' + "".join(out) + '"'

    @staticmethod
    def value(code: str) -> str:
        """Its Code value: E-SYNTAX is E_SYNTAX."""
        return code.replace("-", "_")

    def codes(self) -> list[dict]:
        """The domain's codes in its order, each refused (ValueError, named) that ds could not hold: none at all, a
        code not written as ds prints one, one written twice, or a severity the domain does not declare."""
        codes = list(self.domain.domain.get("codes", []))
        if not codes:
            raise ValueError("the domain declares no code: ds's catalogue holds one row per code")
        severities = [s["name"] for s in self.severities()]
        seen: set[str] = set()
        for c in codes:
            code = c["code"]
            if not self.CODE.fullmatch(code):
                raise ValueError(f"code {code} is not written as ds prints a code (E- or W-, capitals, digits and -)")
            if code in seen:
                raise ValueError(f"code {code} is declared twice: ds's catalogue holds one row per code")
            seen.add(code)
            if c["severity"] not in severities:
                raise ValueError(f"code {code} has severity {c['severity']}, which the domain declares no row of")
        return codes

    def severities(self) -> list[dict]:
        """The domain's severity rows, in its order; none is refused (ValueError)."""
        rows = list(self.domain.domain.get("severities", []))
        if not rows:
            raise ValueError("the domain declares no severity: ds's catalogue holds one row per severity")
        return rows

    def header(self) -> str:
        """Code.hpp: the Code enum, one value per code, a code's note as its comment, last_ the last."""
        codes = self.codes()
        lines = [
            "#ifndef DRIFTSPEC_MODEL_CODE_HPP",
            "#define DRIFTSPEC_MODEL_CODE_HPP",
            "",
            "#include <cstddef>",
            "",
            "namespace drift {",
            "namespace ds {",
            "namespace model {",
            "",
            "/// A finding code of the catalogue (DS-379), in the catalogue's order: a finding is made from one through the",
            "/// metamodel, so a code the catalogue does not hold does not compile. Each value is the printed code with - as _.",
            "/// Generated with the catalogue from the driftspec domain's codes (DS-1183): a code is added there.",
            "enum class Code : std::size_t {",
        ]
        for c in codes:
            note = f"  ///< {c['note']}" if c.get("note") else ""
            lines.append(f"  {self.value(c['code'])},{note}")
        lines += [
            f"  last_ = {self.value(codes[-1]['code'])}  ///< the last code, as driftcore's catalogue checks one row per code (DS-604)",
            "};",
            "",
            "}  // namespace model",
            "}  // namespace ds",
            "}  // namespace drift",
            "",
            "#endif  // DRIFTSPEC_MODEL_CODE_HPP",
            "",
        ]
        return "\n".join(lines)

    def source(self) -> str:
        """Codes.cpp: Metamodel::buildSeverities() and Metamodel::buildCodes(), each checking its rows against the
        order of what indexes them, as ds's metamodel hands them to driftcore's catalogue."""
        codes = self.codes()
        severities = "\n".join(
            f"      {{{self.literal(s['name'])}, {'true' if s.get('fails') else 'false'}, "
            f"{'true' if s.get('kept_apart') else 'false'}, {self.literal(s.get('editor', s['name']))}}},  // Severity::{s['name']}"
            for s in self.severities())
        rows = "\n".join(
            f"      {{Code::{self.value(c['code'])}, {self.literal(c['code'])}, Severity::{c['severity']}, "
            f"{self.literal(c.get('meaning', ''))}, {self.literal(c.get('fix', ''))}}},"
            for c in codes)
        return "\n".join([
            "#include <stdexcept>",
            "#include <string>",
            "#include <vector>",
            "",
            '#include "drift/ds/model/Metamodel.hpp"',
            "",
            "// The catalogue of finding codes (DS-79): every code the engine reports, with what it means and what to do",
            "// about it. The metamodel's: the checker reads it for coverage and the manual prints it (DS-340). Generated",
            "// with Code.hpp from the driftspec domain's codes and severities (DS-1183).",
            "",
            "namespace drift {",
            "namespace ds {",
            "namespace model {",
            "",
            "std::vector<drift::core::finding::SeverityRow> Metamodel::buildSeverities() {",
            "  std::vector<drift::core::finding::SeverityRow> out{",
            severities,
            "  };",
            "  return out;  // a row is its place: driftcore's catalogue checks one per Severity",
            "}",
            "",
            "std::vector<drift::core::finding::CodeRow<drift::ds::model::Code>> Metamodel::buildCodes() {",
            "  std::vector<drift::core::finding::CodeRow<drift::ds::model::Code>> out{",
            rows,
            "  };",
            "  // a finding is made by its slot: a row out of the order of Code, or a Code with no row, would give another code",
            "  for (std::size_t i = 0; i < out.size(); ++i)",
            '    if (static_cast<std::size_t>(out[i].id) != i) throw std::logic_error("the catalogue is out of the order of Code at " + out[i].code);',
            '  if (out.size() != static_cast<std::size_t>(Code::last_) + 1) throw std::logic_error("the catalogue does not hold one row per Code");',
            "  return out;",
            "}",
            "",
            "}  // namespace model",
            "}  // namespace ds",
            "}  // namespace drift",
            "",
        ])

    def files(self) -> dict[str, str]:
        return {self.HPP: self.header(), self.CPP: self.source()}
