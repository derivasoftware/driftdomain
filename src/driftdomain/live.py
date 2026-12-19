"""dd-live: a domain seen live while it is written (DS-1327).

    dd-live serve <folder> [--port 4747] [--open]   the viewer in the browser, following the folder's .dd files
    dd-live focus <identity>                         take the reader to an identity
    dd-live note <identity> <text> [--tone t]        a bubble on an identity (empty text removes it)
    dd-live highlight <identity>... [--tone t] [--add]
    dd-live clear [notes|highlights|all]
    dd-live selection                                what the reader has selected
    dd-live state                                    version, the findings
    dd-live mcp [--port 4747]                        the same, as MCP tools over stdio

<folder> holds a domain's .dd files, and may hold instances written in .dd beside them: a file that opens a domain
block is the domain's, any other .dd file an instance file. The session reloads on every save: the page is dd scene's,
over the instances when there are any, and the findings are dd check's of those instances.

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

from driftdomain.installed import Installed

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
    module, entity, trait, enum, attribute, ref, value or rule), its name and where it is written."""

    id: str
    kind: str
    name: str
    location: Place
    expected: bool = False  # the session's rule list reads it: no declaration of a domain is an expected one
    fields: dict = field(default_factory=dict)
    scope: str = ""


class Declarations:
    """The places of a domain's declarations, read from the text of its .dd files: dd-ir/0 carries no place, so the
    files are scanned for the words that open a declaration, and each is named as dd scene names its node. A block's
    last line is the line of the brace that closes it."""

    WORD = re.compile(r"[A-Za-z_][A-Za-z0-9_.-]*")
    UNITS = ("entity", "trait", "enum")
    ROWS = ("attribute", "ref")

    def __init__(self, files: dict[str, str]):
        self.entities: dict[str, Entity] = {}
        self.checks: list[Entity] = []  # the checks in reading order: dd scene numbers its rules so
        self.written: dict[str, int] = {}  # each kind of declaration, counted as written: a ref and an attribute
        # of one name are two rows, which dd scene names alike
        for path in sorted(files):
            self.scan(path, files[path])
        for k, check in enumerate(self.checks, start=1):
            check.id = f"{check.id}#{k}"
            self.entities[check.id] = check

    @staticmethod
    def code(text: str) -> str:
        """A line without its comment and with every string emptied, so neither counts a brace or a word."""
        out, quoted, k = [], False, 0
        while k < len(text):
            c = text[k]
            if quoted:
                if c == "\\":
                    k += 1
                elif c == '"':
                    quoted = False
                    out.append('"')
            elif c == '"':
                quoted = True
                out.append('"')
            elif text.startswith("//", k):
                break
            else:
                out.append(c)
            k += 1
        return "".join(out)

    def scan(self, path: str, text: str) -> None:
        """One file, line by line: what each line declares, then the blocks its braces open and close."""
        self.path: str = path
        self.domain: str = ""
        self.frames: list[tuple[str, str, Entity | None]] = []  # (what a block is, its name, the declaration it holds)
        for number, raw in enumerate(text.split("\n"), start=1):
            line = self.code(raw)
            self.braces(line, number, self.declare(self.WORD.findall(line), line, number))

    def declare(self, words: list[str], line: str, number: int) -> Entity | None:
        """The declaration a line opens, by its first word and the block it is in; an enum's values on their lines."""
        kind = self.frames[-1][0] if self.frames else ""
        head = words[0] if len(words) > 1 else ""
        if head == "domain" and not self.frames:
            self.domain = words[1]
            return self.add(self.domain, "domain", self.domain, number)
        if head in ("module", "check") + self.UNITS and kind in ("domain", "module"):
            return self.block(head, words[1], line, number)
        if head in self.ROWS and kind in self.UNITS:
            self.count(head)
            self.add(f"{self.frames[-1][2].id}#{words[1]}", head, words[1], number)
        elif kind == "enum":
            self.values(self.frames[-1][2], line, number)
        return None

    def block(self, head: str, name: str, line: str, number: int) -> Entity | None:
        """A module, a check or a unit declared in a domain or a module; a trait a kind takes opens no block."""
        if head == "check":
            check = Entity(f"{self.domain}:{name}", "rule", name, Place(self.path, number, number))
            self.checks.append(check)
            return check
        if head != "module" and "{" not in line:
            return None
        declared = self.add(self.qualified(self.domain, self.frames, name), head, name, number)
        if head != "module":
            self.count(head)
        if head == "enum":
            self.values(declared, line, number)
        return declared

    def braces(self, line: str, number: int, declared: Entity | None) -> None:
        """The blocks a line opens and closes: the first it opens holds what the line declares, and a declaration's
        last line is the one of the brace that closes its block in its own file."""
        for c in line:
            if c == "{":
                self.frames.append((declared.kind if declared else "", declared.name if declared else "", declared))
                declared = None
            elif c == "}" and self.frames:
                closed = self.frames.pop()[2]
                if closed is not None and closed.location.file == self.path:  # not a reopening elsewhere
                    closed.location = Place(self.path, closed.location.line, number)

    def count(self, kind: str) -> None:
        self.written[kind] = self.written.get(kind, 0) + 1

    @staticmethod
    def qualified(domain: str, frames: list, name: str) -> str:
        """A name inside its modules, as dd scene writes a node's identity: domain:module.sub.name."""
        modules = [n for k, n, _ in frames if k == "module"]
        return f"{domain}:{'.'.join(modules + [name])}"

    def add(self, identity: str, kind: str, name: str, number: int) -> Entity:
        if identity not in self.entities:  # a module reopened in another file keeps its first place
            self.entities[identity] = Entity(identity, kind, name, Place(self.path, number, number))
        return self.entities[identity]

    def values(self, enum: Entity | None, line: str, number: int) -> None:
        """An enum's values on one line, each a row of the enum: the part between its braces when the line holds them."""
        if enum is None:
            return
        inside = line.split("{", 1)[1] if "{" in line else line
        inside = inside.split("}", 1)[0]
        for name in self.WORD.findall(inside):
            self.add(f"{enum.id}#{name}", "value", name, number)

    def in_file(self, path: str) -> list[Entity]:
        want = os.path.realpath(path)
        return [e for e in self.entities.values() if os.path.realpath(e.location.file) == want]


