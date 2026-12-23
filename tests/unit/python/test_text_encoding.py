"""Every text the package, its tools and its tests read or write says its encoding (DS-1391): left out, it is the
system's, UTF-8 on Linux and cp1252 on Windows, where the first letter outside it breaks what passes here. What runs is
held too, by the EncodingWarning the CI turns into an error; this one reads the calls no test runs."""
import ast
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
FILES = sorted(p for top in ("src", "tools", "tests", "ci") for p in (ROOT / top).rglob("*.py"))


def unsaid(source: str) -> list[int]:
    """The lines of the calls that read or write text in the system's encoding."""
    found = []
    for call in (n for n in ast.walk(ast.parse(source)) if isinstance(n, ast.Call)):
        name = call.func.attr if isinstance(call.func, ast.Attribute) else getattr(call.func, "id", "")
        given = {k.arg: k.value for k in call.keywords}
        if "encoding" in given:
            continue
        if name == "open":
            mode = given.get("mode") or next((a for a in call.args[:2] if isinstance(a, ast.Constant) and set(str(a.value)) <= set("rwxabt+")), None)
            wrong = isinstance(call.func, ast.Name) and not (mode and "b" in mode.value)
        else:
            wrong = (name == "read_text" and not call.args or name == "write_text" and len(call.args) < 2
                     or any(isinstance(given.get(k), ast.Constant) and given[k].value for k in ("text", "universal_newlines")))
        if wrong:
            found.append(call.lineno)
    return sorted(found)


@pytest.mark.parametrize("path", FILES, ids=lambda p: p.relative_to(ROOT).as_posix())
def test_a_file_reads_and_writes_text_in_an_encoding_it_says(path):
    assert unsaid(path.read_text(encoding="utf-8")) == []


def test_a_call_that_leaves_it_to_the_system_is_seen():
    wrong = 'p.read_text()\np.write_text(t)\nopen(p)\nopen(p, "w")\nrun(c, text=True)\n'
    right = 'p.read_text(encoding="utf-8")\nopen(p, "rb")\nopen(p, mode="wb")\nrun(c, capture_output=True)\nrun(c, text=True, encoding="utf-8")\nwebbrowser.open(u)\n'
    assert unsaid(wrong) == [1, 2, 3, 4, 5] and unsaid(right) == []
