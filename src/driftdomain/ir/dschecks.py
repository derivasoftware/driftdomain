"""DsChecks: a module's checks as one class of ds's checker (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.dsexpressions import DsExpressions


class DsChecks:
    """The checks of the codes asked, as static members of one class in drift::ds::check, each
    `void <member>(const Context& context, std::vector<drift::core::finding::Finding>& out)`: it walks
    `context.model().entities()` (an expected entity is none), keeps its kind's, and reports each binding the check
    breaks with `context.metamodel().finding(Code, message, location, subject)`. A code is named as a member by its
    words after the severity: W-REQ-NO-VERIFICATION is reqNoVerification. A code the domain has no check for, or
    whose check the generator cannot translate, is refused."""

    FINDING = "std::vector<drift::core::finding::Finding>& out"
    TAKEN = {"context", "out", "model", "entry"}  # the names a generated member declares around its binding

    def __init__(self, domain: DsDomain, name: str):
        self.domain: DsDomain = domain
        self.name: str = name

    @staticmethod
    def member(code: str) -> str:
        words = code.lower().split("-")[1:]
        return words[0] + "".join(w.capitalize() for w in words[1:])

    def check_of(self, code: str) -> dict:
        found = [c for c in self.domain.domain["checks"] if c["code"] == code]
        if len(found) != 1:
            raise ValueError(f"the domain has {len(found)} checks of {code}: the generator takes one")
        c = found[0]
        if len(c.get("for", [])) != 1 or "entity" not in c["for"][0]:
            raise ValueError(f"{code} binds other than one entity: ds checks have no such form")
        if c["for"][0]["var"] in self.TAKEN:
            raise ValueError(f"{code} binds {c['for'][0]['var']}, a name the generated member takes")
        return c

    @staticmethod
    def bare(cond: str) -> str:
        """A condition as an if writes it: in one pair of parentheses."""
        depth = 0
        for i, ch in enumerate(cond):
            depth += {"(": 1, ")": -1}.get(ch, 0)
            if depth == 0 and i < len(cond) - 1:
                return f"({cond})"
        return cond if cond.startswith("(") else f"({cond})"

    @staticmethod
    def read(name: str, var: str, step: str, default: str | None) -> str:
        at = f"{name}_at"
        line = f"    const auto {at} = {var}.fields.find({json.dumps(step)});\n"
        if default is None:
            return line + f"    if ({at} == {var}.fields.end()) continue;  // absent: the binding is skipped\n" \
                          f"    const std::string& {name} = {at}->second;\n"
        return line + f"    const std::string {name} = {at} == {var}.fields.end() ? std::string({json.dumps(default)}) : {at}->second;\n"

    def function(self, code: str) -> str:
        c = self.check_of(code)
        var, entity = c["for"][0]["var"], c["for"][0]["entity"]
        kind = self.domain.kind(entity)
        if kind is None:
            raise ValueError(f"{code} is over {entity}, which is no kind of ds")
        x = DsExpressions(self.domain, {var: entity})
        where = x.expr(c["where"]) if c.get("where") else "true"
        cond = x.expr(c["assert"]["expr"])
        broken = cond if c["assert"]["mode"] == "never" else f"!({cond})"
        message = x.message(c["message"])
        sets = "".join(f"  std::set<std::string> {n};\n  for (const auto& r : model.index().ofKind({json.dumps(k)})) {n}.insert(r.{end});\n"
                       for n, (k, end) in x.sets.items())
        reads = "".join(self.read(n, *r) for n, r in x.reads.items())
        return (f"// {code}\nvoid {self.name}::{self.member(code)}(const Context& context, {self.FINDING}) {{\n"
                f"  const model::Model& model = context.model();\n{sets}"
                f"  for (const auto& entry : model.entities()) {{\n    const model::Entity& {var} = entry.second;\n"
                f"    if ({var}.expected || {var}.kind != model::Kind::{kind}) continue;\n{reads}"
                f"    if (!{self.bare(where)}) continue;\n"
                f"    if {self.bare(broken)}\n      out.push_back(context.metamodel().finding(model::Code::{code.replace('-', '_')}, {message}, "
                f"{var}.location, {var}.id));\n  }}\n}}\n")

    def header(self, codes: list[str], path: str) -> str:
        guard = path.replace("drift/ds/", "driftspec/", 1).upper().replace("/", "_").replace(".", "_")  # ds's own guards
        members = "".join(f"  /// {code}\n  static void {self.member(code)}(const Context& context, {self.FINDING});\n" for code in codes)
        return (f"#ifndef {guard}\n#define {guard}\n\n#include <vector>\n\n#include \"drift/core/finding/Finding.hpp\"\n"
                f"#include \"drift/ds/check/Context.hpp\"\n\nnamespace drift {{\nnamespace ds {{\nnamespace check {{\n\n"
                f"/// Checks generated from the driftspec domain's .dd, one member per code.\nclass {self.name} {{\n public:\n"
                f"{members}}};\n\n}}  // namespace check\n}}  // namespace ds\n}}  // namespace drift\n\n#endif  // {guard}\n")

    def source(self, codes: list[str], header: str) -> str:
        functions = "\n".join(self.function(code) for code in codes)
        return (f"#include \"{header}\"\n\n#include <set>\n#include <string>\n\n#include \"drift/ds/model/Metamodel.hpp\"\n\n"
                f"namespace drift {{\nnamespace ds {{\n"
                f"namespace check {{\n\n{functions}\n}}  // namespace check\n}}  // namespace ds\n}}  // namespace drift\n")
