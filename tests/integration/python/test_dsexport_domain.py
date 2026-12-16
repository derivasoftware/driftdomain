"""dsexport's tables against the driftspec domain they write for (DS-1045): each kind it maps is one of the domain's, and
the fields it splits are, per kind, the ones the domain types a list of texts or a set. The domain is read by dd (the
wheel's or a checkout's build/dd); skips saying why when there is none."""
import json
import subprocess
from pathlib import Path

import pytest

from driftdomain.ir.dsexport import DsExport
from driftdomain.ir.model import Model

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed

# what ds's export says of its metamodel, recorded beside the conformance case (its README says how)
METAMODEL = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "driftspec" / "ds" / "metamodel.json"


@pytest.fixture(scope="module")
def model(driftspec):
    """The driftspec domain as dd reads it (driftspec's, at driftspec.pin)."""
    installed = Installed()
    if not installed.dd().exists():
        pytest.skip(f"no dd at {installed.dd()}")
    read = subprocess.run([str(installed.dd()), "read", str(driftspec / "domains" / "driftspec")], capture_output=True,
                          check=True)
    return Model(json.loads(read.stdout))


class TestDsExportDomain:
    def test_each_kind_maps_to_one_of_the_domains_and_splits_the_fields_it_types_a_list_or_a_set(self, model):
        """REQ-01492-1: LISTS is, per ds kind, the domain's list<text> and set attributes of the kind KIND names."""
        listed = {}
        for ds, dd in DsExport.KIND.items():
            kind = model.kinds["driftspec:" + dd]
            fields = {a.name for a in model.attributes(kind)
                      if isinstance(a.type, str) and (a.type == "list<text>" or a.type.startswith("set<"))}
            if fields:
                listed[ds] = fields
        assert DsExport.LISTS == listed

    def test_it_maps_each_kind_ds_has_and_none_ds_lacks(self):
        """REQ-01331-1, DS-1119: KIND names every kind of ds's metamodel, so an export of any workspace is re-recorded
        whole; a kind it misses (a state, a view) stopped the tool on the first entity of that kind."""
        kinds = {k["kind"] for k in json.loads(METAMODEL.read_text(encoding="utf-8"))["kinds"]}
        assert set(DsExport.KIND) == kinds

    def test_each_contains_it_writes_is_a_contains_ref_of_the_holders_kind_to_the_held_kind(self, model, driftspec):
        """REQ-01331-1, DS-1117: each pair CONTAINS maps, holder and held, is a ref of the holder's kind (its own, a
        trait's or a base kind's) of that name, based on contains, that takes the held kind."""
        refs = self.contains_refs(driftspec)
        for (holder, held), name in DsExport.CONTAINS.items():
            assert (DsExport.KIND[holder], name) in refs, f"{holder} has no contains ref {name}"
            assert DsExport.KIND[held] in refs[(DsExport.KIND[holder], name)], f"{holder}.{name} does not take {held}"

    @staticmethod
    def contains_refs(driftspec: Path) -> dict[tuple[str, str], set[str]]:
        """{(kind, ref): the kinds it names} for each contains ref a kind holds, as dd facts --domain gives them."""
        installed = Installed()
        domain = str(driftspec / "domains" / "driftspec")
        facts = json.loads(subprocess.run([str(installed.dd()), "facts", "--domain", domain], capture_output=True,
                                          check=True).stdout)
        local = lambda key: key.split(":", 1)[-1]  # noqa: E731
        entities = {local(e["key"]): e for e in facts["entities"] if e["kind"] == "entity"}
        owned: dict[str, dict[str, set[str]]] = {}
        for e in facts["entities"]:
            if e["kind"] == "ref" and e["values"].get("base") == "contains":
                owned.setdefault(local(e["parent"]), {})[local(e["key"]).rsplit(".", 1)[-1]] = {
                    t.strip() for t in e["values"]["target"].split("|")}
        out: dict[tuple[str, str], set[str]] = {}
        for kind, e in entities.items():
            k, owners = kind, []
            while k in entities:
                owners += [k, *json.loads(entities[k]["values"].get("traits", "[]"))]
                k = entities[k]["values"].get("parent")
            for owner in owners:
                for ref, targets in owned.get(owner, {}).items():
                    out.setdefault((kind, ref), set()).update(targets)
        return out

    def test_a_visibility_is_written_as_the_domains_enum_names_it(self, model):
        """REQ-01492-1: the signs dsexport names are the values of structure.visibility."""
        values = set(model.enums[("driftspec", "structure.visibility")].values)
        assert set(DsExport.VISIBILITY.values()) == values
