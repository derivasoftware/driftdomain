"""DsCycles: a check that binds the cycles of a ref, `for cycle c in R of K`, as ds's own walk (DS-1051).

ds finds a cycle by the walk DS-1051 wrote, as it was in StructureCheck (retired in driftspec !700): R's relations by their start, in id order (a std::map), each start's
edges in the index's order; a target that is expected, or the start itself, is no edge; depth first from every start not
yet done; one finding per back edge, once per set of ids, its subject the cycle's first id, at the edge that closes it.
The generated member writes that walk over the relations whose two ends are of K's kinds. ds walks R whole, but its
Linker joins R only where the metamodel does (refines: a requirement to a requirement; inherits: a class to a class, a
use case to a use case), so the edges between K's kinds are all R's edges a cycle can use, and the cycles, their paths
and the order they are met are ds's.
"""

from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.dsexpressions import DsExpressions


class DsCycles:
    """The member a cycle check generates to: its declaration, its definition, and its call in the walk's run()."""

    FINDING = "std::vector<drift::core::finding::Finding>& out"
    PARAMETERS = f"const Context& context, const model::Index& index, {FINDING}"
    TAKEN = {"context", "index", "out", "model", "kRef", "starts", "ends", "kind", "next", "relation", "from", "to",
             "reported", "done", "onPath", "trail", "walk", "node", "out_of", "edge", "cycle", "key", "closed", "i",
             "start"}  # the names the generated member declares

    def __init__(self, domain: DsDomain, name: str):
        self.domain = domain
        self.name = name

    @staticmethod
    def binds(c: dict) -> bool:
        """Whether the check binds the cycles of a ref."""
        bound = c.get("for", [])
        return len(bound) >= 1 and "cycles" in bound[0]

    def kinds(self, c: dict) -> tuple[list[str], list[str]]:
        """(the kinds a cycle's edge starts at, those it ends at): K's own, and the targets of K's R."""
        over = c["for"][0]["cycles"]
        ref = self.domain.member(over["entity"], "refs", over["ref"])
        if ref is None:
            raise ValueError(f"{c['code']} walks {over['ref']}, which {over['entity']} does not declare as a ref")
        ends = [k for target in self.domain.targets(ref) for k in self.domain.kinds(target)]
        return self.domain.kinds(over["entity"]), list(dict.fromkeys(ends))

    def checked(self, c: dict) -> dict:
        """The check, refused, named, where ds's walk has no form for it: a second binding, a condition, an assertion,
        a value other than the cycle joined, a place other than the edge that closes it."""
        code = c["code"]
        if len(c["for"]) != 1:
            raise ValueError(f"{code} binds more than its cycles: ds's cycle walk has no such form")
        if "binds" in c:  # ds's walk binds each cycle's entities itself (DS-1121), not what a clause names (DS-1126)
            raise ValueError(f"{code} binds {', '.join(c['binds'])}: ds's cycle walk binds each cycle's entities itself")
        for clause in ("where", "assert"):
            if clause in c:
                raise ValueError(f"{code} has {'an' if clause == 'assert' else 'a'} {clause}: ds's cycle walk reports every cycle it meets")
        self.values(c)
        self.place(c)
        if not self.kinds(c)[0]:
            raise ValueError(f"{code} is over {c['for'][0]['cycles']['entity']}, which is no kind of ds nor a base of one")
        return c

    def values(self, c: dict) -> None:
        """Refuses a value other than join(c, text), or one named as a local of the walk."""
        code, var = c["code"], c["for"][0]["var"]
        for n, e in c.get("values", {}).items():
            if n in self.TAKEN or n == var:
                raise ValueError(f"{code} names {n}, a name the generated member takes")
            if self.joined(var, e) is None:
                raise ValueError(f"{code}'s value {n} is not join({var}, <text>): ds writes a cycle as its ids joined")

    @staticmethod
    def place(c: dict) -> None:
        """Refuses a place other than closing(c)."""
        var = c["for"][0]["var"]
        place = c.get("place")
        if place is not None and place != {"call": "closing", "args": [{"path": [var]}]}:
            raise ValueError(f"{c['code']} is placed other than at closing({var}): ds reports a cycle where it closes")

    @staticmethod
    def joined(var: str, e: dict) -> str | None:
        """The separator of join(var, "<text>"); None when the value is any other."""
        args = e.get("args", [])
        if e.get("call") != "join" or len(args) != 2 or args[0] != {"path": [var]} or "lit" not in args[1]:
            return None
        return args[1]["lit"] if isinstance(args[1]["lit"], str) else None

    def function(self, code: str, c: dict, member: str) -> tuple[str, str]:
        """(its declaration, its definition): ds's walk, then a finding per cycle, its values the path joined."""
        c = self.checked(c)
        var = c["for"][0]["var"]
        starts, ends = self.kinds(c)
        x = DsExpressions(self.domain, {})
        values = {}
        for n, e in c.get("values", {}).items():
            x.texts[n] = n
            values[n] = self.joined(var, e)
        message = x.message(c["message"])
        made = "".join(self.join(n, sep) for n, sep in values.items())
        placed = "edge.second" if "place" in c else "model.find(std::string(cycle.front()))->location"
        ref = json.dumps(c["for"][0]["cycles"]["ref"])
        body = (
            f"  static const std::string kRef({ref});\n"
            f"  const model::Model& model = context.model();\n"
            f"  const auto starts = [](model::Kind kind) {{ return {self.among(starts)}; }};\n"
            f"  const auto ends = [](model::Kind kind) {{ return {self.among(ends)}; }};\n"
            f"  // R's edges by their start, in id order, each start's in the index's order (DS-1051's walk)\n"
            f"  std::map<std::string_view, std::vector<std::pair<std::string_view, drift::core::finding::Location>>> next;\n"
            f"  index.visitOfKind(kRef, [&](const model::Relation& relation) {{\n"
            f"    const model::Entity* from = model.find(relation.from);\n"
            f"    const model::Entity* to = model.find(relation.to);\n"
            f"    if (!from || !to || to->expected || relation.from == relation.to || !starts(from->kind) || !ends(to->kind)) return;\n"
            f"    next[relation.from].push_back({{relation.to, relation.location}});\n"
            f"  }});\n"
            f"  std::set<std::vector<std::string_view>> reported;  // each cycle's ids, sorted: one finding per set\n"
            f"  std::set<std::string_view> done;\n"
            f"  std::set<std::string_view> onPath;\n"
            f"  std::vector<std::string_view> trail;  // the walk's path, from where it entered\n"
            f"  std::function<void(std::string_view)> walk = [&](std::string_view node) {{\n"
            f"    trail.push_back(node);\n"
            f"    onPath.insert(node);\n"
            f"    const auto out_of = next.find(node);\n"
            f"    if (out_of != next.end())\n"
            f"      for (const auto& edge : out_of->second) {{\n"
            f"        if (!onPath.count(edge.first)) {{\n"
            f"          if (!done.count(edge.first)) walk(edge.first);\n"
            f"          continue;\n"
            f"        }}\n"
            f"        const std::vector<std::string_view> cycle(std::find(trail.begin(), trail.end(), edge.first), trail.end());\n"
            f"        std::vector<std::string_view> key = cycle;\n"
            f"        std::sort(key.begin(), key.end());\n"
            f"        if (!reported.insert(key).second) continue;\n"
            f"        std::vector<std::string_view> closed = cycle;\n"
            f"        closed.push_back(edge.first);\n"
            f"{made}"
            f"        // the finding binds every entity of the cycle, the subject left out by Context::bound (DS-1121)\n"
            f"        out.push_back(context.bound(context.metamodel().finding(model::Code::{code.replace('-', '_')}, {message}, {placed}, "
            f"std::string(cycle.front())), {{cycle.begin(), cycle.end()}}));\n"
            f"      }}\n"
            f"    onPath.erase(node);\n"
            f"    trail.pop_back();\n"
            f"    done.insert(node);\n"
            f"  }};\n"
            f"  for (const auto& start : next)\n"
            f"    if (!done.count(start.first)) walk(start.first);\n")
        return (f"  /// {code}: the cycles of {c['for'][0]['cycles']['ref']}, as ds's walk finds them (DS-1051)\n"
                f"  static void {member}({self.PARAMETERS});\n",
                f"// {code}\nvoid {self.name}::{member}({self.PARAMETERS}) {{\n{body}}}\n")

    @staticmethod
    def join(name: str, sep: str) -> str:
        """The cycle's ids joined by sep, the start written again at the end."""
        return (f"        std::string {name};\n"
                f"        for (std::size_t i = 0; i < closed.size(); ++i) {name}.append(i ? {json.dumps(sep, ensure_ascii=False)} : \"\").append(closed[i]);\n")

    @staticmethod
    def among(kinds: list[str]) -> str:
        return " || ".join(f"kind == model::Kind::{k}" for k in kinds) or "false"

    @staticmethod
    def call(member: str) -> str:
        """Its call in run(): once per walk, before the entities are walked."""
        return f"  {member}(context, index, out);\n"

    @staticmethod
    def calls(reads: dict) -> str:
        """The calls run() makes of the cycle checks among the reads of a class's checks, each once (DS-1051)."""
        return "".join(DsCycles.call(n) for n, v in reads.items() if v[0] == "cycles")

    HEADERS = ("algorithm", "functional", "map", "set", "string_view", "vector")  # the standard headers its walk needs
