"""dd-live's tool, the shape driftcore's live session follows (DS-1327): the folder's files, where each declaration of
the domain is written as dd read's document says (DS-1328), and what dd answers read into the session's page and
findings. dd is a double here; the
integration test over the installed wheel runs the real one under the real session."""
import copy
import json
import os
import re
import sys
from pathlib import Path

import pytest
from programs import program

from driftdomain import live
from driftdomain.fingerprint import DomainFingerprint

__covers__ = (live.Declarations, live.DomainModel, live.engine, live.main, live.Workspace, live.Dd, live.Command, live.opens_domain, live.files,
              live.read, live.severities, live.render, live.DomainModule, live.SceneRules, live.Breach, live.session)

FIXTURES = Path(__file__).resolve().parents[2] / "fixtures"
ZOO = (FIXTURES / "scene" / "zoo.dd").read_text(encoding="utf-8")

INSTANCE = """requirement REQ-00001-1 {
  title: "one"
  status: draft
}
"""

def at(file: str, line: int, end: int) -> dict:
    return {"file": file, "line": line, "end_line": end}


# a document as dd read writes it of zoo.dd, cut to what the places read
DOCUMENT = {"ir": "dd-ir/0", "domains": [{
    "name": "zoo",
    "enums": [{"name": "beasts.diet", "values": ["meat", "plants"], "location": at("zoo.dd", 5, 5)}],
    "traits": [{"name": "beasts.named", "attributes": [{"name": "name", "location": at("zoo.dd", 8, 8)}],
                "location": at("zoo.dd", 7, 9)}],
    "entities": [
        {"name": "beasts.animal", "attributes": [{"name": "diet", "location": at("zoo.dd", 13, 13)}],
         "refs": [{"name": "mother", "location": at("zoo.dd", 14, 14)}], "location": at("zoo.dd", 11, 15)},
        {"name": "beasts.birds.bird", "attributes": [{"name": "wings", "location": at("birds/bird.dd", 3, 3)}],
         "refs": [], "location": at("birds/bird.dd", 2, 4)},
        {"name": "beasts.cat", "attributes": [], "refs": [], "location": at("zoo.dd", 17, 17)},
        {"name": "grounds.old", "attributes": [], "refs": []}],
    "checks": [
        {"code": "W-ONE", "for": [{"var": "a", "entity": "beasts.animal"}], "location": at("zoo.dd", 20, 24),
         "clauses": [["diagnostic", "W-ONE : warning"], ["fix", '"name it"'], ["for", "animal a"], ["never", "count(a.diet) = 0"], ["message", '"{a}; hungry"']]},
        {"code": "W-TWO", "location": at("zoo.dd", 26, 29)}]}]}

FOUND = {"findings": [{"code": "W-FIELD-VALUE", "severity": "warning", "subject": "zoo:REQ-00001-1",
                       "message": "REQ-00001-1.status is not a status", "location": {"file": "inst/one.dd", "line": 3}}],
         "coverage": [{"code": "W-COVER", "severity": "coverage", "subject": "", "message": "not yet",
                       "location": {"file": "zoo.dd", "line": 20}}]}


def module(folder: Path, name: str, domain: str, found: dict | None = None, refuses: str = "") -> str:
    """A domain's installed module, as a wheel would leave it: a store that finds `found`, or refuses what it is given."""
    folder.mkdir(exist_ok=True)
    (folder / f"{name}.py").write_text(
        f"import json\n__domain__ = {domain!r}\n\n\nclass Store:\n    def load(self, document):\n        json.loads(document)\n"
        f"        if {refuses!r}:\n            raise ValueError({refuses!r})\n\n    def check(self):\n        return []\n\n"
        f"    def findings_json(self):\n        return {json.dumps(found or {})!r}\n", encoding="utf-8")
    return str(folder)


