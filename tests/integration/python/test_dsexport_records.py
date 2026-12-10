"""The ds side of the driftspec domain's conformance case re-recorded (DS-1027): python -m driftdomain.ir.dsexport over
the ds export kept beside shop.ds writes the three files test_driftspec_as_ds reads, byte for byte as they are kept."""
import shutil
from pathlib import Path

from driftdomain.ir.dsexport import DsExport

CASE = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "driftspec" / "ds"


class TestDsExportRecords:
    def test_the_kept_export_re_records_the_conformance_case_byte_for_byte(self, tmp_path):
        """REQ-01331-1: the instance document, the names and ds's record, from shop.export.json and shop.written.json."""
        shutil.copy(CASE / "shop.export.json", tmp_path / "export.json")
        argv = [str(tmp_path / "export.json"), "--out", str(tmp_path), "--stem", "shop", "--written",
                str(CASE / "shop.written.json"), "--revision", "driftspec 62456d72"]
        assert DsExport.main(argv) == 0
        for name in ("shop.instances.json", "shop.names.json", "shop.ds.json"):
            assert (tmp_path / name).read_bytes() == (CASE / name).read_bytes(), name
