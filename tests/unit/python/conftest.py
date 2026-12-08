"""The generator's unit tests: driftdomain's src/ on the path, and a small IR every suite builds from."""
import copy
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "src"))

SMALL = {
    "ir": "dd-ir/0",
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