# a scene as dd writes it, cut to its rules: one of the design, broken, one of the metadomain, and the diagnostic W-ONE
SCENE = {"nodes": [["zoo"], ["zoo:beasts.animal"], ["zoo:beasts.cat"]],
         "fields": {"breach": ["node", "to", "bindings", "witness", "file", "line"],
                    "rule": ["id", "kind", "name", "title", "scope", "lines", "breaches", "file", "line", "applies", "decided", "level"]},
         "rules": [["zoo:rule:named", "rule", "named", "Each is named", 0, [["for", "entity e"]],
                    [[2, -1, [["e", "cat"]], [], "zoo.dd", 17]], "zoo.dd", 30, [[1, -1], [2, -1]], True, "error"],
                   ["zoo:rule:driftdomain.said", "rule", "said", "", 0, [], [], "driftdomain:rules.dd", 4, [[1, -1]], True, "warning"],
                   ["zoo:W-ONE#1", "diagnostic", "W-ONE", "", 1, [["severity", "warning"], ["for", "translated"], ["fix", '"name it"']],
                    [[1, -1, [["subject", "zoo:a"]], [], "inst/one.dd", 3]], "zoo.dd", 20, [[1, -1]], False, "warning"]]}


class Double:
    """dd as the tests set it: what it is asked, and the answer each command gives."""

    def __init__(self, answers: dict | None = None, refuse: str = ""):
        self.asked: list[list[str]] = []
        self.answers = answers or {}
        self.refuse = refuse

    def run(self, args: list[str], fails_ok: bool = False) -> str:
        self.asked.append(args)
        if self.refuse:
            raise RuntimeError(self.refuse)
        return self.answers.get(args[0], "")


@pytest.fixture
def folder(tmp_path):
    (tmp_path / "dom").mkdir()
    (tmp_path / "dom" / "zoo.dd").write_text(ZOO, encoding="utf-8")
    (tmp_path / "inst").mkdir()
    (tmp_path / "inst" / "one.dd").write_text(INSTANCE, encoding="utf-8")
    (tmp_path / ".hidden").mkdir()
    (tmp_path / ".hidden" / "skip.dd").write_text(ZOO, encoding="utf-8")
    (tmp_path / "notes.txt").write_text("not a .dd", encoding="utf-8")
    return tmp_path.resolve()


@pytest.fixture
def dd():
    double = Double({"scene": json.dumps({**SCENE, "rules": []}), "read": json.dumps(DOCUMENT)})
    live.Workspace.dd = double
    yield double
    live.Workspace.dd = None


class TestFiles:
    def test_the_session_watches_every_dd_file_below_the_folder_and_reads_their_texts(self, folder):
        assert live.files(str(folder)) == [str(folder / "dom" / "zoo.dd"), str(folder / "inst" / "one.dd")]
        assert live.read(str(folder))[str(folder / "dom" / "zoo.dd")] == ZOO

    def test_a_file_that_is_not_utf8_is_refused_where_it_stops_being_it(self, folder):
        (folder / "inst" / "one.dd").write_bytes("// Łódź\n// Ł".encode() + b"\xed\n")
        with pytest.raises(RuntimeError, match=r"one\.dd:2:6: not UTF-8$"):
            live.read(str(folder))

    def test_a_file_as_windows_notepad_saves_it_reads_as_any_other(self, folder):
        (folder / "dom" / "zoo.dd").write_bytes(b"\xef\xbb\xbf" + ZOO.replace("\n", "\r\n").encode())
        assert live.read(str(folder))[str(folder / "dom" / "zoo.dd")] == ZOO

    def test_a_file_that_opens_a_domain_block_is_the_domains_and_any_other_an_instance_file(self):
        assert live.opens_domain("// a comment\n\ndomain zoo {\n}\n")
        assert not live.opens_domain(INSTANCE)
        assert not live.opens_domain("// domain zoo {\n")


