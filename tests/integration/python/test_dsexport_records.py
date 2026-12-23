"""The ds side of the driftspec domain's conformance case re-recorded (DS-1027): python -m driftdomain.ir.dsexport over
the ds export kept beside shop.ds writes the three files test_driftspec_as_ds reads, byte for byte as they are kept, with driftspec's mapping at
driftspec.pin (DS-1190)."""
import json
import shutil
from pathlib import Path

from driftdomain.ir.dsexport import DsExport

CASE = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "driftspec" / "ds"


class TestDsExportRecords:
    def test_the_kept_export_re_records_the_conformance_case_byte_for_byte(self, tmp_path, driftspec):
        """REQ-01331-1: the instance document, the names and ds's record, from shop.export.json and shop.written.json."""
        shutil.copy(CASE / "shop.export.json", tmp_path / "export.json")
        argv = [str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "shop", "--written",
                str(CASE / "shop.written.json"), "--revision",
                "driftspec aa5a8124 (v0.3.170)", "--mapping", str(driftspec / "mappings" / "driftspec.json")]
        assert DsExport.main(argv) == 0
        for name in ("shop.instances.json", "shop.names.json", "shop.ds.json"):
            assert (tmp_path / name).read_bytes() == (CASE / name).read_bytes(), name

    def test_a_default_comes_from_the_exports_param_records_not_from_the_written_overlay(self, tmp_path, driftspec):
        """REQ-01429-1: with no --written, pad's params are ds's records, its default b = 0 among them (DS-1053)."""
        shutil.copy(CASE / "shop.export.json", tmp_path / "export.json")
        assert DsExport.main([str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "shop",
                               "--mapping", str(driftspec / "mappings" / "driftspec.json")]) == 0
        doc = json.loads((tmp_path / "shop.instances.json").read_text(encoding="utf-8"))
        pad = next(i for i in doc["instances"] if i["name"] == "pad")
        assert pad["attributes"]["params"] == [{"name": "a", "type": "int"}, {"default": "0", "name": "b", "type": "int"}]
        assert "param_records" not in pad["attributes"]

    def test_a_workspace_of_two_packages_with_a_module_of_one_name_is_written_whole(self, tmp_path, driftspec):
        """REQ-01491-1: the kept export with a second package holding a store module and its Point (DS-1045)."""
        export = json.loads((CASE / "shop.export.json").read_text(encoding="utf-8"))
        store = next(e for e in export["entities"] if e["kind"] == "module" and e["id"] == "shop@store")
        point = next(e for e in export["entities"] if e["kind"] == "class" and e["id"].startswith(store["id"] + "::"))
        export["entities"] += [dict(store, id="other@" + store["id"].split("@", 1)[1]),
                               dict(point, id="other@" + point["id"].split("@", 1)[1])]
        (tmp_path / "export.json").write_text(json.dumps(export), encoding="utf-8")
        assert DsExport.main([str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "two",
                               "--mapping", str(driftspec / "mappings" / "driftspec.json")]) == 0
        doc = json.loads((tmp_path / "two.instances.json").read_text(encoding="utf-8"))
        names = [i["name"] for i in doc["instances"]]
        assert len(names) == len(set(names)) == len(export["entities"])
        assert "other." + point["id"].split("@", 1)[1].replace("::", ".") in names
