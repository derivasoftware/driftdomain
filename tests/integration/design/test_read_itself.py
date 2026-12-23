"""dd as a client of itself (DS-1204): the wheel of domains/driftdomain holds every domain of the repository. The self-client
CI job runs it with driftdomain and that wheel installed, and DD_DRIFTSPEC_DOMAIN naming driftspec's domain at its pin."""
import importlib.util
import os
import shutil
from pathlib import Path

import driftdomain_design
import pytest

from driftdomain.installed import Installed

ROOT = Path(__file__).resolve().parents[3]
DRIFTSPEC = Path(os.environ["DD_DRIFTSPEC_DOMAIN"])


@pytest.fixture
def tool():
    spec = importlib.util.spec_from_file_location("read_itself", ROOT / "tools" / "read_itself.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class TestReadItself:
    def test_dds_own_domain_finds_in_every_domain_what_is_held_and_nothing_wrong_in_a_correct_one(self, tool, capsys):
        assert tool.main(["--driftspec", str(DRIFTSPEC)]) == 0, capsys.readouterr().out
        held = tool.HELD.read_text(encoding="utf-8")
        assert "domains/driftdomain: nothing\n" in held and "driftspec at its pin: nothing\n" in held
        assert "error E-REF-KIND entity-as-trait.dd:5 " in held  # an entity used as a trait, which dd read takes

    def test_a_finding_in_a_correct_domain_fails(self, tool, tmp_path):
        reading = tool.Reading(Installed().dd(), driftdomain_design)
        reading.domain("broken", shutil.copy(ROOT / "tests" / "fixtures" / "design" / "entity-as-trait.dd", tmp_path) and tmp_path)
        assert len(reading.wrong) == 1 and "E-REF-KIND" in reading.wrong[0]

    def test_what_is_found_and_not_held_fails_showing_it(self, tool, tmp_path, monkeypatch, capsys):
        monkeypatch.setattr(tool, "HELD", tmp_path / "findings.txt")
        assert tool.main(["--driftspec", str(DRIFTSPEC)]) == 1
        assert "+domains/driftdomain: nothing\n" in capsys.readouterr().out
        assert tool.main(["--driftspec", str(DRIFTSPEC), "--write"]) == 0
        assert (tmp_path / "findings.txt").read_bytes() == (ROOT / "tests" / "fixtures" / "design" / "findings.txt").read_bytes()