class TestDeclarations:
    def test_names_every_unit_row_and_check_as_dd_scene_names_its_node_at_the_place_the_document_gives(self):
        found = live.Declarations(DOCUMENT, "/w").entities
        animal = found["zoo:beasts.animal"]
        assert (animal.kind, animal.name, animal.location) == ("entity", "animal", live.Place(os.path.normpath("/w/zoo.dd"), 11, 15))
        assert found["zoo:beasts.animal#attr:diet"].location == live.Place(os.path.normpath("/w/zoo.dd"), 13, 13)
        assert found["zoo:beasts.animal#ref:mother"].kind == "ref"
        assert found["zoo:beasts.named"].kind == "trait" and found["zoo:beasts.named#attr:name"].kind == "attribute"
        assert found["zoo:beasts.diet"].location == live.Place(os.path.normpath("/w/zoo.dd"), 5, 5)
        assert found["zoo:beasts.birds.bird#attr:wings"].location == live.Place(os.path.normpath("/w/birds/bird.dd"), 3, 3)
        assert (found["zoo:W-ONE#1"].kind, found["zoo:W-TWO#2"].location.line) == ("rule", 26)

    def test_a_rule_carries_its_checks_clauses_as_written_and_the_kind_it_is_for(self):
        found = live.Declarations(DOCUMENT, "/w").entities
        one, two = found["zoo:W-ONE#1"], found["zoo:W-TWO#2"]
        assert one.clauses == [("diagnostic", "W-ONE : warning"), ("fix", '"name it"'), ("for", "animal a"), ("never", "count(a.diet) = 0"), ("message", '"{a}; hungry"')]
        assert one.scope == "zoo:beasts.animal"
        assert (two.clauses, two.scope) == ([], "")  # a check with no for is of no kind

    def test_a_check_over_groups_or_cycles_is_for_the_kind_they_are_of(self):
        kind_of = live.Declarations.kind_of
        assert kind_of({"for": [{"var": "g", "groups": {"entity": "beasts.cat", "member": "c"}}]}) == "beasts.cat"
        assert kind_of({"for": [{"var": "k", "cycles": {"entity": "beasts.animal", "ref": "mother"}}]}) == "beasts.animal"

    def test_a_declaration_the_document_gives_no_place_has_none_and_still_counts(self):
        places = live.Declarations(DOCUMENT, "/w")
        assert "zoo:grounds.old" not in places.entities and "zoo:beasts" not in places.entities
        assert places.written == {"enum": 1, "trait": 1, "attribute": 3, "entity": 4, "ref": 1, "rule": 2}

    def test_lists_the_declarations_written_in_one_file(self):
        model = live.DomainModel(live.Declarations(DOCUMENT, "/w"))
        assert {e.id for e in model.in_file(os.path.normpath("/w/birds/bird.dd"))} == {"zoo:beasts.birds.bird", "zoo:beasts.birds.bird#attr:wings"}
        assert "zoo:beasts.cat" in {e.id for e in model.in_file(os.path.normpath("/w/zoo.dd"))}