class DomainModel:
    """A version's model as the session reads it: its declarations, and no relation or breach of its own (dd draws
    them in the scene)."""

    def __init__(self, declarations: Declarations):
        self.declarations = declarations
        self.entities: dict[str, Entity] = declarations.entities
        self.relations: list = []
        self.breaches: dict = {}

    def in_file(self, path: str) -> list[Entity]:
        return self.declarations.in_file(path)


@dataclass(frozen=True)
class Finding:
    code: str
    severity: str
    message: str
    subject: str
    location: Place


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
        done = subprocess.run([self.command, *args], capture_output=True, text=True)
        if done.returncode == 0 or (fails_ok and done.returncode == 1):
            return done.stdout
        raise RuntimeError(done.stderr.strip() or f"dd {args[0]} exited {done.returncode}")


def opens_domain(text: str) -> bool:
    """Whether a .dd file is a domain's: its first word, outside comments, opens a domain block."""
    for raw in text.split("\n"):
        words = Declarations.WORD.findall(Declarations.code(raw))
        if words:
            return words[0] == "domain"
    return False


class Workspace:
    """One version of the folder, loaded once: its domain files and its instance files written apart in a folder of
    its own, as dd reads them, and every answer of dd read from there. Paths in what it answers are the folder's."""

    dd: Dd | None = None  # the dd command every version runs; set by the tests to a double

    def __init__(self, files: dict[str, str]):
        self.files: dict[str, str] = {os.path.realpath(p): t for p, t in files.items()}
        self.root: str = os.path.commonpath([os.path.dirname(p) for p in self.files]) if self.files else ""
        self.declarations: Declarations = Declarations({p: t for p, t in self.files.items() if opens_domain(t)})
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

    def command(self) -> Dd:
        return Workspace.dd or Dd()

    def domain(self) -> list[str]:
        if not self.has_domain:
            raise RuntimeError("no .dd file of the folder opens a domain block")
        return [self.domain_dir]

    def instances(self) -> list[str]:
        return ["--instances", self.instances_dir] if self.has_instances else []

    def model(self) -> DomainModel:
        return DomainModel(self.declarations)

    def page(self, title: str, focus: list[str], line: bool = False) -> str:
        """dd scene's page, over the instances when the folder holds any, opened on what focus names."""
        framing = [w for name in focus for w in ("--focus", name)]
        return self.command().run(["scene", "-f", "html", *self.instances(), *framing, *self.domain()])

    def report(self) -> Report:
        """dd check's findings of the instances, those of a kept-apart severity as coverage; none without instances."""
        if self._report is None:
            found: dict = {"findings": [], "coverage": []}
            if self.has_instances:
                found = json.loads(self.command().run(["check", *self.domain(), self.instances_dir], fails_ok=True))
            written = self.declarations.written
            self._report = Report([self.finding(f) for f in found.get("findings", [])],
                                  [self.finding(f) for f in found.get("coverage", [])],
                                  {"entities": sum(written.get(k, 0) for k in Declarations.UNITS),
                                   "relations": written.get("ref", 0)})
        return self._report

    def finding(self, written: dict) -> Finding:
        """A finding of dd check with its place in the folder: dd names the file inside the instances it read."""
        at = written.get("location") or {}
        file = os.path.join(self.root, at["file"]) if at.get("file") else ""
        line = int(at.get("line", 0))
        return Finding(written.get("code", ""), written.get("severity", ""), written.get("message", ""),
                       written.get("subject", ""), Place(file, line, line))

    def find(self, identity: str) -> Entity | None:
        """Where a node of the scene is written: its own declaration, else the one that holds it (a row of values is
        named by its first value; a row a domain does not write by hand falls back to its unit)."""
        entities = self.declarations.entities
        if identity in entities:
            return entities[identity]
        if "#" in identity:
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
    out = {}
    for path in files(workspace):
        with open(path, encoding="utf-8") as f:
            out[path] = f.read()
    return out


def severities() -> list[dict]:
    """dd's severities where a domain declares none: error fails the check; coverage is kept apart."""
    return [{"name": "error", "editor": "error", "fails": True, "keptApart": False},
            {"name": "warning", "editor": "warning", "fails": False, "keptApart": False},
            {"name": "coverage", "editor": "information", "fails": False, "keptApart": True}]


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
    command = Command(sys.argv[1:] if argv is None else argv)
    if command.name == "--version":
        print(f"dd-live {Installed().version()}")
        return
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
