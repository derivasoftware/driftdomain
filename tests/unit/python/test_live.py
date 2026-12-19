"""dd-live's tool, the shape driftcore's live session follows (DS-1327): the folder's files, where each declaration of
the domain is written, and what dd answers read into the session's page and findings. dd is a double here; the
integration test over the installed wheel runs the real one under the real session."""
import json
import os
import stat
import sys
from pathlib import Path

import pytest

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

FOUND = {"findings": [{"code": "W-FIELD-VALUE", "severity": "warning", "subject": "zoo:REQ-00001-1",
                       "message": "REQ-00001-1.status is not a status", "location": {"file": "inst/one.dd", "line": 3}}],
         "coverage": [{"code": "W-COVER", "severity": "coverage", "subject": "", "message": "not yet"}]}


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
    (tmp_path / "zoo.dd").write_text(ZOO, encoding="utf-8")
    (tmp_path / "inst").mkdir()
    (tmp_path / "inst" / "one.dd").write_text(INSTANCE, encoding="utf-8")
    (tmp_path / ".hidden").mkdir()
    (tmp_path / ".hidden" / "skip.dd").write_text(ZOO, encoding="utf-8")
    (tmp_path / "notes.txt").write_text("not a .dd", encoding="utf-8")
    return tmp_path.resolve()


@pytest.fixture
def dd():
    double = Double({"scene": "<html>scene</html>", "check": json.dumps(FOUND)})
    live.Workspace.dd = double
    yield double
    live.Workspace.dd = None


def line_of(text: str, needle: str) -> int:
    return next(k for k, line in enumerate(text.split("\n"), start=1) if needle in line)


class TestFiles:
    def test_the_session_watches_every_dd_file_below_the_folder_and_reads_their_texts(self, folder):
        assert live.files(str(folder)) == [str(folder / "inst" / "one.dd"), str(folder / "zoo.dd")]
        assert live.read(str(folder))[str(folder / "zoo.dd")] == ZOO

    def test_a_file_that_opens_a_domain_block_is_the_domains_and_any_other_an_instance_file(self):
        assert live.opens_domain("// a comment\n\ndomain zoo {\n}\n")
        assert not live.opens_domain(INSTANCE)
        assert not live.opens_domain("// domain zoo {\n")


class TestDeclarations:
    def test_names_every_declaration_as_dd_scene_names_its_node_and_places_it_on_its_lines(self):
        found = live.Declarations({"/w/zoo.dd": ZOO}).entities
        animal = found["zoo:beasts.animal"]
        assert (animal.kind, animal.name, animal.location.file) == ("entity", "animal", "/w/zoo.dd")
        assert animal.location.line == line_of(ZOO, "entity animal")
        assert animal.location.end_line == line_of(ZOO, "ref mother") + 1
        assert found["zoo:beasts.birds.bird#wings"].location.line == line_of(ZOO, "attribute wings")
        assert found["zoo:beasts.diet#meat"].location.line == line_of(ZOO, "enum diet")
        assert found["zoo:beasts.named"].kind == "trait"
        assert found["zoo:grounds"].kind == "module"
        assert found["zoo:W-EMPTY-ENCLOSURE#1"].location.line == line_of(ZOO, "check W-EMPTY-ENCLOSURE")

    def test_a_trait_a_kind_takes_is_no_declaration_and_a_string_or_comment_opens_no_block(self):
        text = 'domain d {\n  entity a : static "{ not a block" {   // } nor this\n    trait t\n  }\n}\n'
        found = live.Declarations({"/w/d.dd": text}).entities
        assert set(found) == {"d", "d:a"}
        assert found["d:a"].location.end_line == 4

    def test_a_module_reopened_in_another_file_keeps_its_first_place_and_checks_are_numbered_in_reading_order(self):
        one = "domain d {\n  module m {\n    check W-ONE : warning {\n    }\n  }\n}\n"
        two = "domain d {\n  module m {\n    entity e : static {}\n    check W-TWO : warning {\n    }\n  }\n}\n"
        found = live.Declarations({"/w/b.dd": two, "/w/a.dd": one}).entities
        assert found["d:m"].location.file == "/w/a.dd"
        assert found["d:m.e"].location.file == "/w/b.dd"
        assert found["d:W-ONE#1"].location.file == "/w/a.dd"
        assert found["d:W-TWO#2"].location.line == 4

    def test_lists_the_declarations_written_in_one_file(self):
        model = live.DomainModel(live.Declarations({"/w/zoo.dd": ZOO, "/w/other.dd": "domain o {\n}\n"}))
        assert {e.id for e in model.in_file("/w/other.dd")} == {"o"}
        assert "zoo:beasts.cat" in {e.id for e in model.in_file("/w/zoo.dd")}


class TestWorkspace:
    def test_the_page_is_dd_scenes_over_the_instances_opened_on_what_focus_names(self, folder, dd):
        loaded = live.Workspace(live.read(str(folder)))
        assert loaded.page("zoo", ["beasts"]) == "<html>scene</html>"
        args = dd.asked[-1]
        assert args[:3] == ["scene", "-f", "html"]
        assert args[args.index("--focus") + 1] == "beasts"
        domain, instances = Path(args[-1]), Path(args[args.index("--instances") + 1])
        assert (domain / "zoo.dd").read_text(encoding="utf-8") == ZOO
        assert (instances / "inst" / "one.dd").read_text(encoding="utf-8") == INSTANCE

    def test_reads_dd_checks_findings_and_coverage_with_their_places_in_the_folder(self, folder, dd):
        report = live.Workspace(live.read(str(folder))).report()
        assert dd.asked[-1][0] == "check"
        (finding,) = report.findings
        assert (finding.code, finding.severity, finding.subject) == ("W-FIELD-VALUE", "warning", "zoo:REQ-00001-1")
        assert (finding.location.file, finding.location.line) == (os.path.join(str(folder), "inst", "one.dd"), 3)
        assert [f.code for f in report.coverage] == ["W-COVER"]
        assert report.counts == {"entities": 6, "relations": 4}

    def test_a_folder_without_instances_draws_the_domain_alone_and_has_no_finding(self, folder, dd):
        os.remove(folder / "inst" / "one.dd")
        loaded = live.Workspace(live.read(str(folder)))
        assert loaded.report().findings == []
        loaded.page("zoo", [])
        assert [a[0] for a in dd.asked] == ["scene"] and "--instances" not in dd.asked[0]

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
        assert loaded.find("zoo:beasts.cat").location.line == line_of(ZOO, "entity cat")
        assert loaded.find("zoo:beasts.animal#unwritten").id == "zoo:beasts.animal"
        assert loaded.find("zoo:nothing") is None

    def test_draws_no_diagram_apart_and_colours_findings_by_dds_severities(self):
        assert live.render("/w", "anything", "svg") == ""
        table = {s["name"]: s for s in live.severities()}
        assert table["error"]["fails"] and table["coverage"]["keptApart"] and not table["warning"]["fails"]


class TestCommand:
    def test_the_dd_command_answers_its_output_and_raises_a_refusal_with_what_dd_said(self, tmp_path):
        fake = tmp_path / "dd"
        fake.write_text(f"#!{sys.executable}\nimport sys\nprint('out:' + sys.argv[1])\n"
                        "sys.stderr.write('refused ' + sys.argv[1])\nsys.exit({'scene': 0, 'check': 1}.get(sys.argv[1], 2))\n",
                        encoding="utf-8")
        fake.chmod(fake.stat().st_mode | stat.S_IEXEC)
        dd = live.Dd(str(fake))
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