class TestWorkspace:
    def test_the_page_is_dd_scenes_over_the_instances_opened_on_what_focus_names(self, folder, dd):
        loaded = live.Workspace(live.read(str(folder)))
        dd.answers["scene"] = "<html>scene</html>"
        assert loaded.page("zoo", ["beasts"]) == "<html>scene</html>"
        args = dd.asked[-1]
        assert args[:3] == ["scene", "-f", "html"]
        assert args[args.index("--focus") + 1] == "beasts"
        domain, instances = Path(args[-1]), Path(args[args.index("--instances") + 1])
        assert (domain / "dom" / "zoo.dd").read_text(encoding="utf-8") == ZOO
        assert (instances / "inst" / "one.dd").read_text(encoding="utf-8") == INSTANCE

    def test_reads_what_the_domains_module_finds_with_its_places_in_the_folder(self, folder, dd, tmp_path_factory, monkeypatch):
        monkeypatch.setenv("PYTHONPATH", module(tmp_path_factory.mktemp("site"), "zoo", DomainFingerprint.of(DOCUMENT), FOUND))
        loaded = live.Workspace(live.read(str(folder)))
        report = loaded.report()
        assert "check" not in [a[0] for a in dd.asked]  # dd's own engine finds nothing here: the wheel does (DS-1379)
        loaded.page("zoo", [])
        said = dd.asked[-1][dd.asked[-1].index("--findings") + 1]
        assert json.loads(Path(said).read_text(encoding="utf-8")) == FOUND
        (finding,) = report.findings
        assert (finding.code, finding.severity, finding.subject) == ("W-FIELD-VALUE", "warning", "zoo:REQ-00001-1")
        assert (finding.location.file, finding.location.line) == (os.path.join(str(folder), "inst", "one.dd"), 3)
        (free,) = report.coverage  # a check with no for: at the check, in the domain's files (DS-1328)
        assert (free.code, free.location.file, free.location.line) == ("W-COVER", str(folder / "dom" / "zoo.dd"), 20)
        assert report.counts == {"entities": 6, "relations": 1}

    def test_says_the_domains_module_is_missing_and_leaves_the_diagnostics_not_run(self, folder, dd):
        loaded = live.Workspace(live.read(str(folder)))
        (said,) = loaded.report().findings
        assert (said.code, said.severity) == ("wheel-missing", "warning") and "module zoo is installed" in said.message
        assert (said.location.file, said.location.line) == (str(folder / "dom" / "zoo.dd"), 1)
        loaded.page("zoo", [])
        assert "--instances" in dd.asked[-1] and "--findings" not in dd.asked[-1]
        # one that is no domain's, as driftdomain is for the domain of its name
        dd.answers["read"] = json.dumps({"ir": "dd-ir/0", "domains": [{"name": "json"}]})
        assert [f.code for f in live.Workspace(live.read(str(folder))).report().findings] == ["wheel-missing"]

    def test_says_the_domains_module_is_of_another_version_and_leaves_the_diagnostics_not_run(
            self, folder, dd, tmp_path_factory, monkeypatch):
        site = module(tmp_path_factory.mktemp("site"), "zoo", "of another", FOUND, refuses="never asked")
        monkeypatch.setenv("PYTHONPATH", site)
        loaded = live.Workspace(live.read(str(folder)))
        (said,) = loaded.report().findings
        assert (said.code, said.severity) == ("wheel-other", "warning") and "build the domain's wheel again" in said.message
        loaded.page("zoo", [])
        assert "--findings" not in dd.asked[-1]

    def test_instances_the_domains_own_module_refuses_are_the_sessions_error(self, folder, dd, tmp_path_factory, monkeypatch):
        site = module(tmp_path_factory.mktemp("site"), "zoo", DomainFingerprint.of(DOCUMENT), refuses="no such kind")
        monkeypatch.setenv("PYTHONPATH", site)
        with pytest.raises(RuntimeError, match="zoo: no such kind"):
            live.Workspace(live.read(str(folder))).report()
        Path(site, "zoo.py").write_text("raise OSError('broken wheel')\n", encoding="utf-8")
        with pytest.raises(RuntimeError, match="the module zoo failed: OSError: broken wheel"):
            live.Workspace(live.read(str(folder))).report()

    def test_the_rules_are_the_scenes_with_the_state_it_gives_them(self, folder, dd):
        dd.answers["scene"] = json.dumps(SCENE)
        model = live.Workspace(live.read(str(folder))).model()
        rule, said, one = (model.entities[r[0]] for r in SCENE["rules"])
        assert (rule.kind, rule.scope, rule.decided, rule.fields) == ("rule", "zoo", True, {"title": "Each is named"})
        assert rule.applies == ["zoo:beasts.animal", "zoo:beasts.cat"] and rule.clauses == [("for", "entity e")]
        assert (rule.location.file, rule.location.line) == (str(folder / "dom" / "zoo.dd"), 30)
        (breach,) = model.breaches[rule.id]
        assert (breach.bindings, breach.location.file, breach.location.line) == ([("e", "cat")], str(folder / "dom" / "zoo.dd"), 17)
        assert said.location.file == "driftdomain:rules.dd"  # the metadomain's: no file of the folder
        assert (one.kind, one.decided, one.scope) == ("diagnostic", False, "zoo:beasts.animal")
        assert one.clauses == [("severity", "warning"), ("for", "animal a"), ("never", "count(a.diet) = 0"),
                               ("message", '"{a}; hungry"'), ("fix", '"name it"')]  # the clauses as the .dd writes them
        assert (one.state, rule.state) == ("", "")
        assert model.breaches[one.id][0].location.file == str(folder / "inst" / "one.dd")

    def test_a_broken_rule_of_the_design_is_a_finding_so_the_page_never_says_there_is_none(self, folder, dd):
        os.remove(folder / "inst" / "one.dd")  # with no data to run over, the design's rules are decided all the same
        dd.answers["scene"] = json.dumps(SCENE)
        (said,) = live.Workspace(live.read(str(folder))).report().findings  # the diagnostic's breach is the module's to tell
        assert (said.code, said.severity, said.subject) == ("rule-broken", "error", "zoo:beasts.cat")
        assert said.message == "named: e = cat: Each is named"
        assert (said.location.file, said.location.line) == (str(folder / "dom" / "zoo.dd"), 17)
        scene = copy.deepcopy(SCENE)
        scene["rules"][0][-1] = "warning"
        dd.answers["scene"] = json.dumps(scene)
        (said,) = live.Workspace(live.read(str(folder))).report().findings
        assert (said.code, said.severity) == ("rule-broken", "warning")

    def test_a_finding_names_the_diagnostic_or_the_rule_it_is_of(self, folder, dd):
        scene = copy.deepcopy(SCENE)
        second = [*scene["rules"][2]]
        second[0], second[6] = "zoo:W-ONE#2", [[2, -1, [["subject", "zoo:b"]], [], "inst/one.dd", 3]]
        scene["rules"].append(second)
        dd.answers["scene"] = json.dumps(scene)
        loaded = live.Workspace(live.read(str(folder)))
        of = {subject: loaded.finding({"code": "W-ONE", "subject": subject}).rule for subject in ("zoo:a", "zoo:b", "zoo:c")}
        assert of == {"zoo:a": "zoo:W-ONE#1", "zoo:b": "zoo:W-ONE#2", "zoo:c": "zoo:W-ONE#1"}  # its case, else the first of its code
        assert loaded.finding({"code": "E-OTHER", "subject": "zoo:a"}).rule == ""
        assert [f.rule for f in loaded.rules().broken] == ["zoo:rule:named"]

    def test_the_session_speaks_with_dds_own_name_and_words(self):
        said = live.session()
        assert (said["name"], said["command"], said["folder"]) == ("dd live", "dd-live", ".driftdomain")
        line = "for repair r where used-in never empty(r.done-by)"
        assert [m.group() for word in said["words"] for m in re.finditer(word, line)] == ["for", "where", "never"]
        assert re.fullmatch(said["ids"], "E-NO-MECHANIC") and not re.fullmatch(said["ids"], "every-kind")

    def test_a_folder_without_instances_draws_the_domain_alone_and_has_no_finding(self, folder, dd):
        os.remove(folder / "inst" / "one.dd")
        loaded = live.Workspace(live.read(str(folder)))
        assert loaded.report().findings == []
        loaded.page("zoo", [])
        assert sorted(a[0] for a in dd.asked) == ["read", "scene", "scene"]  # its rules, and the page
        assert all("--instances" not in a for a in dd.asked)

    def test_a_refusal_of_dd_and_a_folder_with_no_domain_raise_what_went_wrong(self, folder):
        live.Workspace.dd = Double(refuse="zoo.dd:3: cannot parse")
        try:
            with pytest.raises(RuntimeError, match="cannot parse"):
                live.Workspace(live.read(str(folder))).page("zoo", [])
            with pytest.raises(RuntimeError, match="opens a domain"):
                live.Workspace({str(folder / "inst" / "one.dd"): INSTANCE}).page("zoo", [])
        finally:
            live.Workspace.dd = None

    def test_finds_a_node_of_the_scene_or_the_unit_that_holds_a_row_it_cannot_place(self, folder, dd):
        loaded = live.Workspace(live.read(str(folder)))
        cat = loaded.find("zoo:beasts.cat").location
        assert (cat.file, cat.line) == (str(folder / "dom" / "zoo.dd"), 17)
        assert dd.asked[-1] == ["read", "--clauses", loaded.domain_dir]
        assert loaded.find("zoo:beasts.animal#attr:unwritten").id == "zoo:beasts.animal"
        assert loaded.find("zoo:nothing") is None

    def test_finds_a_row_a_concept_inherits_where_it_is_declared(self, folder, dd):
        nodes = [["zoo", -1], ["zoo:beasts.animal", -1], ["zoo:beasts.cat", -1], ["zoo:beasts.cat#attr:diet", 1], ["zoo:beasts.cat#attr:tail", -1]]
        dd.answers["scene"] = json.dumps({**SCENE, "nodes": nodes, "fields": {**SCENE["fields"], "node": ["id", "from"]}, "rules": []})
        loaded = live.Workspace(live.read(str(folder)))
        assert loaded.find("zoo:beasts.cat#attr:diet").id == "zoo:beasts.animal#attr:diet"
        assert loaded.find("zoo:beasts.cat#attr:tail").id == "zoo:beasts.cat"

    def test_draws_no_diagram_apart_and_colours_findings_by_dds_severities(self):
        assert live.render("/w", "anything", "svg") == ""
        table = {s["name"]: s for s in live.severities()}
        assert table["error"]["fails"] and table["coverage"]["keptApart"] and not table["warning"]["fails"]


