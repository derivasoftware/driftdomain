"""An IR expression as typed C++ over the generated store."""
from __future__ import annotations

import json

from driftdomain.ir.attribute import Attribute
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.names import Names


class Expressions:
    """C++ for an expression and its type. An environment maps a variable to (its C++ id expression, its qualified
    kind); a rule's own instance is the variable ''. A type is a tuple: ("bool",), ("int",), ("float",), ("text",),
    ("enumlit",), ("enum", Enumeration), ("entity", kind), ("set", kind), ("list", type text), and what only path and raw give, ("enums",
    Enumeration), a list or a set of an enum's values."""

    PRIMITIVE_TYPES = {"text": "text", "date": "text", "duration": "text", "int": "int", "float": "float",
                       "bool": "bool"}
    COMBINE = {"and": "l && r", "or": "l || r", "implies": "!l || r"}
    MIRROR = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}

    def __init__(self, model: Model, members: Members):
        from driftdomain.ir.calls import Calls
        from driftdomain.ir.quantifiers import Quantifiers

        self.model: Model = model
        self.members: Members = members
        self.calls: Calls = Calls(self)
        self.quantifiers: Quantifiers = Quantifiers(self)
        self.named: dict[str, str] = {}  # an element of a ref, bound by a written name: its id variable -> its name variable
        self.texts = {"enum": self._enum_text, "int": lambda c, t, d: f"std::to_string({c})",
                      "float": lambda c, t, d: f"drift::dd::store::StoreBase::number({c})",
                      "bool": lambda c, t, d: f"std::string(({c}) ? \"true\" : \"false\")",
                      "entity": self._shown, "set": self._shown, "text": lambda c, t, d: c,
                      "list": lambda c, t, d: f"drift::dd::store::Values::joined({c})",
                      "json": lambda c, t, d: f"drift::dd::store::Values::textOf({c})"}

    def expr(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """C++ code for an expression and its type."""
        if "lit" in e:
            return self.literal(e["lit"])
        if "enum" in e:
            return e["enum"], ("enumlit",)
        if "path" in e:
            return self.as_texts(*self.path(e["path"], env))
        if "call" in e:
            return self.calls.call(e, env, domain)
        if "quant" in e:
            return self.quantifiers.quantifier(e, env, domain)
        return self.operation(e, env, domain)

    def raw(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """As expr, but a collection of an enum's values is the store's own, of type ("enums", Enumeration): for what reads
        it with no need of its members' texts."""
        return self.path(e["path"], env) if "path" in e else self.expr(e, env, domain)

    @staticmethod
    def as_texts(code: str, t: tuple) -> tuple[str, tuple]:
        """A collection of an enum's values as the engine reads it, a list of their texts (DS-1382); anything else as it is."""
        return (f"drift::dd::store::Values::texts({code})", ("list", "list<text>")) if t[0] == "enums" else (code, t)

    @staticmethod
    def literal(v: object) -> tuple[str, tuple]:
        """A literal as written: a bool, a number, a list of texts or a text."""
        if isinstance(v, bool):
            return ("true" if v else "false"), ("bool",)
        if isinstance(v, int):
            return str(v), ("int",)
        if isinstance(v, float):
            return repr(v), ("float",)
        if isinstance(v, list):
            return "std::vector<std::string>{" + ", ".join(Names.string(x) for x in v) + "}", ("list", "list<text>")
        return Names.string(v), ("text",)

    def operation(self, e: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """not, and, or, implies, or a comparison."""
        op = e["op"]
        if op == "not":
            c, _ = self.expr(e["e"], env, domain)
            return f"(!({c}))", ("bool",)
        if op in self.COMBINE:
            l, _ = self.expr(e["l"], env, domain)
            r, _ = self.expr(e["r"], env, domain)
            # eager, as the engine: both sides are evaluated, so an absent read on
            # either skips the binding even when the other side would already decide
            return f"([&] {{ const bool l = {l}; const bool r = {r}; return {self.COMBINE[op]}; }}())", ("bool",)
        if op == "in":
            return self.among(e["l"], e["r"], env, domain)
        return self.compare(op, e["l"], e["r"], env, domain)

    def among(self, le: dict, re_: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """l in r (Evaluator::among): an entity in a set; in a list, the value, an entity's name or an enum's text;
        anything else is in nothing."""
        l, lt = self.expr(le, env, domain)
        r, rt = self.expr(re_, env, domain)
        if rt[0] == "set" and lt[0] == "entity":
            return f"drift::dd::store::StoreBase::contains({r}, {l})", ("bool",)
        element = self.PRIMITIVE_TYPES.get(self.quantifiers.element_name(rt[1])) if rt[0] == "list" else None
        found = self._in_list(l, lt, r, element, domain) if element else None
        return found or f"(static_cast<void>({l}), static_cast<void>({r}), false)", ("bool",)

    def _in_list(self, l: str, lt: tuple, r: str, element: str, domain: str) -> str | None:
        """l among a list of `element` values, as the engine's needle: an entity by its name, an enum by its text, a
        record's value as written; None when l can be no member."""
        if element == "text" and lt[0] in ("text", "entity", "enum"):
            needle = self._name(l) if lt[0] == "entity" else self.text_of(l, lt, domain)
            return f"drift::dd::store::Values::among({r}, {needle})"
        if lt[0] == "json":
            return f"drift::dd::store::Values::amongJson({r}, {l})"
        return f"drift::dd::store::Values::among({r}, {l})" if element == lt[0] else None

    def _name(self, code: str) -> str:
        """An instance's bare name; an element bound to a name nothing holds, that name."""
        return f"({code} >= 0 ? at({code}).name : {self.named[code]})" if code in self.named else f"at({code}).name"

    def compare(self, op: str, le: dict, re_: dict, env: dict, domain: str) -> tuple[str, tuple]:
        """A comparison: an enum value with an enum literal, a set with an entity or a set, or two values."""
        l, lt = self.expr(le, env, domain)
        r, rt = self.expr(re_, env, domain)
        if (lt[0], rt[0]) == ("enumlit", "enum"):
            l, lt, r, rt = r, rt, l, lt
            op = self.MIRROR.get(op, op)
        if rt[0] == "enumlit":
            if lt[0] != "enum":
                raise ValueError("an enum value compared with something that is no enum")
            r = f"{lt[1].cpp}::{Names.member(r)}"
        if "json" in (lt[0], rt[0]):  # a record's value: both sides read as the engine's literals
            if {lt[0], rt[0]} - {"json", "text", "int", "float", "bool"}:
                raise ValueError(f"a record's value compared with a {rt[0] if lt[0] == 'json' else lt[0]}")
            return f"drift::dd::store::Values::compare({json.dumps(op)}, drift::dd::store::Ojson({l}), drift::dd::store::Ojson({r}))", ("bool",)
        if (lt[0], rt[0]) == ("entity", "set"):
            l, lt, r, rt = r, rt, l, lt
        if lt[0] == "set" and rt[0] in ("entity", "set"):
            return self._set_compare(op, l, r, rt[0])
        return f"({l} {op} {r})", ("bool",)

    @staticmethod
    def _set_compare(op: str, l: str, r: str, right: str) -> tuple[str, tuple]:
        if right == "entity" and op not in ("==", "!="):
            raise ValueError("a set is only compared by == or !=")
        c = f"drift::dd::store::StoreBase::contains({l}, {r})" if right == "entity" else f"drift::dd::store::StoreBase::same({l}, {r})"
        return (c if op == "==" else f"(!{c})"), ("bool",)

    @staticmethod
    def walk(path: list[str], env: dict) -> tuple[str, str, list[str]]:
        """(id code, kind) of the entity the path starts from, and the steps left."""
        if path and path[0] in env and path[0] != "":
            idc, kind = env[path[0]]
            return idc, kind, path[1:]
        idc, kind = env[""]
        return idc, kind, path

    def elements(self, collection: dict, env: dict, domain: str, var: str) -> tuple[str, object]:
        """The head of a loop binding `var` to each member of a collection, and what `var` is (a kind, or a value's
        type), as the engine's Evaluator::elements: a bound entity's ref by the names it writes, in their order, each
        the instance it names or, naming none the ref holds, the name itself (id -1); anything else by its members."""
        path = collection.get("path", [])
        bound = env.get(path[0]) if len(path) == 2 else None
        ref = self.model.ref(bound[1], path[1]) if bound and isinstance(bound[1], str) and "|" not in bound[1] else None
        if ref:
            idc, name = self.sure(bound[0]), f"{var}_name"
            self.named[var] = name
            return (f"for (const std::string& {name} : wrote({idc}, {json.dumps(ref.name)})) "
                    f"if (const int {var} = named({ref.table}.targets({idc}), {name}); true)"), ref.target
        # bound otherwise, var names no name it was written by: a ref binding of an earlier check that took the same
        # variable left its name behind, and the message would show that (DS-958)
        self.named.pop(var, None)
        code, t = self.expr(collection, env, domain)
        if t[0] == "json":  # a record's list value: its members as written
            return f"for (const drift::dd::store::Ojson& {var} : drift::dd::store::Values::items({code}))", ("json",)
        if t[0] == "set":
            return f"for (int {var} : {code})", t[1]
        if t[0] == "list":
            return f"for (const auto& {var} : {code})", self.quantifiers.element(t[1])
        raise ValueError(f"a binding ranges over a ref or a list, not a {t[0]}: {json.dumps(collection)[:60]}")

    def sure(self, idc: str) -> str:
        """An instance read through: an element bound to a name nothing loaded holds throws Skip (reads as absent)."""
        return f"drift::dd::store::StoreBase::entity({idc})" if idc in self.named else idc

    def path(self, path: list[str], env: dict) -> tuple[str, tuple]:
        """An entity, or one step from it: its name, an attribute, a ref's targets or an inverse's sources."""
        idc, kind, rest = self.walk(path, env)
        if isinstance(kind, tuple):  # a variable over a list's values, or a record
            if rest and kind == ("json",):  # a record's field (Evaluator::elementMember: one step)
                return f"drift::dd::store::Values::field({idc}, {json.dumps(rest[0])})", ("json",)
            if rest:
                raise ValueError(f"{path[0]} is a value: it has no {rest[0]}")
            return idc, kind
        if not rest:
            return idc, ("entity", kind)
        if len(rest) > 1:
            raise ValueError(f"a path goes one step from an entity: {'.'.join(path)}")
        return self.step(self.sure(idc), kind, rest[0])

    def step(self, idc: str, kind: str, step: str) -> tuple[str, tuple]:
        """One step from the entity `idc` of `kind`."""
        if step == "name":
            return f"at({idc}).name", ("text",)
        if "|" in kind:
            return self.union_step(idc, kind, step)
        a = self.model.attribute(kind, step)
        if a:
            name = self.members.getter(self.model.kinds[kind], a)
            return f"{name}({idc})", self.attribute_type(a)
        r = self.model.ref(kind, step)
        if r:
            return f"{r.table}.targets({idc})", ("set", r.target)
        invs = self.model.inverses(kind, step)
        if invs:
            owners = "|".join(dict.fromkeys(r.owner for r in invs))
            return self.across(invs, "sources", idc), ("set", owners)
        return self.descendant_step(idc, kind, step)

    def descendant_step(self, idc: str, kind: str, step: str) -> tuple[str, tuple]:
        """An attribute the kind does not declare but kinds derived from it do: each one's getter, chosen by the
        instance's kind; an instance of a kind that declares none reads it as absent (Evaluator::attributeValue)."""
        branches, typ = [], None
        for k in self.model.concrete(kind):
            a = self.model.attribute(k.qname, step)
            if not a:
                continue
            if typ and self.attribute_type(a) != typ:
                raise ValueError(f"{kind} reads {step}, which the kinds derived from it type apart")
            typ = self.attribute_type(a)
            branches.append(f"at({idc}).kind == {self.members.kind_index(k)} ? {self.members.getter(k, a)}({idc}) : ")
        if not branches:
            raise ValueError(f"{kind} has no attribute or ref {step}")
        return f"({''.join(branches)}throw drift::dd::store::Skip{{}})", typ

    @staticmethod
    def across(refs: list, side: str, idc: str) -> str:
        """One relation's targets or sources of idc, or, for an inverse several relations share (a trait's ref), the
        union of theirs, sorted and each once."""
        if len(refs) == 1:
            return f"{refs[0].table}.{side}({idc})"
        tables = ", ".join(f"&{r.table}" for r in refs)
        return f"drift::dd::store::Relation::{side}_of({{{tables}}}, {idc})"

    def union_step(self, idc: str, kinds: str, step: str) -> tuple[str, tuple]:
        """An attribute read through a variable of several kinds (DS-956): each kind's own getter, chosen by the
        instance's kind; the engine has checked at load that every kind types it alike. An instance of a kind that does
        not declare it reads it as absent, as Evaluator::attributeValue does (DS-1108: a rule's holds, read through
        governs, which reaches every constrainable kind); none declaring it is refused, named."""
        branches, typ = [], None
        for kind in kinds.split("|"):
            a = self.model.attribute(kind, step)
            if not a:
                continue
            if typ and self.attribute_type(a) != typ:
                raise ValueError(f"{kinds} reads {step}, which its kinds type apart")
            typ = self.attribute_type(a)
            test = " || ".join(f"at({idc}).kind == {self.members.kind_index(k)}" for k in self.model.concrete(kind))
            branches.append((test or "false", f"{self.members.getter(self.model.kinds[kind], a)}({idc})"))
        if not branches:
            raise ValueError(f"{kinds} reads {step}, which none of them has")
        code = "throw drift::dd::store::Skip{}"
        for test, read in reversed(branches):
            code = f"(({test}) ? {read} : {code})"
        return code, typ

    def attribute_type(self, a: Attribute) -> tuple:
        """The type an attribute's value has in an expression."""
        if a.enum:
            return ("enum", a.enum)
        if a.closed:
            return ("enums", a.closed)
        if str(a.type).startswith(("list<", "set<", "map<")):
            return ("list", str(a.type))
        return (self.PRIMITIVE_TYPES.get(str(a.type), "float"),)

    # ---- message templates -------------------------------------------------------------------------------------------
    def text_of(self, code: str, t: tuple, domain: str) -> str:
        """C++ for the text a message writes of a value."""
        if t[0] not in self.texts:
            raise ValueError(f"a message cannot write a {t[0]}")
        return self.texts[t[0]](code, t, domain)

    @staticmethod
    def _enum_text(code: str, t: tuple, domain: str) -> str:
        names = "{" + ", ".join(json.dumps(v) for v in t[1].values) + "}"
        return f"std::vector<std::string>{names}[static_cast<std::size_t>({code})]"

    def _shown(self, code: str, t: tuple, domain: str) -> str:
        if code in self.named:  # an element bound to a name nothing loaded holds writes that name
            return f"({code} >= 0 ? shown({code}, {json.dumps(domain)}) : {self.named[code]})"
        return f"shown({code}, {json.dumps(domain)})"

    @staticmethod
    def keys(template: str) -> list[str]:
        """The {keys} a message template reads, each once, in order."""
        keys = []
        i = 0
        while (i := template.find("{", i)) >= 0:
            if template[i + 1:i + 2] == "{":  # {{ writes a brace (the engine's Template::fill)
                i += 2
                continue
            j = template.find("}", i)
            if j < 0:
                break
            keys.append(template[i + 1:j])
            i = j + 1
        return list(dict.fromkeys(keys))

    def message(self, template: str, env: dict, domain: str, extra: dict[str, str]) -> str:
        """A lambda filling the template's keys at run time."""
        branches = []
        for key in self.keys(template):
            val = self.key_text(key, env, domain, extra)
            branches.append(f"if (k == {json.dumps(key)}) {{ try {{ return {val}; }} catch (const drift::dd::store::Skip&) "
                            f"{{ return std::string(); }} }}")
        body = " ".join(branches)
        return (f"drift::dd::store::Values::fill({Names.string(template)}, [&](const std::string& k) -> std::string {{ {body} "
                f"return \"{{\" + k + \"}}\"; }})")

    def key_text(self, key: str, env: dict, domain: str, extra: dict[str, str]) -> str:
        """C++ for the text one key of a message writes."""
        if key in extra:
            return extra[key]
        if key == "name":
            return f"shown({env[''][0]}, {json.dumps(domain)})"
        code, t = self.as_texts(*self.path(key.split("."), env))
        return self.text_of(code, t, domain)
