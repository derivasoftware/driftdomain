"""The Python generator over real domains (DS-1170): the module it writes for the small shop domain is byte for byte the
one checked in beside it, and the one it writes for driftspec, read by dd, imports and holds the domain's kinds. The
driftspec case skips saying why when there is no dd."""
import json
import subprocess
import sys
import types
from pathlib import Path

import pytest

from driftdomain.ir.model import Model
from driftdomain.ir.pygenerator import PyGenerator

pytest.importorskip("pydantic", reason="the generated module imports pydantic")
Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed

FIXTURES = Path(__file__).resolve().parents[2] / "fixtures" / "pygenerator"
SHOP = "tests/fixtures/pygenerator/shop.ir.json"


def loaded(text: str, name: str) -> types.ModuleType:
    """The generated module, imported under the name."""
    module = types.ModuleType(name)
    sys.modules[name] = module
    exec(compile(text, f"{name}.py", "exec"), module.__dict__)
    return module


@pytest.fixture(scope="module")
def driftspec() -> Model:
    """The driftspec domain as dd reads it."""
    installed = Installed()
    if not installed.dd().exists():
        pytest.skip(f"no dd at {installed.dd()}")
    read = subprocess.run([str(installed.dd()), "read", str(installed.domains() / "driftspec")], capture_output=True,
                          check=True)
    return Model(json.loads(read.stdout))


class TestPyGeneratorDomain:
    def test_the_shop_module_is_the_one_checked_in(self, monkeypatch):
        """REQ-01685-1: regenerate with python -m driftdomain.ir.pygenerator tests/fixtures/pygenerator/shop.ir.json
        --out tests/fixtures/pygenerator/shop.py --source tests/fixtures/pygenerator/shop.ir.json --revision 0000000."""
        from driftdomain.ir.generator import Generator

        monkeypatch.setattr(Generator, "version", classmethod(lambda cls: "0.1.120"))
        text = PyGenerator(Model.read(FIXTURES / "shop.ir.json"), SHOP, "0000000").text()
        assert text == (FIXTURES / "shop.py").read_text(encoding="utf-8")

    def test_the_shop_module_types_its_fields_and_follows_its_refs(self):
        """REQ-01685-1, REQ-01686-1: enums, sets, aliases, an abstract base refused, refs both ways."""
        m = loaded((FIXTURES / "shop.py").read_text(encoding="utf-8"), "shop_kinds")
        item = m.Item.model_validate({"id": "i1", "price-per-unit": 2.5, "tags": ["sale"], "class": "a"})
        order = m.Order(id="o1", count=1, lines=["i1"], watched=True, watched_ids=["i1"])
        m.Index([item, order])
        assert (item.status, item.tags, item.class_) == (m.Status.OPEN, frozenset({m.Tag.SALE}), "a")
        assert order.lines == (item,) and item.ordered_in == (order,)
        assert order.watched is True and order.watched_ref == (item,) and item.watched_by == (order,)
        with pytest.raises(TypeError, match="Thing is abstract"):
            m.Thing(id="t")

    def test_the_driftspec_module_has_a_class_per_kind_based_on_its_parent(self, driftspec):
        """REQ-01685-1, REQ-01687-1: KINDS is the domain's kinds; each class's base is its parent's class."""
        m = loaded(PyGenerator(driftspec, "domains/driftspec").text(), "driftspec_kinds")
        assert list(m.KINDS) == [k.qname for k in driftspec.order]
        for qname, cls in m.KINDS.items():
            parent = driftspec.kinds[qname].parent
            assert cls.__bases__ == ((m.KINDS[parent],) if parent else (m.DomainEntity,))
            assert cls.dd_abstract == driftspec.kinds[qname].abstract
            assert cls.model_json_schema()["title"] == cls.__name__
            assert {field for _, field in m.REFS[qname]} <= set(cls.model_fields), qname

    def test_driftspec_entities_follow_their_refs_and_a_user_subclass_validates(self, driftspec):
        """REQ-01686-1: a requirement and its verification, through an Index; a subclass adds a field."""
        m = loaded(PyGenerator(driftspec, "domains/driftspec").text(), "driftspec_kinds")
        req = m.Requirement.model_validate({"id": "REQ-1", "status": "draft"})
        ver = m.Verification.model_validate({"id": "VER-1", "verifies": ["REQ-1"], "tests": ["t::a"]})
        m.Index([req, ver])
        assert ver.verifies_ids == ("REQ-1",) and ver.verifies == (req,) and req.verified_by == (ver,)

        class Owned(m.Class):
            team: str = "core"

        assert Owned.model_validate({"id": "p@m::C", "name": "C"}).team == "core"
