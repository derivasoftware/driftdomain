"""dd-live under driftcore's live session (DS-1327): a folder of .dd files served as the core's viewer, its page dd
scene's, reloaded on a save, with dd check's findings of the instances beside the domain and an entity's place in its
.dd. The dd command and drift_core are the installed wheel's (python-wheel), or a checkout's build (build/dd,
build/python); without dd it skips saying so."""
import json
import shutil
import subprocess
import sys
import time
import urllib.parse
import urllib.request
from pathlib import Path

import pytest

live = pytest.importorskip("driftdomain.live", reason="driftdomain is not installed")
Installed = pytest.importorskip("driftdomain.installed").Installed

FIXTURES = Path(__file__).resolve().parents[2] / "fixtures"
DOMAIN = FIXTURES / "reader" / "domain-driftspec" / "input"


@pytest.fixture(scope="module")
def session_engine():
    if not Installed().dd().exists():
        pytest.skip(f"no dd command at {Installed().dd()}: build it, or install the wheel")
    return live.engine()


def get(session, path: str, **query) -> bytes:
    url = session.url.rstrip("/") + path + ("?" + urllib.parse.urlencode(query) if query else "")
    with urllib.request.urlopen(url, timeout=30) as answer:
        return answer.read()


def until(test, seconds: float = 30.0) -> bool:
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if test():
            return True
        time.sleep(0.1)
    return False


@pytest.fixture
def served(session_engine, tmp_path):
    from drift_core.live.live_http import serve
    folder = tmp_path / "driftspec"
    shutil.copytree(DOMAIN, folder)
    session = serve(str(folder), 0, block=False)
    yield folder, session
    session.stop()


