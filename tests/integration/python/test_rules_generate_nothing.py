"""A rule and a definition of a domain's design are dd check's (DS-1379, REQ-01785-1): the code generated from a domain
is the same with them and without. Runs with driftdomain installed (the python-wheel job) or a checkout's src on the
path with its build/dd built; skips saying why otherwise."""
import json
import subprocess

import pytest

Installed = pytest.importorskip("driftdomain.installed", reason="driftdomain is not importable").Installed

DOMAIN = """domain shop {
  tag test "what the tests write"
  entity testcase : static { tags test }
  entity requirement : static { ref by -> requirement [0..*] attribute text: text? }
  diagnostic W-A : warning "no text" { for requirement r holds written(r.text) message "{r}" }
%s}
"""
RULES = """  definition reaches(a, b) { if a items r, r target b if a items r, r target m, reaches(m, b) }
  rule never-to-test { for entity e never reaches(e, x), x tagged test }
"""


def generated(tmp_path, name: str, text: str) -> dict:
    from driftdomain.ir.generator import Generator
    from driftdomain.ir.model import Model
    (tmp_path / name).mkdir()
    file = tmp_path / name / "shop.dd"
    file.write_text(text, encoding="utf-8")
    read = subprocess.run([str(Installed().dd()), "read", str(file)], capture_output=True, check=True).stdout
    return Generator(Model(json.loads(read)), "t").files()


def test_a_domain_generates_the_same_with_its_rules_and_without(tmp_path):
    if not Installed().dd().exists():
        pytest.skip(f"no dd at {Installed().dd()}")
    assert generated(tmp_path, "ruled", DOMAIN % RULES) == generated(tmp_path, "plain", DOMAIN % "")
