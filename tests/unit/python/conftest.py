"""The generator's unit tests: driftdomain's src/ on the path, and a small IR every suite builds from."""
import copy
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "src"))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "support"))

from driftspec_domain import fetch  # noqa: E402


@pytest.fixture(scope="session")
def driftspec(tmp_path_factory) -> Path:
    """driftspec's domains/driftspec and mappings/driftspec.json at driftspec.pin (DS-1190), fetched once a session."""
    return fetch(tmp_path_factory.mktemp("driftspec-domain"))

# the core's bases as dd's reader writes them into every document (DS-1203)
BASES = {"entities": ["static", "dynamic", "logic", "view", "finding"],
         "relations": ["relation", "of", "constrains", "traces", "shows", "about", "raised-by"]}

SMALL = {
    "ir": "dd-ir/0",
    "bases": BASES,
    "traits": [],
    "layers": [],
    "domains": [{
        "name": "t",
        "enums": [{"name": "status", "values": ["draft", "approved"]}],
        "traits": [{"name": "kept", "enums": [], "attributes": [
            {"name": "owner", "type": "text", "optional": True, "rules": []}], "rules": [], "transitions": []}],
        "entities": [
            {"name": "item", "parent": "static", "traits": ["kept"],
             "attributes": [
                 {"name": "status", "type": {"enum": "status"}, "optional": False, "default": "draft", "rules": []},
                 {"name": "note", "type": "text", "optional": True, "rules": []},
                 {"name": "tags", "type": "list<text>", "optional": True, "rules": []}],
             "refs": [{"name": "uses", "target": "item", "min": 0, "max": None, "base": "depends",
                       "inverse": "used-by", "rules": []}],
             "rules": [{"name": "noted", "severity": "warning", "expr": {"call": "written", "args": [{"path": ["note"]}]},
                        "message": "{name} has no note"}]},
            {"name": "special", "parent": "item", "traits": [], "name_pattern": "^S-", "attributes": [], "refs": [],
             "rules": []},
        ],
        "checks": [{"code": "W-UNUSED", "severity": "warning", "for": [{"var": "i", "entity": "item"}],
                    "assert": {"mode": "never", "expr": {"call": "empty", "args": [{"path": ["i", "used-by"]}]}},
                    "message": "{i} is used by nothing"}],
    }],
}


@pytest.fixture
def small() -> dict:
    """A fresh copy of the small IR: two kinds (special descends from item), an enum, a trait, a ref with its
    inverse, a rule and a check."""
    return copy.deepcopy(SMALL)


@pytest.fixture
def model(small):
    from driftdomain.ir.model import Model

    return Model(small)


