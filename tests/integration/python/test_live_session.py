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
WAREHOUSE = FIXTURES / "warehouse"


@pytest.fixture(scope="module")
def session_engine():
    if not Installed().dd().exists():
        pytest.skip(f"no dd command at {Installed().dd()}: build it, or install the wheel")
    return live.engine()


def wheel(folder: Path, name: str, domain: Path, found: str = "{}", refuses: str = "", other: str = "") -> str:
    """The module a domain's wheel installs, made by hand: test_domain_wheel.py has a real one."""
    says = other or live.DomainFingerprint.of(json.loads(live.Dd().run(["read", str(domain)])))
    folder.mkdir(exist_ok=True)
    (folder / f"{name}.py").write_text(
        f"import json\n__domain__ = {says!r}\n\n\nclass Store:\n    def load(self, document):\n        assert json.loads(document)['instances']\n"
        f"        if {refuses!r}:\n            raise ValueError({refuses!r})\n\n    def check(self):\n        return []\n\n"
        f"    def findings_json(self):\n        return {found!r}\n", encoding="utf-8")
    return str(folder)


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
            ["severity", "error"], ["for", "message m, o in m.calls"], ["where", "written(m.argc)"],
            ["holds", "count(o.params) = m.argc"],
            ["message", '"{m} passes {m.argc} arguments to {o}, which takes another number."'],
            ["fix", '"Match the arguments to the operation\'s parameters."']]
        assert (rule["scope"], rule["file"]) == ("driftspec:behaviour.message", "behaviour/message.dd")
        assert rules["ref-names-entities"]["file"] == "driftdomain:rules.dd"  # dd's own domain's, in no file of the folder
        for shown in rules.values():  # each line of each rule is in its file, from the line the rule begins on
            if not shown["file"]:  # a code with no case: no logic, and the document says no place for it
                assert shown["state"] == "the tool tells it" and {word for word, _ in shown["lines"]} <= {"severity", "fix"}
                continue
            own = shown["file"].startswith("driftdomain:")
            file = FIXTURES.parents[1] / "domains" / "driftdomain" / shown["file"].split(":")[1] if own else folder / shown["file"]
            text = "\n".join(file.read_text(encoding="utf-8").split("\n")[shown["line"] - 1:])
            for word, clause in shown["lines"]:
                if word in ("severity", "fix"):  # its code's, which may be written elsewhere
                    continue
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

    def test_shows_what_the_domains_wheel_finds_in_the_instances_beside_it_at_their_lines(self, session_engine, tmp_path, monkeypatch):
        from drift_core.live.live_session import Live
        folder = tmp_path / "project"
        shutil.copytree(FIXTURES / "instances" / "domain", folder / "domain")
        shutil.copytree(FIXTURES / "instances" / "broken", folder / "broken")
        found = (FIXTURES / "instances" / "broken.findings.json").read_text(encoding="utf-8").replace('"finding.dd"', '"broken/finding.dd"')
        monkeypatch.setenv("PYTHONPATH", wheel(tmp_path / "site", "driftspec", folder / "domain", found))
        session = Live(str(folder))
        assert session.reload() and session.error == ""
        expected = json.loads((FIXTURES / "instances" / "broken.findings.json").read_text(encoding="utf-8"))
        assert [(f["code"], f["line"]) for f in session.findings] == [
            (f["code"], f["location"]["line"]) for f in expected["findings"]]
        assert {f["file"] for f in session.findings} == {"broken/finding.dd"}
        assert len(session.coverage) == len(expected.get("coverage", []))
        shown = {r["name"]: r for r in session.rules if r["kind"] == "diagnostic"}
        assert shown and all(r["decided"] for r in shown.values())
        assert sum(len(r["broken"]) for r in shown.values()) == sum(
            f["code"] in shown for of in ("findings", "coverage") for f in expected.get(of, []))

    def test_each_finding_names_the_diagnostic_of_its_code_and_one_no_diagnostic_tells_names_none(
            self, session_engine, tmp_path, monkeypatch):
        from drift_core.live.live_session import Live
        folder = tmp_path / "warehouse"
        shutil.copytree(WAREHOUSE / "domain", folder / "domain")
        shutil.copytree(WAREHOUSE / "yard", folder / "yard")
        stock = (WAREHOUSE / "stock.findings.json").read_text(encoding="utf-8").replace('"yard.dd"', '"yard/yard.dd"')
        monkeypatch.setenv("PYTHONPATH", wheel(tmp_path / "site", "warehouse", folder / "domain", stock))
        session = Live(str(folder))
        assert session.reload() and session.error == ""
        named = {r["id"]: r["name"] for r in session.rules}
        assert [(f["code"], named.get(f.get("rule", ""), "")) for f in session.findings] == [
            ("W-HEAVY-STOCK", "W-HEAVY-STOCK"), ("E-MULTIPLICITY", ""), ("E-ROUND", "E-ROUND"), ("E-RULE-BROKEN", ""),
            ("W-ATTR-REOPENED", ""), ("W-HEAVY-PLACE", "W-HEAVY-PLACE"), ("W-CLIMATES", "W-CLIMATES"),
            ("W-NOTE-MISSING", "W-NOTE-MISSING"), ("E-ATTR-TYPE", ""), ("E-ATTR-UNKNOWN", ""), ("N-REF-OPEN", ""),
            ("E-RULE-UNKNOWN", ""), ("E-REF-KIND", "")]

    def test_speaks_of_itself_with_dds_name_and_keeps_its_notes_in_dds_folder(self, session_engine, tmp_path):
        from drift_core.live.live_http import serve
        folder = tmp_path / "warehouse"
        shutil.copytree(WAREHOUSE / "domain", folder)
        session = serve(str(folder), 0, block=False)
        try:
            assert "dd live" in get(session, "/").decode()
            assert session.annotations.store == str(folder / ".driftdomain" / "live.json")
        finally:
            session.stop()

    def test_serves_the_metadomain_and_a_domain_written_as_its_instances_with_no_finding(self, session_engine, tmp_path):
        # DS-1331: dd's own language, domains/driftdomain, seen live as any domain is, shop.dd beside it
        from drift_core.live.live_session import Live
        metadomain = Path(__file__).resolve().parents[3] / "domains" / "driftdomain"
        folder = tmp_path / "driftdomain"
        shutil.copytree(metadomain, folder)
        shutil.copy(FIXTURES / "metadomain" / "shop.dd", folder / "shop.dd")
        session = Live(str(folder))
        assert session.reload() and session.error == ""
        # no wheel of the metadomain is installed: the one thing to say, and its diagnostics are not run
        assert [f["code"] for f in session.findings] == ["wheel-missing"] and session.title == "driftdomain"
        assert not any(r["decided"] for r in session.rules if r["kind"] == "diagnostic")
        assert "<html" in session.page

    def test_lists_the_rules_with_the_state_dd_check_gives_each(self, session_engine, tmp_path):
        from drift_core.live.live_session import Live
        shutil.copy(FIXTURES / "concepts" / "warned" / "warned.dd", tmp_path / "warned.dd")
        session = Live(str(tmp_path))
        assert session.reload() and session.error == ""
        rules = {r["name"]: r for r in session.rules if r["kind"] == "rule"}
        assert {name: [(b["bindings"][0], b["file"], b["line"]) for b in r["broken"]] for name, r in rules.items()} == {
            "concept-has-a-meaning": [(["c", "mute"], "warned.dd", 7)],
            "concept-stands-by-itself": [(["c", "customer"], "warned.dd", 5)],
            "concept-is-diagnosed": [(["c", "alone"], "warned.dd", 10)]}
        assert rules["concept-is-diagnosed"]["lines"] == [["severity", "warning"], ["for", "entity c"], ["where", "c is concept"], ["holds", "d about c"]]
        assert all(r["decided"] is False for r in session.rules if r["kind"] == "diagnostic")

    def test_warns_of_a_wheel_that_is_missing_or_of_another_version_and_tells_the_refusal_of_the_domains_own(
            self, session_engine, tmp_path, monkeypatch):
        from drift_core.live.live_session import Live
        folder = tmp_path / "kennel"
        folder.mkdir()
        shutil.copy(FIXTURES / "scene" / "kennel.dd", folder)
        (folder / "dogs.dd").write_text("dogs.hound rex { }\n", encoding="utf-8")

        def seen():
            session = Live(str(folder))
            session.reload()
            ran = {r["decided"] for r in session.rules if r["kind"] == "diagnostic"}
            return session.error, [(f["code"], f["severity"]) for f in session.findings], ran
        assert seen() == ("", [("wheel-missing", "warning")], {False})
        site = tmp_path / "site"
        monkeypatch.setenv("PYTHONPATH", wheel(site, "kennel", folder / "kennel.dd", other="of another"))
        assert seen() == ("", [("wheel-other", "warning")], {False})
        wheel(site, "kennel", folder / "kennel.dd")
        assert seen() == ("", [], {True})
        wheel(site, "kennel", folder / "kennel.dd", refuses="no such kind")
        assert "kennel: no such kind" in seen()[0]

    def test_a_wheel_reads_and_says_letters_outside_the_systems_encoding(self, session_engine, tmp_path, monkeypatch):
        # DS-1391: what a Python program is given in Windows: its streams in cp1252, where "Ł", C5 81 in UTF-8, is no letter
        from drift_core.live.live_session import Live
        folder = tmp_path / "kennel"
        folder.mkdir()
        plain = FIXTURES / "scene" / "kennel.dd"  # begun with a byte order mark, as Windows' older Notepad saves it
        (folder / "kennel.dd").write_bytes(b"\xef\xbb\xbf" + plain.read_bytes())
        assert live.Dd().run(["read", str(folder / "kennel.dd")]) == live.Dd().run(["read", str(plain)])
        (folder / "perros de Łódź.dd").write_text("// ¿quién ladra? 犬\ndogs.hound rex { }\n", encoding="utf-8")
        monkeypatch.setenv("PYTHONPATH", wheel(tmp_path / "site", "kennel", folder / "kennel.dd", refuses="«Łódź» 犬"))
        monkeypatch.setenv("PYTHONIOENCODING", "cp1252")

        def opened():
            session = Live(str(folder))
            session.reload()
            return session
        assert "kennel: «Łódź» 犬" in opened().error
        found = {"findings": [{"code": "W-LOUD", "severity": "warning", "subject": "kennel:rex", "message": "rex ladra en Łódź",
                               "location": {"file": "perros de Łódź.dd", "line": 2}}]}
        wheel(tmp_path / "site", "kennel", folder / "kennel.dd", found=json.dumps(found, ensure_ascii=False))
        session = opened()
        assert session.error == "" and [(f["message"], f["file"], f["line"]) for f in session.findings] == [("rex ladra en Łódź", "perros de Łódź.dd", 2)]

    def test_dd_and_the_session_refuse_a_file_that_is_not_utf8_at_the_same_place(self, session_engine, tmp_path):
        from drift_core.live.live_session import Live
        latin = tmp_path / "kennel.dd"
        latin.write_bytes("// Łódź\n// aquí Ł".encode() + b" env\xeda\n")
        said = subprocess.run([str(Installed().dd()), "read", str(latin)], capture_output=True, encoding="utf-8")
        assert said.returncode == 1 and said.stdout == "" and said.stderr.endswith("kennel.dd:2:16: not UTF-8\n")
        session = Live(str(tmp_path))
        session.reload()
        assert session.error.endswith("kennel.dd:2:16: not UTF-8")

    def test_the_command_names_its_version_and_the_wheel_installs_it_as_dd_live(self):
        done = subprocess.run([sys.executable, "-m", "driftdomain.live", "--version"], capture_output=True, encoding="utf-8", check=True)
        assert done.stdout.strip() == f"dd-live {Installed().version()}"
        if Installed().wheel():  # the wheel installs the script, beside the driftdomain one
            script = shutil.which("dd-live", path=str(Path(sys.executable).parent))
            assert script, "the wheel installs no dd-live script"
            assert subprocess.run([script, "--version"], capture_output=True, encoding="utf-8", check=True).stdout == done.stdout
