"""dd-live: a domain seen live while it is written (DS-1327).

    dd-live serve <folder> [--port 4747] [--open] [--module NAME]   the viewer in the browser, following the folder's .dd files
    dd-live focus <identity>                         take the reader to an identity
    dd-live note <identity> <text> [--tone t]        a bubble on an identity (empty text removes it)
    dd-live highlight <identity>... [--tone t] [--add]
    dd-live clear [notes|highlights|all]
    dd-live selection                                what the reader has selected
    dd-live state                                    version, the findings
    dd-live mcp [--port 4747]                        the same, as MCP tools over stdio

<folder> holds a domain's .dd files, and may hold instances written in .dd beside them: a file that opens a domain
block is the domain's, any other .dd file an instance file. The session reloads on every save: the page is dd scene's,
over the instances when there are any, with the state dd check gives each rule of the domain, and where each node of
the scene is written is what dd read's document says (DS-1328). What the domain's diagnostics find in the instances is
what its own wheel finds (DS-1379): the module installed beside driftdomain, called as the domain or as --module says.

The session is driftcore's (drift_core.live, DS-1071): this module is the tool it follows (engine.tool), the shape
drift_core.live.engine documents, and dd-live is its command line, as driftspec-live is ds's.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field

from driftdomain.fingerprint import DomainFingerprint
from driftdomain.installed import Installed
from driftdomain.streams import Streams

PORT = 4747


@dataclass(frozen=True)
class Place:
    """Where a declaration is written: its file, absolute, and its first and last lines."""

    file: str
    line: int
    end_line: int


@dataclass
class Entity:
    """A declaration of the domain as the session reads it: its identity in dd scene's scene, its kind there (domain,
    module, entity, trait, enum, attribute, ref, value or rule), its name and where it is written; a rule's clauses, each
    its word and its text as the .dd writes them, which its card in the session shows (DS-1374), and in `scope` the kind
    it is for."""

    id: str
    kind: str
    name: str
    location: Place
    expected: bool = False  # the session's rule list reads it: no declaration of a domain is an expected one
    fields: dict = field(default_factory=dict)
    scope: str = ""
    clauses: list[tuple[str, str]] = field(default_factory=list)
    decided: bool = True  # false: a diagnostic with no instances to run over, a rule dd cannot decide (DS-1379)
    applies: list[str] = field(default_factory=list)  # the units it speaks of
    state: str = ""  # what is said of it while nothing breaks it, when the scene says so


class Declarations:
    """The places of a domain's declarations as dd read's document gives them (DS-1328): each unit (entity, trait,
    enum), each of its attributes and refs, each check and each rule a unit or a member of it declares, named as dd scene
    names its node or its rule, at the file and lines the document says, its file taken from the folder the domain files share. A node the document gives no place (the
    domain, a module, an enum's values) has none of its own."""

    UNITS = ("entities", "traits", "enums")
    KIND = {"entities": "entity", "traits": "trait", "enums": "enum"}

    def __init__(self, document: dict, folder: str):
        self.folder: str = folder
        self.entities: dict[str, Entity] = {}
        self.fingerprint: str = DomainFingerprint.of(document)
        self.domain_name: str = next((d.get("name", "") for d in document.get("domains", [])), "")
        self.written: dict[str, int] = {}  # each kind of declaration, counted as the document holds it
        for domain in document.get("domains", []):
            self.domain(domain)

    def domain(self, domain: dict) -> None:
        name = domain.get("name", "")
        for key in self.UNITS:
            for unit in domain.get(key, []):
                identity = f"{name}:{unit.get('name', '')}"
                self.add(identity, self.KIND[key], unit)
                for row, kind in (("attributes", "attr"), ("refs", "ref")):  # a row's identity carries its kind (DS-1347)
                    for member in unit.get(row, []):
                        self.add(f"{identity}#{kind}:{member.get('name', '')}", row[:-1], member)
        for k, check in enumerate(domain.get("checks", []), start=1):  # dd scene numbers a domain's rules so
            identity = f"{name}:{check.get('code', '')}#{k}"
            self.add(identity, "rule", check, check.get("code", ""))
            kind = self.kind_of(check)
            self.logic(identity, check, f"{name}:{kind}" if kind else "")

    def logic(self, identity: str, written: dict, scope: str) -> None:
        """A rule's clauses as its file writes them (DS-1374), and the kind it is for."""
        if identity in self.entities:
            self.entities[identity].clauses = [(word, text) for word, text in written.get("clauses", [])]
            self.entities[identity].scope = scope

    @staticmethod
    def kind_of(check: dict) -> str:
        """The kind a check is for: its first binding's, over its instances, its groups or its cycles; "" when it has
        no for."""
        first = next(iter(check.get("for", [])), {})
        return (first.get("groups") or first.get("cycles") or first).get("entity", "")

    def add(self, identity: str, kind: str, written: dict, name: str = "") -> None:
        self.written[kind] = self.written.get(kind, 0) + 1
        at = written.get("location")
        if not at or identity in self.entities:  # a name written twice keeps its first place
            return
        place = Place(os.path.normpath(os.path.join(self.folder, at["file"])), int(at["line"]), int(at.get("end_line", at["line"])))
        name = name or written.get("name", "").rsplit(".", 1)[-1]  # a unit's name without the modules it sits in
        self.entities[identity] = Entity(identity, kind, name, place)

    def in_file(self, path: str) -> list[Entity]:
        want = os.path.realpath(path)
        return [e for e in self.entities.values() if os.path.realpath(e.location.file) == want]


@dataclass(frozen=True)
class Breach:
    """What breaks a rule or what a diagnostic found, as the session lists it: what it binds, and where that is written."""

    bindings: list[tuple[str, str]]
    witness: list[tuple[str, str]]
    location: Place


class SceneRules:
    """The rules and the diagnostics of dd scene's scene (DS-1379), so the session's list says what the map says: a rule
    of the design with the state dd check gives it, a diagnostic of the data with what it found or that it was not run.
    Each is written over its declaration's entity, or is one of its own: a rule of the metadomain has no file here."""

    def __init__(self, scene: dict, declarations: Declarations, root: str):
        self.nodes: list[str] = [n[0] for n in scene.get("nodes", [])]
        self.root: str = root
        self.breaches: dict[str, list[Breach]] = {}
        self.telling: dict[tuple[str, str], str] = {}  # the diagnostic each finding of the domain's module is of
        self.broken: list[Finding] = []  # of each breach of a rule of the design, on the box that breaks it (DS-1379)
        names = scene.get("fields", {})
        # a row a concept inherits (DS-1377), by the identity of the row it is where it is declared
        come = names.get("node", []).index("from") if "from" in names.get("node", []) else -1
        self.inherited: dict[str, str] = {n[0]: f"{self.node(n[come])}#{n[0].split('#', 1)[1]}" for n in scene.get("nodes", [])
                                          if come >= 0 and n[come] >= 0}
        for row in scene.get("rules", []):
            rule = dict(zip(names["rule"], row))
            self.rule(rule, [dict(zip(names["breach"], b)) for b in rule["breaches"]], declarations)

    def rule(self, rule: dict, breaches: list[dict], declarations: Declarations) -> None:
        identity = rule["id"]
        if identity not in declarations.entities:
            own = rule["file"] and not rule["file"].startswith("driftdomain:")
            file = os.path.normpath(os.path.join(declarations.folder, rule["file"])) if own else rule["file"]
            declarations.entities[identity] = Entity(identity, rule["kind"], rule["name"], Place(file, rule["line"], rule["line"]))
        entity = declarations.entities[identity]
        entity.kind = rule["kind"]
        entity.fields = {"title": rule["title"]}
        entity.clauses = self.logic(rule, entity.clauses)
        entity.state = rule.get("state", "")
        entity.scope = entity.scope or self.node(rule["scope"])
        entity.decided = rule.get("decided", True)
        entity.applies = [self.node(on[0]) for on in rule.get("applies", [])]
        folder = self.root if rule["kind"] == "diagnostic" else declarations.folder  # an instance's file, or the domain's
        self.breaches[identity] = [Breach([tuple(p) for p in b["bindings"]], [tuple(p) for p in b["witness"]],
                                          Place(os.path.normpath(os.path.join(folder, b["file"])), b["line"], b["line"])) for b in breaches]
        if rule["kind"] == "diagnostic":  # which one tells a finding: its code and the instance
            self.telling.update({(rule["name"], dict(map(tuple, b["bindings"])).get("subject", "")): identity for b in breaches})
            self.telling.setdefault((rule["name"], ""), identity)
        if rule["kind"] == "rule":
            self.broken += [self.finding(rule, b, breach.location) for b, breach in zip(breaches, self.breaches[identity])]

    @staticmethod
    def logic(rule: dict, written: list[tuple[str, str]]) -> list[tuple[str, str]]:
        """The lines a rule is shown with: its clauses as its file writes them, else as the scene says them. A diagnostic's
        go between its severity and its fix, which are its code's and not the case's, and its code is its name."""
        said = [(word, text) for word, text in rule["lines"]]
        clauses = [(word, text) for word, text in written if word not in ("diagnostic", "severity", "fix")]
        if not clauses or rule["kind"] == "rule":
            return clauses or said
        return [s for s in said if s[0] == "severity"] + clauses + [s for s in said if s[0] == "fix"]

    def finding(self, rule: dict, breach: dict, location: Place) -> Finding:
        bound = ", ".join(f"{variable} = {value}" for variable, value in breach["bindings"])
        return Finding("rule-broken", rule["level"], f"{rule['name']}: {bound}: {rule['title']}", self.node(breach["node"]), location, rule["id"])

    def teller(self, code: str, subject: str) -> str:
        """The diagnostic a finding is of: the case that found it, else the first of its code; "" when none has it."""
        return self.telling.get((code, subject)) or self.telling.get((code, ""), "")

    def node(self, index: int) -> str:
        return self.nodes[index] if index >= 0 else ""


class DomainModel:
    """A version's model as the session reads it: its declarations, what breaks each rule, and no relation of its own (dd
    draws them in the scene)."""

    def __init__(self, declarations: Declarations, breaches: dict[str, list[Breach]] | None = None):
        self.declarations = declarations
        self.entities: dict[str, Entity] = declarations.entities
        self.relations: list = []
        self.breaches: dict[str, list[Breach]] = breaches or {}

    def in_file(self, path: str) -> list[Entity]:
        return self.declarations.in_file(path)


@dataclass(frozen=True)
class Finding:
    code: str
    severity: str
    message: str
    subject: str
    location: Place
    rule: str = ""  # the rule or the diagnostic it is of, which the session opens when it is pressed


@dataclass
class Report:
    findings: list[Finding]
    coverage: list[Finding]
    counts: dict


class Dd:
    """The dd command: the wheel's, or a checkout's build/dd."""

    def __init__(self, command: str | None = None):
        self.command: str = command or os.environ.get("DD_LIVE_DD") or str(Installed().dd())

    def run(self, args: list[str], fails_ok: bool = False) -> str:
        """dd's output; a refusal (exit 2, or 1 where findings cannot explain it) raised with what dd said."""
        done = subprocess.run([self.command, *args], capture_output=True, encoding="utf-8")
        if done.returncode == 0 or (fails_ok and done.returncode == 1):
            return done.stdout
        raise RuntimeError(done.stderr.strip() or f"dd {args[0]} exited {done.returncode}")


class DomainModule:
    """A domain's own Python module, as its wheel installs it (DS-1364, DS-1365): run in a process of its own, so a wheel
    installed anew is the one the next version asks, and one that fails takes no session with it."""

    RUN = ("import importlib, json, sys\n"
           "try:\n"
           "    module = importlib.import_module(sys.argv[1])\n"
           "except ModuleNotFoundError as why:\n"
           "    if why.name != sys.argv[1]: raise\n"
           "    sys.exit(3)\n"
           "if not hasattr(module, 'Store'): sys.exit(3)\n"
           "said = {'domain': getattr(module, '__domain__', '')}\n"
           "if said['domain'] != sys.argv[2]:\n"
           "    json.dump(said, sys.stdout)\n"
           "    sys.exit(0)\n"
           "try:\n"
           "    store = module.Store()\n"
           "    store.load(sys.stdin.read())\n"
           "    store.check()\n"
           "    said['found'] = json.loads(store.findings_json())\n"
           "except (TypeError, ValueError) as why:\n"
           "    said['refused'] = str(why)\n"
           "json.dump(said, sys.stdout)\n")

    def __init__(self, name: str):
        self.name: str = name

    def check(self, instances: str, domain: str, folder: str) -> dict | None:
        """What it finds in a document of instances: the domain it was generated from and, when that is `domain`, a
        fingerprint, what it found or why it refused them; None when no such module is installed, or the one so called is no domain's, as driftdomain itself. Run from `folder`, an empty one, so nothing there is imported."""
        done = subprocess.run([sys.executable, "-c", self.RUN, self.name, domain], input=instances, capture_output=True, encoding="utf-8",
                              env=Streams.child(), cwd=folder)
        if done.returncode == 3:
            return None
        if done.returncode:
            raise RuntimeError(f"the module {self.name} failed: " + (done.stderr.strip().split("\n")[-1] or f"exit {done.returncode}"))
        return json.loads(done.stdout)


def opens_domain(text: str) -> bool:
    """Whether a .dd file is a domain's: its first word, after blank lines and // comments, opens a domain block."""
    for raw in text.split("\n"):
        line = raw.split("//", 1)[0].strip()
        if line:
            return re.match(r"domain\b", line) is not None
    return False


class Workspace:
    """One version of the folder, loaded once: its domain files and its instance files written apart in a folder of
    its own, as dd reads them, and every answer of dd read from there. Paths in what it answers are the folder's."""

    dd: Dd | None = None  # the dd command every version runs; set by the tests to a double
    module: str = ""  # the domain's Python module when it is not called as the domain (--module)

    def __init__(self, files: dict[str, str]):
        self.files: dict[str, str] = {os.path.realpath(p): t for p, t in files.items()}
        self.root: str = os.path.commonpath([os.path.dirname(p) for p in self.files]) if self.files else ""
        mine = [p for p, t in self.files.items() if opens_domain(t)]
        self.domain_root: str = os.path.commonpath([os.path.dirname(p) for p in mine]) if mine else self.root
        self.held: tempfile.TemporaryDirectory = tempfile.TemporaryDirectory(prefix="dd-live-")
        self.domain_dir: str = os.path.join(self.held.name, "domain")
        self.instances_dir: str = os.path.join(self.held.name, "instances")
        self.has_domain: bool = False
        self.has_instances: bool = False
        for path, text in self.files.items():
            is_domain = opens_domain(text)
            self.has_domain |= is_domain
            self.has_instances |= not is_domain
            target = os.path.join(self.domain_dir if is_domain else self.instances_dir, os.path.relpath(path, self.root))
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, "w", encoding="utf-8") as out:
                out.write(text)
        self._report: Report | None = None
        self._found: tuple[dict | None, list[Finding]] | None = None
        self._declarations: Declarations | None = None
        self._rules: SceneRules | None = None

    def command(self) -> Dd:
        return Workspace.dd or Dd()

    def domain(self) -> list[str]:
        if not self.has_domain:
            raise RuntimeError("no .dd file of the folder opens a domain block")
        return [self.domain_dir]

    def instances(self) -> list[str]:
        """What dd scene is told of the instances: where they are, and what the domain's module found when it was run."""
        if not self.has_instances:
            return []
        found, _ = self.found()
        if found is None:
            return ["--instances", self.instances_dir]
        path = os.path.join(self.held.name, "findings.json")
        with open(path, "w", encoding="utf-8") as out:
            json.dump(found, out)
        return ["--instances", self.instances_dir, "--findings", path]

    def found(self) -> tuple[dict | None, list[Finding]]:
        """What the domain's module finds in the instances, run once, None when it was not run; and what there is to say of
        the module itself: it is not installed, or it was generated from another version of the domain."""
        if self._found is None:
            declarations = self.declarations()
            name = self.module or re.sub(r"\W", "_", declarations.domain_name)
            document = self.command().run(["read", "--instances", self.instances_dir, *self.domain()])
            empty = os.path.join(self.held.name, "run")
            os.makedirs(empty, exist_ok=True)
            said = DomainModule(name).check(document, declarations.fingerprint, empty)
            if said is None:
                self._found = None, [self.about_module("wheel-missing", f"no domain's module {name} is installed: the diagnostics were not run on "
                                                     "the instances; install the domain's wheel, or name its module with --module")]
            elif said["domain"] != declarations.fingerprint:
                self._found = None, [self.about_module("wheel-other", f"the module {name} was generated from another version of the domain than "
                                                       "this folder's: the diagnostics were not run on the instances; build the domain's wheel "
                                                       "again and install it")]
            elif "refused" in said:
                raise RuntimeError(f"{name}: {said['refused']}")
            else:
                self._found = said["found"], []
        return self._found

    def about_module(self, code: str, message: str) -> Finding:
        first = min(p for p, t in self.files.items() if opens_domain(t))
        return Finding(code, "warning", message, "", Place(first, 1, 1))

    def declarations(self) -> Declarations:
        """The places dd read's document gives the domain's declarations, read once."""
        if self._declarations is None:
            document = json.loads(self.command().run(["read", "--clauses", *self.domain()]))
            self._declarations = Declarations(document, self.domain_root)
        return self._declarations

    def model(self) -> DomainModel:
        declarations = self.declarations()
        return DomainModel(declarations, self.rules().breaches)

    def rules(self) -> SceneRules:
        """The rules and the diagnostics of the scene, drawn once."""
        if self._rules is None:
            scene = json.loads(self.command().run(["scene", "-f", "json", *self.instances(), *self.domain()]))
            self._rules = SceneRules(scene, self.declarations(), self.root)
        return self._rules

    def page(self, title: str, focus: list[str], line: bool = False) -> str:
        """dd scene's page, over the instances when the folder holds any, opened on what focus names."""
        framing = [w for name in focus for w in ("--focus", name)]
        return self.command().run(["scene", "-f", "html", *self.instances(), *framing, *self.domain()])

    def report(self) -> Report:
        """What breaks the rules of the domain's design, then what there is to say of its module and what the module finds in
        the instances, those of a kept-apart severity as coverage."""
        if self._report is None:
            ran, about = self.found() if self.has_instances else (None, [])
            found = ran or {}
            written = self.declarations().written
            self._report = Report(self.rules().broken + about + [self.finding(f) for f in found.get("findings", [])],
                                  [self.finding(f) for f in found.get("coverage", [])],
                                  {"entities": sum(written.get(k, 0) for k in ("entity", "trait", "enum")),
                                   "relations": written.get("ref", 0)})
        return self._report

    def finding(self, written: dict) -> Finding:
        """A finding of the domain's module with its place in the folder: dd names an instance's file inside the instances it read,
        and a finding with no subject (a diagnostic with no for) at the diagnostic, in the domain's files (DS-1328)."""
        at = written.get("location") or {}
        base = self.root if written.get("subject") else self.domain_root
        file = os.path.normpath(os.path.join(base, at["file"])) if at.get("file") else ""
        line = int(at.get("line", 0))
        return Finding(written.get("code", ""), written.get("severity", ""), written.get("message", ""),
                       written.get("subject", ""), Place(file, line, line),
                       self.rules().teller(written.get("code", ""), written.get("subject", "")))

    def find(self, identity: str) -> Entity | None:
        """Where a node of the scene is written: its own declaration, that of the base or trait a concept inherits the row
        from (DS-1377), else the unit that holds it (a row of values is named by its first value, which has no place of
        its own)."""
        entities = self.declarations().entities
        if identity in entities:
            return entities[identity]
        if "#" in identity:
            declared = self.rules().inherited.get(identity)
            if declared in entities:
                return entities[declared]
            return entities.get(identity.split("#", 1)[0])
        return None