DS_SMALL = {
    "ir": "dd-ir/0",
    "bases": BASES,
    "traits": [],
    "domains": [{
        "name": "driftspec",
        "enums": [{"name": "common.status", "values": ["draft", "approved"]},
                  {"name": "artefacts.method", "values": ["test", "review"]}],
        "traits": [{"name": "artefacts.holds-verifications", "attributes": [], "refs": [
            {"name": "verifications", "target": "artefacts.verification", "min": 0, "max": None, "base": "contains",
             "inverse": "holder", "rules": []}]},
                   # the artefact lifecycle: a trait, on the kinds' own bases (DS-1203)
                   {"name": "common.lifecycle", "attributes": [
                       {"name": "title", "type": "text", "optional": True, "meaning": "one sentence"},
                       {"name": "status", "type": {"enum": "common.status"}, "optional": True, "meaning": "draft or approved"}],
                    "refs": []}],
        "entities": [
            {"name": "common.structure", "parent": "static", "abstract": True, "traits": [], "module": ["common"],
             "attributes": [], "refs": []},
            {"name": "structure.package", "parent": "common.structure", "traits": ["artefacts.holds-verifications"],
             "module": ["structure"], "attributes": [], "refs": []},
            {"name": "artefacts.requirement", "parent": "static", "traits": ["common.lifecycle", "artefacts.holds-verifications"],
             "module": ["artefacts"], "meaning": "what it promises", "attributes": [
                 {"name": "extension", "type": "bool", "optional": False, "default": False}], "refs": []},
            {"name": "artefacts.verification", "parent": "logic", "traits": ["common.lifecycle"], "module": ["artefacts"],
             "meaning": "how it is proved", "attributes": [
                 {"name": "method", "type": {"enum": "artefacts.method"}, "optional": True, "meaning": "test or review"},
                 {"name": "tests", "type": "names", "optional": False, "default": [], "meaning": "the tests"},
                 {"name": "escape", "type": "map<text, text>", "optional": False, "default": {}, "source": "derived",
                  "meaning": "how it escapes"}],
             "refs": [{"name": "verifies", "target": "artefacts.requirement", "min": 0, "max": None, "base": "traces",
                       "inverse": "verified-by", "rules": []}]},
        ],
        "checks": [
            {"code": "W-REQ-NO-VERIFICATION", "severity": "coverage", "for": [{"var": "r", "entity": "artefacts.requirement"}],
             "where": {"op": "==", "l": {"path": ["r", "status"]}, "r": {"enum": "approved"}},
             "assert": {"mode": "never", "expr": {"call": "empty", "args": [{"path": ["r", "verified-by"]}]}},
             "message": "{r} is approved and nothing verifies it"},
            {"code": "W-VER-NO-TEST", "severity": "coverage", "for": [{"var": "v", "entity": "artefacts.verification"}],
             "where": {"op": "==", "l": {"path": ["v", "method"]}, "r": {"path": ["test"]}},
             "assert": {"mode": "never", "expr": {"call": "empty", "args": [{"path": ["v", "tests"]}]}},
             "message": "{v} verifies by test but names no tests"},
            {"code": "E-CYCLE", "severity": "error", "for": [{"var": "r", "entity": "artefacts.requirement"}],
             "assert": {"mode": "always", "expr": {"call": "no-cycle", "args": [{"path": ["r", "verified-by"]}]}},
             "message": "{r} cycles"},
        ],
    }],
}

DS_MAPPING = {"identity": ["Package", "Requirement", "Verification"], "parents": {}}


@pytest.fixture
def ds_domain():
    from driftdomain.ir.dsdomain import DsDomain

    return DsDomain(copy.deepcopy(DS_SMALL), copy.deepcopy(DS_MAPPING))


