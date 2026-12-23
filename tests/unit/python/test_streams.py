"""The streams of driftdomain's commands are UTF-8 whatever the system gives them (DS-1391)."""
import json
import os
import subprocess
import sys
from pathlib import Path

from driftdomain.streams import Streams

__covers__ = (Streams,)
SRC = Path(__file__).resolve().parents[3] / "src"
WINDOWS = {"PYTHONIOENCODING": "cp1252"}  # what a Python program is given there in a pipe


def run(*arguments, **env) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, *map(str, arguments)], capture_output=True, encoding="utf-8",
                          env={**os.environ, "PYTHONPATH": str(SRC), **env})


class TestStreams:
    def test_a_command_prints_a_path_with_letters_outside_the_systems_encoding(self, small, tmp_path):
        ir, out = tmp_path / "t.ir.json", tmp_path / "Łódź 犬"
        ir.write_text(json.dumps(small), encoding="utf-8")
        done = run("-m", "driftdomain.ir", ir, "--out", out, **WINDOWS)
        assert done.returncode == 0, done.stderr
        assert str(out) in done.stdout and (out / "dd_store.hpp").exists()

    def test_a_python_program_run_with_the_childs_environment_reads_and_writes_utf8(self, monkeypatch):
        monkeypatch.setenv("PYTHONIOENCODING", "cp1252")
        echo = "import sys; text = sys.stdin.read(); print(text, end=''); print(text, end='', file=sys.stderr)"
        done = subprocess.run([sys.executable, "-c", echo], input="Łódź 犬", capture_output=True, encoding="utf-8", env=Streams.child())
        assert (done.stdout, done.stderr) == ("Łódź 犬", "Łódź 犬")

    def test_an_error_with_a_letter_no_text_holds_is_still_told(self):
        done = run("-c", "import sys\nfrom driftdomain.streams import Streams\nStreams.utf8()\nprint('\\udcff', file=sys.stderr)", **WINDOWS)
        assert (done.returncode, done.stderr) == (0, "\\udcff\n")
