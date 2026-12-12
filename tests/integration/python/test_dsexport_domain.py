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
def model():
    """The driftspec domain as dd reads it."""
    installed = Installed()
    if not installed.dd().exists():
        pytest.skip(f"no dd at {installed.dd()}")
    read = subprocess.run([str(installed.dd()), "read", str(installed.domains() / "driftspec")], capture_output=True,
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

    def test_a_visibility_is_written_as_the_domains_enum_names_it(self, model):
        """REQ-01492-1: the signs dsexport names are the values of structure.visibility."""
        values = set(model.enums[("driftspec", "structure.visibility")].values)
        assert set(DsExport.VISIBILITY.values()) == values