class TestLive:
    def test_serves_the_driftspec_domain_as_the_cores_viewer_with_dd_scenes_page(self, served):
        folder, session = served
        assert session.error == "" and session.version == 1
        page = get(session, "/page").decode()
        assert page == session.page and "<html" in page  # dd scene's page: the scene inside it travels compressed
        assert session.loaded.find("driftspec:artefacts.requirement").kind == "entity"
        assert session.counts == {"entities": 52, "relations": 53}  # as written: dd scene draws a few rows twice
        assert b"<html" in get(session, "/")[:4096].lower()
        files = json.loads(get(session, "/source/files"))["files"]
        assert "structure/class.dd" in files

    def test_a_save_reloads_the_page_and_a_dd_that_does_not_parse_is_told_not_fatal(self, served):
        folder, session = served
        target = folder / "structure" / "class.dd"
        text = target.read_text(encoding="utf-8")
        before = get(session, "/page")
        target.write_text(text.replace("      attribute note: text?", "      attribute remark: text?\n      attribute note: text?"),
                          encoding="utf-8")
        assert until(lambda: session.version >= 2), f"the session did not reload on the save: {session.error}"
        assert get(session, "/page") != before
        assert session.loaded.find("driftspec:structure.class#attr:remark").kind == "attribute"
        target.write_text("domain driftspec {\n  module structure {\n    entity broken : {\n", encoding="utf-8")
        assert until(lambda: session.error != ""), "a .dd that does not parse left no error"
        target.write_text(text, encoding="utf-8")
        assert until(lambda: session.error == "" and session.version >= 3), "the session did not recover"
        assert "driftspec:structure.class#attr:remark" not in session.loaded.declarations().entities

    def test_takes_an_entity_of_the_scene_to_its_line_in_its_dd_file(self, served):
        folder, session = served
        place = json.loads(get(session, "/place", id="driftspec:structure.class"))
        lines = (folder / "structure" / "class.dd").read_text(encoding="utf-8").split("\n")
        assert place["file"] == "structure/class.dd"
        assert lines[place["line"] - 1].lstrip().startswith("entity class")
        assert place["end"] > place["line"]
        source = json.loads(get(session, "/source", file="structure/class.dd"))
        assert ["driftspec:structure.class", "entity", "class", place["line"], place["end"]] in source["entities"]

    def test_gives_each_rule_its_logic_as_its_dd_file_writes_it(self, served):
        folder, session = served
        rules = {r["name"]: r for r in json.loads(get(session, "/state"))["rules"]}
        rule = rules["E-MSG-ARITY"]
        assert rule["lines"] == [
            ["check", "E-MSG-ARITY : error"], ["for", "message m, o in m.calls"], ["where", "written(m.argc)"],
            ["always", "count(o.params) == m.argc"],
            ["message", '"{m} passes {m.argc} arguments to {o}, which takes another number."']]
        assert (rule["scope"], rule["file"]) == ("driftspec:behaviour.message", "behaviour/message.dd")
        for shown in rules.values():  # each line of each rule is in its file, from the line the rule begins on
            text = "\n".join((folder / shown["file"]).read_text(encoding="utf-8").split("\n")[shown["line"] - 1:])
            for word, clause in shown["lines"]:
                assert all(line.strip() in text for line in clause.split("\n")), (shown["name"], word)

    def test_lists_every_diagnostic_of_the_scene_with_those_over_a_trait_among_them(self, session_engine, tmp_path):
        # DS-1375: the rule pressed on a box of the page is the session's by its identity, its clauses as written
        from drift_core.live.live_session import Live
        shutil.copy(FIXTURES / "scene" / "kennel.dd", tmp_path / "kennel.dd")
        session = Live(str(tmp_path))
        assert session.reload() and session.error == ""
        scene = json.loads(live.Dd().run(["scene", str(tmp_path / "kennel.dd")]))
        named = scene["fields"]["rule"].index("name")
        assert {(r["id"], r["name"]) for r in session.rules} == {(r[0], r[named]) for r in scene["rules"]}
        young = next(r for r in session.rules if r["name"] == "E-BORN-ALREADY")
        assert young["lines"][1:4] == [["for", "dated x"], ["where", "x.year > 2020"], ["holds", "x.year < 2024"]]
        assert young["scope"] == "kennel:dogs.dated"

    def test_shows_dd_checks_findings_of_the_instances_beside_the_domain_at_their_lines(self, session_engine, tmp_path):
        from drift_core.live.live_session import Live
        folder = tmp_path / "project"
        shutil.copytree(FIXTURES / "instances" / "domain", folder / "domain")
        shutil.copytree(FIXTURES / "instances" / "broken", folder / "broken")
        session = Live(str(folder))
        assert session.reload() and session.error == ""
        expected = json.loads((FIXTURES / "instances" / "broken.findings.json").read_text(encoding="utf-8"))
        assert [(f["code"], f["line"]) for f in session.findings] == [
            (f["code"], f["location"]["line"]) for f in expected["findings"]]
        assert {f["file"] for f in session.findings} == {"broken/finding.dd"}
        assert len(session.coverage) == len(expected.get("coverage", []))

    def test_serves_the_metadomain_and_a_domain_written_as_its_instances_with_no_finding(self, session_engine, tmp_path):
        # DS-1331: dd's own language, domains/driftdomain, seen live as any domain is, shop.dd beside it
        from drift_core.live.live_session import Live
        metadomain = Path(__file__).resolve().parents[3] / "domains" / "driftdomain"
        folder = tmp_path / "driftdomain"
        shutil.copytree(metadomain, folder)
        shutil.copy(FIXTURES / "metadomain" / "shop.dd", folder / "shop.dd")
        session = Live(str(folder))
        assert session.reload() and session.error == ""
        assert session.findings == [] and session.title == "driftdomain"
        assert "<html" in session.page

    def test_the_command_names_its_version_and_the_wheel_installs_it_as_dd_live(self):
        done = subprocess.run([sys.executable, "-m", "driftdomain.live", "--version"], capture_output=True, text=True,
                              check=True)
        assert done.stdout.strip() == f"dd-live {Installed().version()}"
        if Installed().wheel():  # the wheel installs the script, beside the driftdomain one
            script = shutil.which("dd-live", path=str(Path(sys.executable).parent))
            assert script, "the wheel installs no dd-live script"
            assert subprocess.run([script, "--version"], capture_output=True, text=True, check=True).stdout == done.stdout
