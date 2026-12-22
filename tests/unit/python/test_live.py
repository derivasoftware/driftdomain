"""dd-live's tool, the shape driftcore's live session follows (DS-1327): the folder's files, where each declaration of
the domain is written as dd read's document says (DS-1328), and what dd answers read into the session's page and
findings. dd is a double here; the
integration test over the installed wheel runs the real one under the real session."""
import json
import os
import sys
from pathlib import Path

import pytest
from programs import program

from driftdomain import live

__covers__ = (live.Declarations, live.DomainModel, live.engine, live.main, live.Workspace, live.Dd, live.Command, live.opens_domain, live.files,
              live.read, live.severities, live.render)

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
         "clauses": [["check", "W-ONE : warning"], ["for", "animal a"], ["never", "empty(a.diet)"], ["message", '"{a}; hungry"']]},
        {"code": "W-TWO", "location": at("zoo.dd", 26, 29)}]}]}

FOUND = {"findings": [{"code": "W-FIELD-VALUE", "severity": "warning", "subject": "zoo:REQ-00001-1",
                       "message": "REQ-00001-1.status is not a status", "location": {"file": "inst/one.dd", "line": 3}}],
         "coverage": [{"code": "W-COVER", "severity": "coverage", "subject": "", "message": "not yet",
                       "location": {"file": "zoo.dd", "line": 20}}]}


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
    double = Double({"scene": "<html>scene</html>", "check": json.dumps(FOUND), "read": json.dumps(DOCUMENT)})
    live.Workspace.dd = double
    yield double
    live.Workspace.dd = None


class TestFiles:
    def test_the_session_watches_every_dd_file_below_the_folder_and_reads_their_texts(self, folder):
        assert live.files(str(folder)) == [str(folder / "dom" / "zoo.dd"), str(folder / "inst" / "one.dd")]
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
        assert one.clauses == [("check", "W-ONE : warning"), ("for", "animal a"), ("never", "empty(a.diet)"), ("message", '"{a}; hungry"')]
        assert one.scope == "zoo:beasts.animal"
        assert (two.clauses, two.scope) == ([], "")  # a check with no for is of no kind

    def test_a_units_rules_are_listed_after_its_members_each_named_after_the_member_that_holds_it(self):
        rule = lambda name, line, **more: {"name": name, "location": at("zoo.dd", line, line), **more}
        unit = {"name": "beasts.cat", "rules": [rule("own", 9)], "location": at("zoo.dd", 1, 9),
                "attributes": [{"name": "lives", "rules": [rule("nine", 3, clauses=[["rule", "nine : error"], ["holds", "lives == 9"]])]}],
                "refs": [{"name": "mother", "rules": [rule("no-cycle", 5)]}]}
        found = live.Declarations({"domains": [{"name": "zoo", "entities": [unit]}]}, "/w").entities
        rules = [e for e in found.values() if e.kind == "rule"]
        assert [(r.id, r.name, r.location.line) for r in rules] == [
            ("zoo:beasts.cat#rule:nine#1", "lives.nine", 3), ("zoo:beasts.cat#rule:no-cycle#2", "mother.no-cycle", 5),
            ("zoo:beasts.cat#rule:own#3", "own", 9)]
        assert rules[0].clauses == [("rule", "nine : error"), ("holds", "lives == 9")]
        assert {r.scope for r in rules} == {"zoo:beasts.cat"}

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
        assert loaded.page("zoo", ["beasts"]) == "<html>scene</html>"
        args = dd.asked[-1]
        assert args[:3] == ["scene", "-f", "html"]
        assert args[args.index("--focus") + 1] == "beasts"
        domain, instances = Path(args[-1]), Path(args[args.index("--instances") + 1])
        assert (domain / "dom" / "zoo.dd").read_text(encoding="utf-8") == ZOO
        assert (instances / "inst" / "one.dd").read_text(encoding="utf-8") == INSTANCE

    def test_reads_dd_checks_findings_and_coverage_with_their_places_in_the_folder(self, folder, dd):
        report = live.Workspace(live.read(str(folder))).report()
        assert "check" in [a[0] for a in dd.asked]
        (finding,) = report.findings
        assert (finding.code, finding.severity, finding.subject) == ("W-FIELD-VALUE", "warning", "zoo:REQ-00001-1")
        assert (finding.location.file, finding.location.line) == (os.path.join(str(folder), "inst", "one.dd"), 3)
        (free,) = report.coverage  # a check with no for: at the check, in the domain's files (DS-1328)
        assert (free.code, free.location.file, free.location.line) == ("W-COVER", str(folder / "dom" / "zoo.dd"), 20)
        assert report.counts == {"entities": 6, "relations": 1}

    def test_a_folder_without_instances_draws_the_domain_alone_and_has_no_finding(self, folder, dd):
        os.remove(folder / "inst" / "one.dd")
        loaded = live.Workspace(live.read(str(folder)))
        assert loaded.report().findings == []
        loaded.page("zoo", [])
        assert sorted(a[0] for a in dd.asked) == ["read", "scene"]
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
