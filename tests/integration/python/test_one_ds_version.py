"""One ds for the whole repository (DS-1187): the gate's reader, the rule reader's fuzz oracle and every recording made
with ds name the same version, DS_VERSION in .gitlab-ci.yml. "What ds gives", in dd's requirements, means that ds."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
FIXTURES = ROOT / "tests" / "fixtures"


def ds_version() -> str:
    found = re.search(r'^\s*DS_VERSION:\s*"([0-9.]+)"', (ROOT / ".gitlab-ci.yml").read_text(encoding="utf-8"), re.M)
    assert found, ".gitlab-ci.yml names no DS_VERSION"
    return found.group(1)


def test_the_gate_reads_the_design_with_ds_version():
    pins = (ROOT / "ci" / "argos-plugins.txt").read_text(encoding="utf-8")
    assert re.search(r"^driftspec==([0-9.]+)$", pins, re.M).group(1) == ds_version()


def test_the_driftspec_case_was_exported_and_checked_by_ds_version():
    case = FIXTURES / "engine" / "driftspec" / "ds"
    assert json.loads((case / "shop.export.json").read_text(encoding="utf-8"))["version"] == ds_version()
    about = json.loads((case / "shop.ds.json").read_text(encoding="utf-8"))["about"]
    assert re.search(r"recorded with ds ([0-9.]+)", about).group(1) == ds_version()
    assert json.loads((case / "metamodel.json").read_text(encoding="utf-8"))["ds"] == ds_version()


def test_the_rule_cases_and_the_grammar_corpus_are_ds_version():
    for readme in (FIXTURES / "rules" / "README.md", FIXTURES / "rules" / "corpus" / "README.md"):
        written = re.search(r"\bv?(0\.[0-9]+\.[0-9]+)\b", readme.read_text(encoding="utf-8"))
        assert written and written.group(1) == ds_version(), readme
