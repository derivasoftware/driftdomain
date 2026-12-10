"""The ds side of the driftspec domain's conformance case re-recorded (DS-1027): python -m driftdomain.ir.dsexport over
the ds export kept beside shop.ds writes the three files test_driftspec_as_ds reads, byte for byte as they are kept."""
import json
import shutil
from pathlib import Path

from driftdomain.ir.dsexport import DsExport

CASE = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "driftspec" / "ds"


class TestDsExportRecords:
    def test_the_kept_export_re_records_the_conformance_case_byte_for_byte(self, tmp_path):
        """REQ-01331-1: the instance document, the names and ds's record, from shop.export.json and shop.written.json."""
        shutil.copy(CASE / "shop.export.json", tmp_path / "export.json")
        argv = [str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "shop", "--written",
                str(CASE / "shop.written.json"), "--revision", "driftspec 7119c227"]
        assert DsExport.main(argv) == 0
        for name in ("shop.instances.json", "shop.names.json", "shop.ds.json"):
            assert (tmp_path / name).read_bytes() == (CASE / name).read_bytes(), name

    def test_a_default_comes_from_the_exports_param_records_not_from_the_written_overlay(self, tmp_path):
        """REQ-01429-1: with no --written, pad's params are ds's records, its default b = 0 among them (DS-1053)."""
        shutil.copy(CASE / "shop.export.json", tmp_path / "export.json")
        assert DsExport.main([str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "shop"]) == 0
        doc = json.loads((tmp_path / "shop.instances.json").read_text())
        pad = next(i for i in doc["instances"] if i["name"] == "pad")
        assert pad["attributes"]["params"] == [{"name": "a", "type": "int"}, {"default": "0", "name": "b", "type": "int"}]
        assert "param_records" not in pad["attributes"]
