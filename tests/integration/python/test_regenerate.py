"""tools/regenerate.py (DS-1353, REQ-01754-1): the files driftdomain generates from its metadomain, made again by the
installed driftdomain and compared byte for byte; --write makes them again. The python-wheel CI job installs the wheel
it builds and runs this; anywhere else, with no dd to read the domain, it skips saying so."""
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / "tools" / "regenerate.py"
LOOKS = "src/dd/SceneLooks.cpp"


def run(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(TOOL), *args], capture_output=True, encoding="utf-8", check=False)


@pytest.fixture
def tree(tmp_path) -> Path:
    """A tree with the metadomain and the checked-in generated files, apart from the checkout."""
    shutil.copytree(ROOT / "domains" / "driftdomain", tmp_path / "domains" / "driftdomain")
    (tmp_path / LOOKS).parent.mkdir(parents=True)
    shutil.copyfile(ROOT / LOOKS, tmp_path / LOOKS)
    return tmp_path


@pytest.fixture(autouse=True)
def dd():
    done = run("--root", str(ROOT))
    if done.returncode == 77:
        pytest.skip(done.stderr.strip())


class TestRegenerate:
    def test_the_checked_in_files_are_up_to_date(self):
        done = run()
        assert done.returncode == 0, done.stderr
        assert "up to date" in done.stdout

    def test_a_byte_that_differs_fails_naming_the_file(self, tree):
        (tree / LOOKS).write_bytes((tree / LOOKS).read_bytes().replace(b"chip ENT", b"chip ENX"))
        done = run("--root", str(tree))
        assert done.returncode == 1
        assert f"{LOOKS} differs" in done.stderr

    def test_write_makes_them_again(self, tree):
        (tree / LOOKS).write_text("stale\n", encoding="utf-8")
        assert run("--root", str(tree), "--write").returncode == 0
        assert (tree / LOOKS).read_bytes() == (ROOT / LOOKS).read_bytes()
        assert run("--root", str(tree)).returncode == 0