# E-MSG-ARITY's forms over a small domain (DS-1063): a message calling a base of two kinds of ds, params as records
PARAMS = {"name": "params", "type": "params", "optional": False, "default": []}
ARITY = {"code": "E-MSG-ARITY", "severity": "error",
         "for": [{"var": "m", "entity": "behaviour.message"}, {"var": "o", "in": {"path": ["m", "calls"]}}],
         "where": {"op": "and", "l": {"call": "written", "args": [{"path": ["m", "argc"]}]},
                   "r": {"op": "<", "l": {"quant": "count", "in": {"path": ["o", "params"]}, "var": "p",
                                          "where": {"op": "not", "e": {"call": "written", "args": [{"path": ["p", "default"]}]}}},
                         "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}},
         "assert": {"mode": "always", "expr": {"op": "<=", "l": {"path": ["m", "argc"]},
                                               "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}},
         "subject": {"path": ["o"]}, "place": {"path": ["m"]},
         "values": {"most": {"call": "count", "args": [{"path": ["o", "params"]}]},
                    "s": {"call": "plural", "args": [{"call": "count", "args": [{"path": ["o", "params"]}]}, {"lit": ""}, {"lit": "s"}]}},
         "message": "{o} takes {most} parameter{s}, {m.argc} given"}


def arity_domain(check: dict | None = None):
    """The small ds domain with a message that calls a callable, a base of operations and functions, each with params."""
    ir = copy.deepcopy(DS_SMALL)
    d = ir["domains"][0]
    d["entities"] += [
        {"name": "common.callable", "parent": "static", "traits": [], "module": ["common"], "attributes": [], "refs": []},
        {"name": "structure.members.operation", "parent": "common.callable", "traits": [], "module": ["structure"],
         "attributes": [copy.deepcopy(PARAMS)], "refs": []},
        {"name": "structure.function", "parent": "common.callable", "traits": [], "module": ["structure"],
         "attributes": [copy.deepcopy(PARAMS)], "refs": []},
        {"name": "behaviour.message", "parent": "static", "traits": [], "module": ["behaviour"],
         "attributes": [{"name": "argc", "type": "int", "optional": True}],
         "refs": [{"name": "calls", "target": "common.callable", "min": 0, "max": 1, "base": "depends",
                   "inverse": "called-by", "rules": []}]}]
    d["checks"].append(copy.deepcopy(check or ARITY))
    mapping = copy.deepcopy(DS_MAPPING)
    mapping["identity"] += ["Operation", "Function", "Message"]
    from driftdomain.ir.dsdomain import DsDomain

    return DsDomain(ir, mapping)


# W-INTERFACE-SIGNATURE's forms over a small domain (DS-958): a chain of bindings, a class's realised interfaces, their
# operations, and the method of each one's name ds's Resolver::member finds; the check as the driftspec domain writes it


def _types(v: str) -> dict:
    return {"call": "join", "args": [{"call": "unqualified", "args": [{"call": "each", "args": [{"path": [v, "params"]}, {"lit": "type"}]}]},
                                      {"lit": ", "}]}


def _returns(v: str) -> dict:
    return {"call": "if", "args": [{"call": "written", "args": [{"path": [v, "returns"]}]},
                                    {"call": "unqualified", "args": [{"path": [v, "returns"]}]}, {"lit": ""}]}


SIGNATURE = {"code": "W-INTERFACE-SIGNATURE", "severity": "warning",
             "for": [{"var": "c", "entity": "structure.class"}, {"var": "i", "in": {"path": ["c", "realises"]}}, {"var": "o", "in": {"path": ["i", "operations"]}}, {"var": "m", "in": {"call": "member", "args": [{"path": ["c", "inherits"]}, {"path": ["o"]}]}}],
             "where": {"op": "==", "l": {"call": "kind", "args": [{"path": ["m"]}]}, "r": {"lit": "method"}},
             "assert": {"mode": "always", "expr": {"op": "and", "l": {"op": "==", "l": _types("m"), "r": _types("o")},
                                                   "r": {"op": "==", "l": _returns("m"), "r": _returns("o")}}},
             "values": {"takes": _types("m"), "gives": _returns("m"), "wants": _types("o"), "promised": _returns("o")},
             "subject": {"path": ["m"]}, "place": {"path": ["m"]},
             "message": "{m} takes and gives ({takes}) -> {gives}, and {o}, which {c} realises, takes and gives ({wants}) -> {promised}"}
RETURNS = {"name": "returns", "type": "type", "optional": True}


def signature_domain(check: dict | None = None):
    """The small ds domain with classes that realise interfaces and inherit classes, methods and operations with params
    and returns."""
    ir = copy.deepcopy(DS_SMALL)
    d = ir["domains"][0]
    member = {"traits": [], "module": ["structure"], "attributes": [copy.deepcopy(PARAMS), copy.deepcopy(RETURNS)], "refs": []}
    d["entities"] += [
        {"name": "structure.members.method", "parent": "static", **copy.deepcopy(member)},
        {"name": "structure.members.operation", "parent": "static", **copy.deepcopy(member)},
        {"name": "structure.members.attribute", "parent": "static", "traits": [], "module": ["structure"], "attributes": [], "refs": []},
        {"name": "structure.interface", "parent": "static", "traits": [], "module": ["structure"], "attributes": [],
         "refs": [{"name": "operations", "target": "structure.members.operation", "min": 0, "max": None, "base": "contains",
                   "inverse": "holder", "rules": []}]},
        {"name": "structure.class", "parent": "static", "traits": [], "module": ["structure"], "attributes": [],
         "refs": [{"name": "methods", "target": "structure.members.method", "min": 0, "max": None, "base": "contains",
                   "inverse": "holder", "rules": []},
                  {"name": "attributes", "target": "structure.members.attribute", "min": 0, "max": None, "base": "contains",
                   "inverse": "holder", "rules": []},
                  {"name": "realises", "target": "structure.interface", "min": 0, "max": None, "base": "depends",
                   "inverse": "realised-by", "rules": []},
                  {"name": "inherits", "target": "structure.class", "min": 0, "max": None, "base": "depends",
                   "inverse": "derived-by", "rules": []}]}]
    d["checks"].append(copy.deepcopy(check or SIGNATURE))
    mapping = copy.deepcopy(DS_MAPPING)
    mapping["identity"] += ["Class", "Interface", "Method", "Operation", "Attribute"]
    from driftdomain.ir.dsdomain import DsDomain

    return DsDomain(ir, mapping)