class TestCommand:
    def test_the_dd_command_answers_its_output_and_raises_a_refusal_with_what_dd_said(self, tmp_path):
        dd = live.Dd(program(tmp_path / "dd", "import sys\nprint('out:' + sys.argv[1])\nsys.stderr.write('refused ' + sys.argv[1])\n"
                             "sys.exit({'scene': 0, 'check': 1}.get(sys.argv[1], 2))\n"))
        assert dd.run(["scene"]).strip() == "out:scene"
        assert dd.run(["check"], fails_ok=True).strip() == "out:check"
        with pytest.raises(RuntimeError, match="refused check"):
            dd.run(["check"])
        with pytest.raises(RuntimeError, match="refused read"):
            dd.run(["read"], fails_ok=True)

    def test_reads_the_port_the_tone_and_add_out_of_the_words_and_serve_where_no_command_is_named(self):
        command = live.Command(["note", "x:a", "hello", "--port", "5000", "--tone", "warn", "--add"])
        assert (command.name, command.port, command.tone, command.add) == ("note", 5000, "warn", True)
        assert command.word(2, "") == "hello" and command.word(9, "none") == "none"
        assert live.Command([]).name == "serve" and live.Command([]).port == live.PORT


class TestEngine:
    def test_sets_this_tool_as_the_one_the_live_session_follows(self, monkeypatch):
        import types
        engine = types.ModuleType("drift_core.live.engine")
        engine.tool = None
        package = types.ModuleType("drift_core.live")
        package.engine = engine
        monkeypatch.setitem(sys.modules, "drift_core", types.ModuleType("drift_core"))
        monkeypatch.setitem(sys.modules, "drift_core.live", package)
        monkeypatch.setitem(sys.modules, "drift_core.live.engine", engine)
        assert live.engine() is engine and engine.tool is live

    def test_the_command_names_its_version_without_a_session(self, capsys):
        live.main(["--version"])
        assert capsys.readouterr().out.startswith("dd-live ")