def files(workspace: str) -> list[str]:
    """The .dd files below the folder, the session watches them."""
    found = []
    for top, dirs, names in os.walk(workspace):
        dirs[:] = sorted(d for d in dirs if not d.startswith("."))
        found += [os.path.join(top, n) for n in names if n.endswith(".dd")]
    return sorted(found)


def read(workspace: str) -> dict[str, str]:
    """The text of each .dd file; one that is not UTF-8 is refused where it stops being it, as dd refuses it."""
    out = {}
    for path in files(workspace):
        with open(path, "rb") as f:
            held = f.read()
        try:
            text = held.decode("utf-8").removeprefix("\ufeff")  # the mark Windows' older Notepad begins a file with
        except UnicodeDecodeError as why:
            line = held[:why.start].split(b"\n")
            raise RuntimeError(f"{path}:{len(line)}:{len(line[-1]) + 1}: not UTF-8") from None
        out[path] = text.replace("\r\n", "\n").replace("\r", "\n")
    return out


def severities() -> list[dict]:
    """dd's severities where a domain declares none: an error fails; coverage is kept apart."""
    return [{"name": "error", "editor": "error", "fails": True, "keptApart": False},
            {"name": "warning", "editor": "warning", "fails": False, "keptApart": False},
            {"name": "coverage", "editor": "information", "fails": False, "keptApart": True}]


