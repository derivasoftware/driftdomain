"""The DS-973 forms the generator refuses (REQ-00951-1): an if whose condition is no bool, an if whose two sides are of
different types, members of a name that is no enum. Each domain of tests/fixtures/engine/forms/refused is read by dd
and handed to python -m driftdomain.ir, which writes nothing and says what it refuses. Runs with driftdomain installed
(the python-wheel job) or a checkout's src on the path with its build/dd built; skips saying why otherwise."""
import os
import subprocess
import sys
from pathlib import Path

import pytest

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed

REFUSED = Path(__file__).resolve().parents[2] / "fixtures" / "engine" / "forms" / "refused"


class TestGeneratorRefusals:
    @pytest.mark.parametrize("domain, said", [
        ("ifcond", "if takes a condition first"),
        ("ifsides", "if gives a text on one side and a int on the other"),
        ("members", "members takes the name of an enum of refused"),
    ])
    def test_each_form_the_generator_cannot_write_is_refused_saying_what(self, domain, said, tmp_path):
        installed = Installed()
        if not installed.dd().exists():
            pytest.skip(f"no dd at {installed.dd()}")
        ir = tmp_path / f"{domain}.ir.json"
        ir.write_bytes(subprocess.run([str(installed.dd()), "read", str(REFUSED / f"{domain}.dd")], capture_output=True,
                                      check=True).stdout)
        env = dict(os.environ, PYTHONPATH=str(installed.package.parent))
        out = tmp_path / "out"
        run = subprocess.run([sys.executable, "-m", "driftdomain.ir", str(ir), "--out", str(out)], capture_output=True,
                             encoding="utf-8", env=env, cwd=tmp_path)
        assert run.returncode != 0
        assert said in run.stderr
        assert not out.exists() or not any(out.iterdir())
