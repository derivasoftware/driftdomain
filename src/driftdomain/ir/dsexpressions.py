"""DsExpressions: a check's expressions as C++ over ds's model, for one entity (DS-968)."""
from __future__ import annotations

import json

from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.names import Names


class DsExpressions:
    """A check's expressions over one entity of ds's model, written to cost no more than ds's own: a field is read
    once, by reference, through a key made once (a function-local static), and absent with no default it skips the
    binding (IR.md decision 5); a literal compares as a C string; a ref or an inverse is a set of the ids it
    reaches, views into the model's own relations in a hash set, made once per walk (`visitOfKind`, nothing copied). Anything
    else is refused, naming the form. `reads` (in the order first read), `keys` and `sets` gather what the
    expressions need, for DsChecks to write ahead of them."""

    CLOSURE = {"back", "back_count", "holds", "todo", "seed", "reached", "up", "from", "index", "model", "context"}

    def __init__(self, domain: DsDomain, env: dict):
        self.domain: DsDomain = domain
        self.env: dict = env  # variable -> entity
        self.reads: dict = {}  # C++ name -> (variable, key constant, default constant or None)
        self.keys: dict = {}  # C++ constant -> its text
        self.fields: set = set()  # the fields of ds's entities the checks read, by name (DS-1070)
        self.sets: dict = {}  # C++ name -> (relation kind, the end it collects: from or to)
        self.patterns: dict = {}  # C++ constant -> a regex's text, built once (DS-1029)
        self.uses: set = set()  # what the class writes beside the checks: "pieces", "regex"
        self.guards: list = []  # the fields an enclosing if's condition finds written: (variable, field)
        self.branch: int = 0  # how many if branches the expression is in
        self.closures: dict = {}  # C++ name -> the set any over a closure reads, made once per walk (DS-1030)
        self.texts: dict = {}  # a text the check names (a binding over unknown(x), a value) -> its C++ local (DS-1031)
        self.sure: set = set()  # the fields the check's where finds written: (variable, field), readable anywhere (DS-1033)
        self.lists: dict = {}  # C++ name -> (variable, field, separator): unique(split(x.f, sep)), made once per binding
        self.members: dict = {}  # C++ constant -> an enum's values, in the domain's order, made once (DS-1033)
        self.absent: bool = False  # whether a value may be absent, so the binding said nothing (first of none)
        self.diagram_names: bool = False  # whether the check's messages name an entity without diagram: (DS-1047)
        self.records: set = set()  # the variables a filtered count binds to one of ds's Param records (DS-1063)
        self.wholes: dict = {}  # an int field's C++ local -> its variable: read once as a whole number (DS-1063)

    @staticmethod
    def q(text: str) -> str:
        return json.dumps(text, ensure_ascii=False)

    def key(self, text: str) -> str:
        """The constant holding `text`, made once."""
        name = "k" + Names.pascal(text if text else "empty")
        self.keys[name] = text
        return name

    def field_key(self, field: str) -> str:
        """The constant holding a field's name, the field kept as one the checks read (DS-1070)."""
        self.fields.add(field)
        return self.key(field)

    def expr(self, e: dict) -> str:
        """The C++ bool, text or C string of `e`."""
        if "lit" in e:
            return self.literal(e["lit"])
        if "enum" in e:
            return self.q(e["enum"])
        if "path" in e:
            return self.path(e["path"])
        if "call" in e:
            return self.call(e)
        if "quant" in e:
            return self.quantifier(e)
        return self.operation(e)

    def literal(self, value: object) -> str:
        if isinstance(value, bool):
            return "true" if value else "false"
        return self.q(str(value))

    def operation(self, e: dict) -> str:
        op = e.get("op")
        if op == "not":
            return f"!({self.expr(e['e'])})"
        if op in ("and", "or"):
            return f"({self.expr(e['l'])} {'&&' if op == 'and' else '||'} {self.expr(e['r'])})"
        if op in ("==", "!="):
            return self.equality(e, op)
        if op == "in":
            return self.among(e)
        if op in (">", "<", ">=", "<="):
            return f"({self.number(e['l'])} {op} {self.number(e['r'])})"
        raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")

    def equality(self, e: dict, op: str) -> str:
        """== or !=: two numbers compared as numbers when either side is one (DS-1063); else two texts, the literal on
        the right (std::string == const char*)."""
        if self.numeric(e["l"]) or self.numeric(e["r"]):
            return f"({self.number(e['l'])} {op} {self.number(e['r'])})"
        left, right = self.expr(e["l"]), self.expr(e["r"])
        if left.startswith('"') and right.startswith('"'):
            raise ValueError(f"ds checks have no form comparing two literals ({left} {op} {right})")
        if left.startswith('"'):
            left, right = right, left  # the text on the left: std::string == const char*
        return f"({left} {op} {right})"

    PARAM = {"name": "name", "type": "type", "default": "defaultValue"}  # a parameter record's keys, as ds's Param

    def number(self, e: dict) -> str:
        """A number: a whole literal, a count (DS-1029), a count of parameters that pass, or an int attribute, read as
        ds writes it, a whole number (DS-1063)."""
        if isinstance(e.get("lit"), int) and not isinstance(e["lit"], bool):
            return str(e["lit"])
        if e.get("call") == "count":
            return self.call(e)
        if e.get("quant") == "count":
            return self.count_where(e)
        path = e.get("path", [])
        if len(path) == 2 and path[0] in self.env and self.typed(path[0], path[1]) == "int":
            text = self.field(path[0], path[1])
            self.wholes[text] = path[0]
            self.uses.add("whole")
            return f"{text}_n"
        raise ValueError(f"ds checks have no number {json.dumps(e)[:80]}")

    def numeric(self, e: dict) -> bool:
        """Whether e is a number: a whole literal, a count, or an int attribute."""
        path = e.get("path", [])
        return (isinstance(e.get("lit"), int) and not isinstance(e["lit"], bool)) or e.get("call") == "count" \
            or e.get("quant") == "count" or (len(path) == 2 and path[0] in self.env and self.typed(path[0], path[1]) == "int")

    def typed(self, var: str, step: str) -> str | None:
        """The type an attribute of var's entity is declared with, or that every kind descending from it declares."""
        types = {a.get("type") if isinstance(a.get("type"), str) else None
                 for a in (self.domain.member(n, "attributes", step) for n in self.family(self.env[var])) if a is not None}
        return types.pop() if len(types) == 1 else None

    def family(self, entity: str) -> list[str]:
        """The entity, or, a base no kind of ds is, the entities of ds's kinds descending from it."""
        if self.domain.kind(entity):
            return [entity]
        return [n for n in self.domain.entities if self.domain.kind(n) and self.domain.descends(n, entity)]

    def params(self, var: str, step: str) -> bool:
        """Whether var.step is a parameter list, ds's Entity::params (DS-1052, DS-1063)."""
        return var in self.env and step == "params" and self.typed(var, step) == "params"

    def count_where(self, e: dict) -> str:
        """count(p in o.params where W): the parameters W holds of, ds's Param records, counted in one pass (DS-1063)."""
        path, p = e.get("in", {}).get("path", []), e.get("var", "")
        if len(path) != 2 or not self.params(path[0], path[1]):
            raise ValueError(f"ds checks have no count over {json.dumps(e.get('in'))[:60]}")
        if p in self.env or p in self.texts or p in self.records:
            raise ValueError(f"count binds {p}, a name the check already takes")
        self.records.add(p)
        where = self.expr(e["where"]) if e.get("where") else "true"
        self.records.discard(p)
        self.uses.add("params")
        return (f"static_cast<int>(std::count_if({path[0]}.params.begin(), {path[0]}.params.end(), "
                f"[&](const model::Param& {p}) {{ return {where}; }}))")

    def value(self, e: dict) -> str:
        """A value a message names: a number written as text, as ds writes one (std::to_string); any other as it is."""
        return f"std::to_string({self.number(e)})" if self.numeric(e) else self.expr(e)

    def among(self, e: dict) -> str:
        """`t in members(E)`: t is one of E's values, found in the constant made once (DS-1033); any other in is
        `"k" in unknown(x)`."""
        if e["r"].get("call") != "members":
            return self.undeclared(e)
        m = self.enum(e["r"]["args"])
        self.uses.add("members")
        return f"(std::find({m}.begin(), {m}.end(), {self.expr(e['l'])}) != {m}.end())"

    def undeclared(self, e: dict) -> str:
        """`"k" in unknown(x)`: x writes the field k and its kind does not declare it (DS-1028), as ds's metamodel says."""
        right = e["r"]
        if "lit" not in e["l"] or right.get("call") != "unknown" or len(right["args"]) != 1 or \
                len(right["args"][0].get("path", [])) != 1 or right["args"][0]["path"][0] not in self.env:
            raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")
        var, key = right["args"][0]["path"][0], self.field_key(str(e["l"]["lit"]))
        return f"({var}.fields.count({key}) != 0 && context.metamodel().fieldOf({var}.kind, {key}) == nullptr)"

    def path(self, path: list) -> str:
        """A variable's id, one of its fields, or a bare word: an enum value written where a value goes."""
        if len(path) == 1 and path[0] in self.texts:
            return self.texts[path[0]]
        if path[0] not in self.env:
            if len(path) == 1:
                return self.q(path[0])
            raise ValueError(f"ds checks have no path {'.'.join(path)}")
        if len(path) == 1:
            return self.identity(path[0])
        if len(path) > 2:
            raise ValueError(f"ds checks have no path {'.'.join(path)}")
        return self.field(path[0], path[1])

    def identity(self, var: str) -> str:
        """A variable as a message names it: its id, without diagram: in a code whose messages ds writes so
        (Identity::diagramName, which leaves any other id as it is; DS-1047)."""
        if not self.diagram_names:
            return f"{var}.id"
        self.uses.add("identity")
        return f"model::Identity({var}.id).diagramName()"

    def field(self, var: str, step: str) -> str:
        if step in ("id", "name"):
            return f"{var}.{step}"
        if self.domain.written_name.get(self.domain.kind(self.env[var])) == step:
            return f"{var}.name"  # ds keeps it as Entity::name, always written (DS-1047)
        a = self.domain.member(self.env[var], "attributes", step)
        if a is None:
            raise ValueError(f"{self.env[var]} has no attribute {step}")
        if a.get("type") == "bool":
            return f"{var}.has({self.field_key(step)})"  # ds keeps a bool attribute as a flag, written or not (R19, DS-1049)
        default = None
        if "default" in a:
            d = a["default"]
            default = self.key("" if isinstance(d, (list, dict)) else str(d).lower() if isinstance(d, bool) else str(d))
        if self.branch and (var, step) not in self.sure:
            return self.guarded(var, step)
        name = f"{var}_{step.replace('-', '_')}"
        self.reads.setdefault(name, (var, self.field_key(step), default))
        return name

    def assure(self, where: dict | None) -> None:
        """The fields the where finds written, written(x.f) and each and of them: read as any field, in an if branch
        too, as the binding holds only where they are (DS-1033)."""
        if not where:
            return
        if where.get("op") == "and":
            self.assure(where["l"])
            self.assure(where["r"])
        path = where.get("args", [{}])[0].get("path", []) if where.get("call") == "written" else []
        if len(path) == 2 and path[0] in self.env:
            self.sure.add(tuple(path))

    def guarded(self, var: str, step: str) -> str:
        """A field an if's branch reads: found where it is read, as the engine reads only the side chosen; the branch
        must be one an enclosing written(var.step) chose, so it is there (DS-1029)."""
        if (var, step) not in self.guards:
            raise ValueError(f"ds checks have no read of {var}.{step} in an if branch no written({var}.{step}) chose")
        return f"{var}.fields.find({self.field_key(step)})->second"

    def quantifier(self, e: dict) -> str:
        """any(s in closure(x.R) where W(s)): whether x reaches, at one step or more along R, an s where W holds, as the
        engine's closure reaches (the start only on a cycle). The ids from which one is reached are a set made once per
        walk, by one pass backwards along R from where W holds (DS-1030); W reads s alone, its fields only by written."""
        if e.get("quant") == "first":
            return self.first_of(e)
        if e.get("quant") == "any" and "path" in e.get("in", {}):
            return self.neighbour(e)
        var, step = self.closed(e)
        entity = self.env[var]
        kind, key, value = self.within(entity, step)
        w = DsExpressions(self.domain, {e["var"]: entity})
        w.branch = 1  # W is evaluated apart from the binding: a field it reads is refused, as no written() chose it
        where = w.expr(e["where"]) if e.get("where") else "true"
        self.fields |= w.fields  # what the closure's where reads, read by the check (DS-1070)
        spec = (self.domain.kind(entity), kind, key, value, e["var"], where, tuple(sorted(w.keys.items())),
                tuple(sorted(w.sets.items())))
        name = f"{step.replace('-', '_')}_reaching"
        while name in self.closures and self.closures[name] != spec:
            name += "_"
        self.closures[name] = spec
        self.uses.add("closure")
        return f"({name}.count({var}.id) != 0)"

    def neighbour(self, e: dict) -> str:
        """any(s in x.R where W(s)): whether x has, one step along its ref R or its inverse R, an s where W holds. The
        ids that have one are a set made once per walk, in one pass over R's relations (DS-1108). A where that opens with
        kind(s) == "<kind>" reads s as that kind, one R reaches, after it; s is otherwise the kind R reaches, when one."""
        path = e["in"]["path"]
        var, s = (path[0], e.get("var", "")) if len(path) == 2 else ("", "")
        if var not in self.env or s in self.env or s in self.texts or s in self.CLOSURE:
            raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")
        kind, x_end, s_end, reached = self.along(self.env[var], path[1])
        entity = self.narrowed(e.get("where"), s, reached)
        w = DsExpressions(self.domain, {s: entity})
        w.branch = 1  # W is evaluated apart from the binding: a field it reads is refused, as no written() chose it
        where = w.expr(e["where"]) if e.get("where") else "true"
        self.fields |= w.fields  # what the where reads, read by the check (DS-1070)
        self.uses |= w.uses  # the helpers it calls: a claim count's pieces (DS-1108)
        spec = ("", kind, x_end, s_end, s, where, tuple(sorted(w.keys.items())), tuple(sorted(w.sets.items())))
        name = f"{path[1].replace('-', '_')}_one"
        while name in self.closures and self.closures[name] != spec:
            name += "_"
        self.closures[name] = spec
        self.uses.add("closure")
        return f"({name}.count({var}.id) != 0)"

    def along(self, entity: str, step: str) -> tuple[str, str, str, list[str]]:
        """R from an entity: (ds's relation of R's name, the end x is at, the end s is at, the entities R reaches). x.R is
        a ref of x's (x -> s) or the inverse of one an s holds (s -> x); a ref ds keeps as contains is refused (DS-1096)."""
        ref = self.domain.member(entity, "refs", step)
        if ref is not None:
            self.kept_by_name(ref)
            return step, "from", "to", list(self.domain.targets(ref))
        ref = self.domain.inverse(entity, step)
        if ref is None:
            raise ValueError(f"{entity} has no ref or inverse {step}")
        self.kept_by_name(ref)
        holders = [n for n in self.domain.entities if self.domain.kind(n) and self.domain.member(n, "refs", ref["name"]) == ref]
        return ref["name"], "to", "from", holders

    def narrowed(self, where: dict | None, s: str, reached: list[str]) -> str:
        """The entity s is read as: the kind a where's opening kind(s) == "<kind>" names, one of those R reaches; or the
        one R reaches; refused, named, when R reaches several and no kind(s) says which."""
        word = self.opening_kind(where, s)
        if word is not None:
            found = [n for n in reached if self.domain.kind(n) and n.split(".")[-1].replace("-", "") == word]
            if len(found) != 1:
                raise ValueError(f"ds checks have no {s} of kind {word} along this ref")
            return found[0]
        if len(reached) == 1:
            return reached[0]
        raise ValueError(f"any over a ref that reaches {len(reached)} kinds reads {s} as one: open its where with kind({s}) == \"<kind>\"")

    @staticmethod
    def opening_kind(where: dict | None, s: str) -> str | None:
        """The kind a where opens with, kind(s) == "<kind>" alone or first of an and; None when it opens otherwise."""
        test = where.get("l", {}) if where and where.get("op") == "and" else where or {}
        left, right = test.get("l", {}), test.get("r", {})
        if test.get("op") != "==" or left.get("call") != "kind" or left.get("args") != [{"path": [s]}] or "lit" not in right:
            return None
        return str(right["lit"])

    def first_of(self, e: dict) -> str:
        """first(k in members(E) where W(k)): the first of E's values, in the domain's order, where W holds; none, and
        the binding is absent (DS-1033). Asked only when read: a lambda, called where it stands."""
        inner = e.get("in", {})
        k = e.get("var", "")
        if inner.get("call") != "members":
            raise ValueError(f"ds checks have no first over {json.dumps(inner)[:60]}")
        if k in self.env or k in self.texts or k in self.CLOSURE:
            raise ValueError(f"first binds {k}, a name the check already takes")
        m = self.enum(inner["args"])
        self.texts[k] = k
        where = self.expr(e["where"]) if e.get("where") else "true"
        del self.texts[k]
        self.absent = True
        return (f"[&]() -> const std::string& {{ for (const auto& {k} : {m}) if ({where}) return {k}; "
                f"absent = true; return {self.key('')}; }}()")

    def enum(self, args: list) -> str:
        """members(E): E's values in the domain's order, a constant made once."""
        path = args[0].get("path", []) if len(args) == 1 else []
        if len(path) != 1 or path[0] not in self.domain.enums:
            raise ValueError(f"ds checks have no members of {json.dumps(args)[:60]}")
        name = "kMembers" + Names.pascal(path[0])
        self.members[name] = list(self.domain.enums[path[0]])
        return name

    def closed(self, e: dict) -> tuple[str, str]:
        """The variable and the ref of any(s in closure(x.R) ...), refusing, named, any other shape (DS-1030)."""
        inner = e.get("in", {})
        args = inner.get("args", []) if inner.get("call") == "closure" else []
        path = args[0].get("path", []) if len(args) == 1 else []
        if e.get("quant") != "any" or len(path) != 2 or path[0] not in self.env or e.get("var") in self.env:
            raise ValueError(f"ds checks have no form {json.dumps(e)[:80]}")
        if e["var"] in self.CLOSURE:
            raise ValueError(f"any binds {e['var']}, a name the closure's making takes")
        return path[0], path[1]

    def within(self, entity: str, step: str) -> tuple[str, str, str]:
        """R from an entity to its own kind: (its relation's kind, the end a step back from s starts at, the end it
        reaches). x.R holds s when a relation goes from x to s (a ref) or from s to x (an inverse)."""
        ref = self.domain.member(entity, "refs", step)
        if ref is not None and self.domain.targets(ref) == [entity]:
            self.kept_by_name(ref)
            return step, "to", "from"
        ref = self.domain.inverse(entity, step)
        if ref is not None and self.domain.member(entity, "refs", ref["name"]) == ref and \
                self.domain.targets(ref) == [entity]:
            self.kept_by_name(ref)
            return ref["name"], "from", "to"
        raise ValueError(f"ds checks have no closure of {step} that leaves {entity}")

    @staticmethod
    def kept_by_name(ref: dict) -> None:
        """A read of R as ds's relation of R's name; refused for a ref ds keeps as contains, which has no relation of
        that name in ds (DS-1096)."""
        if ref.get("base") == "contains":
            raise ValueError(f"ds checks have no read of {ref['name']} but from its holder: ds keeps it as contains")

    def related(self, var: str, step: str) -> str | None:
        """The set of ids `var`'s ref `step` leaves from, or that its inverse `step` reaches; None when neither."""
        entity = self.env[var]
        ref = self.domain.member(entity, "refs", step)
        if ref is not None and ref.get("base") == "contains":
            # ds keeps R as contains (DiagramBinder relates a walkthrough to its steps so, DS-1096): x's members of
            # R's kinds by id, as a member binding reads them (DS-1049), so a contains of another kind is not R
            found = {k for t in self.domain.targets(ref) for k in self.domain.kinds(t)}
            name = f"{step.replace('-', '_')}_held"
            held = ("members", ("contains", tuple(k for k in self.domain.identity if k in found)))
            if self.sets.setdefault(name, held) != held:  # two refs of one name and other kinds: said, never merged
                raise ValueError(f"ds checks have no two reads of {step} as different members ({name})")
            return name
        if ref is not None:
            kind, end = step, "from"
        else:
            ref = self.domain.inverse(entity, step)
            if ref is None:
                return None
            self.kept_by_name(ref)
            kind, end = ref["name"], "to"
        name = f"{kind.replace('-', '_')}_{end}"
        self.sets[name] = (kind, end)
        return name

    def call(self, e: dict) -> str:
        fn, args = e["call"], e["args"]
        text = {"if": self.choice, "count": self.count, "matches": self.matches, "kind": self.kind, "unique": self.unique,
                "first": self.first, "stem": self.stem, "one-edit-apart": self.spelling, "plural": self.plural,
                "unqualified": self.unqualified, "join": self.join}.get(fn)
        if text is not None:
            return text(args)
        if fn not in ("empty", "written") or len(args) != 1 or len(args[0].get("path", [])) != 2:
            raise ValueError(f"ds checks have no call {fn}({json.dumps(args)[:60]})")
        return self.presence(fn, *args[0]["path"])

    def presence(self, fn: str, var: str, step: str) -> str:
        """empty(x.R) or written(x.f): whether x relates by R, or writes f; written(p.f) of a parameter record, whether
        ds's Param writes it (DS-1063)."""
        if var in self.records and fn == "written" and step in self.PARAM:
            return f"!{var}.{self.PARAM[step]}.empty()"  # a parameter's default, written or not (ds's Param)
        if var not in self.env:
            raise ValueError(f"ds checks have no path {var}.{step}")  # a variable the check does not bind here
        related = self.related(var, step)
        if related is not None:
            return f"({related}.count({var}.id) {'==' if fn == 'empty' else '!='} 0)"
        if fn == "written":
            return f"({var}.fields.find({self.field_key(step)}) != {var}.fields.end())"
        return f"{self.field(var, step)}.empty()"

    def choice(self, args: list) -> str:
        """if(c, a, b): a ternary, so only the side chosen is evaluated, as the engine's Calls::choice (DS-1029)."""
        if len(args) != 3:
            raise ValueError("ds checks have no if but if(condition, then, else)")
        cond = self.expr(args[0])
        path = args[0].get("args", [{}])[0].get("path", []) if args[0].get("call") == "written" else []
        self.branch += 1
        self.guards.append(tuple(path) if len(path) == 2 else None)
        then = self.expr(args[1])
        self.guards.pop()
        otherwise = self.expr(args[2])
        self.branch -= 1
        return f"({cond} ? {then} : {otherwise})"

    def kind(self, args: list) -> str:
        """kind(x): the word ds names x's kind by, its metamodel's nameOf (DS-1031)."""
        path = args[0].get("path", []) if len(args) == 1 else []
        if len(path) != 1 or path[0] not in self.env:
            raise ValueError(f"ds checks have no kind of {json.dumps(args)[:60]}")
        return f"context.metamodel().nameOf({path[0]}.kind)"

    def plural(self, args: list) -> str:
        """plural(n, one, many): one when n is 1, many otherwise (DS-1063)."""
        if len(args) != 3:
            raise ValueError("plural takes a number and two texts")
        return f"({self.number(args[0])} == 1 ? std::string({self.expr(args[1])}) : std::string({self.expr(args[2])}))"

    def count(self, args: list) -> str:
        """count(split(t, sep)): the parts of t at sep with more than spaces, counted in one pass with no copy, as many
        as the engine's Values::split gives (DS-1029); count(o.params): its parameters, ds's Entity::params (DS-1063)."""
        inner = args[0] if len(args) == 1 else {}
        path = inner.get("path", [])
        if len(path) == 2 and self.params(path[0], path[1]):
            return f"static_cast<int>({path[0]}.params.size())"
        if inner.get("call") == "unique":
            return f"{self.unique(inner['args'])}.size()"
        if inner.get("call") not in ("split", "split-outside-quotes") or len(inner["args"]) != 2 or \
                not isinstance(inner["args"][1].get("lit"), str):
            raise ValueError(f"ds checks have no count of {json.dumps(args)[:60]}")
        quoted = inner["call"] == "split-outside-quotes"  # a sep between double quotes not cutting (DS-1088)
        self.uses.add("quoted_pieces" if quoted else "pieces")
        return f"{'piecesOutsideQuotes' if quoted else 'pieces'}({self.expr(inner['args'][0])}, {self.q(inner['args'][1]['lit'])})"

    def unique(self, args: list) -> str:
        """unique(split(x.f, sep)): x.f's parts at sep, each once and sorted, a set made once per binding (DS-1033). In
        an if branch only of a field the where finds written: the set is made before the branch is chosen."""
        path, sep = self.split_of(args)
        if self.branch and tuple(path) not in self.sure:
            raise ValueError(f"ds checks have no unique of {'.'.join(path)} in an if branch: the where does not find it written")
        spec = (self.field(*path), sep)
        name = f"{path[0]}_{path[1].replace('-', '_')}_parts"
        while name in self.lists and self.lists[name] != spec:
            name += "_"
        self.lists[name] = spec
        self.uses.add("parts")
        return name

    def split_of(self, args: list) -> tuple[list, str]:
        """The field and the separator of unique(split(x.f, sep)), refusing, named, any other shape (DS-1033)."""
        inner = args[0] if len(args) == 1 else {}
        parts = inner.get("args", []) if inner.get("call") == "split" else []
        path = parts[0].get("path", []) if len(parts) == 2 and isinstance(parts[1].get("lit"), str) else []
        if len(path) != 2 or path[0] not in self.env:
            raise ValueError(f"ds checks have no unique of {json.dumps(args)[:60]}")
        return path, parts[1]["lit"]

    def first(self, args: list) -> str:
        """first(unique(...)): the set's first; none, and the binding is absent (DS-1033)."""
        if len(args) != 1 or args[0].get("call") != "unique":
            raise ValueError(f"ds checks have no first of {json.dumps(args)[:60]}")
        self.uses.add("first")
        self.absent = True
        return f"first({self.unique(args[0]['args'])}, absent)"

    def unqualified(self, args: list) -> str:
        """unqualified(t): a written type as the idea it commits to, ds's WrittenType::unqualified without the spaces,
        as InterfaceContracts compares two signatures (DS-958); of a text only, a list is join's."""
        if len(args) != 1 or args[0].get("call") == "each":
            raise ValueError(f"ds checks have no unqualified of {json.dumps(args)[:60]} but of a text, or joined")
        self.uses.add("idea")
        return f"idea({self.expr(args[0])})"

    def join(self, args: list) -> str:
        """join(unqualified(each(x.params, "type")), sep): x's parameters' types, each as its idea, joined by sep in
        their order, as InterfaceContracts writes a signature's (DS-958); any other list is refused, named."""
        inner = args[0] if len(args) == 2 and isinstance(args[1].get("lit"), str) else {}
        each = inner.get("args", [{}])[0] if inner.get("call") == "unqualified" and len(inner.get("args", [])) == 1 else {}
        of = each.get("args", []) if each.get("call") == "each" else []
        path = of[0].get("path", []) if len(of) == 2 and of[1].get("lit") == "type" else []
        if len(path) != 2 or not self.params(path[0], path[1]):
            raise ValueError(f"ds checks have no join of {json.dumps(args)[:80]} but of a parameter list's unqualified types")
        self.uses |= {"idea", "types"}
        return f"types({path[0]}.params, {self.q(args[1]['lit'])})"

    def stem(self, args: list) -> str:
        """stem(t): t without its trailing version (DS-1033)."""
        if len(args) != 1:
            raise ValueError(f"ds checks have no stem of {json.dumps(args)[:60]}")
        self.uses.add("stem")
        return f"stem({self.expr(args[0])})"

    def spelling(self, args: list) -> str:
        """one-edit-apart(a, b): ds's own Spelling::oneEditApart, which the engine's mirrors (DS-1033)."""
        if len(args) != 2:
            raise ValueError(f"ds checks have no one-edit-apart of {json.dumps(args)[:60]}")
        self.uses.add("spelling")
        return f"model::Spelling::oneEditApart({self.expr(args[0])}, {self.expr(args[1])})"

    def matches(self, args: list) -> str:
        """matches(t, "re"): std::regex_search, as the engine's, over a regex built once (DS-1029), one per pattern."""
        if len(args) != 2 or not isinstance(args[1].get("lit"), str):
            raise ValueError(f"ds checks have no matches of {json.dumps(args)[:60]}")
        made = [n for n, t in self.patterns.items() if t == args[1]["lit"]]  # one regex per pattern (DS-1033)
        name = made[0] if made else f"kPattern{len(self.patterns) + 1}"
        self.patterns[name] = args[1]["lit"]
        self.uses.add("regex")
        return f"std::regex_search({self.expr(args[0])}, {name})"

    @staticmethod
    def plain(text: str) -> str:
        """Text outside the keys as a message writes it: }} is one brace (the engine's Template::plain)."""
        return text.replace("}}", "}")

    def message(self, template: str) -> str:
        """The message: its text, and each {key} as a path reads it; {{ and }} write a brace (DS-1028). A key names a
        variable, one of its fields or a value, never a call: whatever may be absent is a value, made, and absent
        tested, before the finding is pushed (DS-1033)."""
        parts, i, text = [], 0, ""
        while (j := template.find("{", i)) >= 0:
            if template[j + 1:j + 2] == "{":
                text += self.plain(template[i:j]) + "{"
                i = j + 2
                continue
            k = template.find("}", j)
            parts += [self.q(text + self.plain(template[i:j])), self.path(template[j + 1:k].split("."))]
            text, i = "", k + 1
        parts.append(self.q(text + self.plain(template[i:])))
        return " + ".join(p for p in parts if p != '""') or '""'