WORDS = ("domain uses module entity trait enum attribute ref tag tags concept rule diagnostic definition severity style drawn "
         "instances for where never holds always if in not message fix note title rationale values inverse").split()


def session() -> dict:
    """What the session says of dd (drift_core.live.engine): how the page and the agent's server are called, what starts
    one, the folder the notes are kept in, and the words a .dd is coloured by."""
    return {"name": "dd live", "command": "dd-live", "folder": ".driftdomain",
            "words": [rf"(?<![\w-])(?:{'|'.join(WORDS)})(?![\w-])"],  # a name may hold a word between hyphens: used-in
            "ids": r"[EWI]-[A-Z][A-Z0-9-]*"}


def render(workspace: str, diagram: str, form: str) -> str:
    """dd draws no diagram apart from its scene: nothing, which the session answers as not found."""
    return ""


def engine():
    """driftcore's live session, following this tool: the wheel carries drift_core beside driftdomain; a checkout's
    build copies it into build/python."""
    try:
        from drift_core.live import engine as live
    except ImportError:
        sys.path.insert(0, str(Installed().root / "build" / "python"))
        from drift_core.live import engine as live
    live.tool = sys.modules[__name__]
    return live


class Command:
    """One command line: the command, its words, and the options it takes out of them."""

    def __init__(self, argv: list[str]):
        args = list(argv)
        self.port: int = int(self.option(args, "--port", PORT))
        self.tone: str = self.option(args, "--tone", "accent")
        self.module: str = self.option(args, "--module", "")
        self.add: bool = "--add" in args
        self.args: list[str] = [a for a in args if a != "--add"]
        self.name: str = self.args[0] if self.args else "serve"

    @staticmethod
    def option(args: list[str], flag: str, default: object) -> object:
        if flag not in args:
            return default
        k = args.index(flag)
        value = args[k + 1]
        del args[k : k + 2]
        return value

    def word(self, k: int, default: str) -> str:
        return self.args[k] if len(self.args) > k else default


def main(argv: list[str] | None = None) -> None:
    Streams.utf8()
    command = Command(sys.argv[1:] if argv is None else argv)
    if command.name == "--version":
        print(f"dd-live {Installed().version()}")
        return
    Workspace.module = command.module
    engine()
    from drift_core.live.live_contract import LIVE
    from drift_core.live.live_http import serve
    from drift_core.live.live_mcp import call, mcp

    def ask(op):
        word = op.word
        print(json.dumps(word.show(call(command.port, op.path, word.body(command))), indent=word.indent))

    commands = {"serve": lambda: serve(command.word(1, "."), command.port, open_browser="--open" in command.args),
                **{op.word.word: (lambda op=op: ask(op)) for op in LIVE.words()},
                "mcp": lambda: mcp(command.port)}
    if command.name not in commands:
        print(__doc__)
        return
    try:
        commands[command.name]()
    except ConnectionError as e:
        sys.exit(f"dd-live: {e}")


if __name__ == "__main__":
    main()
